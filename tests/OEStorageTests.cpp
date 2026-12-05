// Storage, OEStorage.cpp: the text of a document as lines of bytes in a code page. Loading a text (line ends,
// refresh, lock), writing it back, the edits of lines and parts of lines with what they record for undo and
// tell the views, the code page and the line ends, the bookmarks, the views linked to the storage.
#include "OpenEditor/EditContextBase.h"
#include "OpenEditor/LineId.h"
#include "OpenEditor/OESettings.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/OEUndo.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/RandomBookmark.h"
#include "OpenEditor/StorageString.h"
#include "OpenEditor/WordBounds.h"
#include "Platform/ExceptionHandling.h"
#include "TestEditor.h"
#include "Text/OEString.h"

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

using OpenEditor::EBookmarkGroup;
using OpenEditor::ELineStatus;
using OpenEditor::Position;
using OpenEditor::RandomBookmark;
using OpenEditor::Storage;
using OpenEditor::UndoContext;

namespace {

using LineRange = std::pair<int, int>;

// A view that only records what the storage tells it.
class NotificationRecorder final : public OpenEditor::EditContextBase {
public:
    NotificationRecorder() = default;
    NotificationRecorder(const NotificationRecorder&) = delete;
    NotificationRecorder& operator=(const NotificationRecorder&) = delete;
    NotificationRecorder(NotificationRecorder&&) = delete;
    NotificationRecorder& operator=(NotificationRecorder&&) = delete;
    ~NotificationRecorder() = default;

    void OnChangedLines(int startLine, int endLine) override { m_changed.emplace_back(startLine, endLine); }
    void OnChangedLinesQuantity(int line, int quantity) override
    {
        m_quantities.emplace_back(line, quantity);
    }
    void OnChangedLinesStatus(int startLine, int endLine) override
    {
        m_statuses.emplace_back(startLine, endLine);
    }
    void OnSettingsChanged() override { ++m_settingsChanges; }

    [[nodiscard]] const std::vector<LineRange>& Changed() const { return m_changed; }
    [[nodiscard]] const std::vector<LineRange>& Quantities() const { return m_quantities; }
    [[nodiscard]] const std::vector<LineRange>& Statuses() const { return m_statuses; }
    [[nodiscard]] int SettingsChanges() const { return m_settingsChanges; }

    void Forget()
    {
        m_changed.clear();
        m_quantities.clear();
        m_statuses.clear();
        m_settingsChanges = 0;
    }

private:
    std::vector<LineRange> m_changed;
    std::vector<LineRange> m_quantities;
    std::vector<LineRange> m_statuses;
    int m_settingsChanges = 0;
};

// The text as the document saves it.
std::string TextOf(const Storage& storage)
{
    return storage.GetTextA();
}

std::wstring LineOf(const Storage& storage, int line)
{
    Text::OEStringW text;
    storage.GetLineW(line, text);
    return {text.data(), text.length()};
}

std::string BytesOf(const Storage& storage, int line)
{
    return std::string(storage.GetLineA(line));
}

void Load(Storage& storage, const std::string& text)
{
    storage.SetText(text);
}

// The settings of the tests remove the trailing spaces of a loaded text.
void LoadKeepingSpaces(TestEditor& editor, const std::string& text)
{
    editor.Global().SetTruncateSpaces(false);
    Load(editor.TextStorage(), text);
}

void Refresh(Storage& storage, const std::string& text)
{
    OpenEditor::TextLoad refresh;
    refresh.refresh = true;
    storage.SetText(text, refresh);
}

void UndoIn(Storage& storage)
{
    UndoContext context;
    REQUIRE(storage.Undo(context));
}

void RedoIn(Storage& storage)
{
    UndoContext context;
    REQUIRE(storage.Redo(context));
}

void InsertLineAt(Storage& storage, int line, const std::wstring& text)
{
    storage.InsertLine(line, text,
                       OpenEditor::LineStatusPair{ELineStatus::Updated, ELineStatus::UpdatedSaved});
}

void ReplaceIn(Storage& storage, int line, LineRange columns, const std::wstring& text)
{
    storage.ReplaceLinePart(line, OpenEditor::IndexSpan{columns.first, columns.second}, text);
}

OpenEditor::StringArrayW WideLines(const std::vector<std::wstring>& lines)
{
    OpenEditor::StringArrayW array(lines.size());
    for (const std::wstring& line : lines) {
        array.append().assign(line.data(), line.size());
    }
    return array;
}

int PreviousBookmarkFrom(const Storage& storage, int line)
{
    int found = line;
    return storage.PreviousBookmark(found, EBookmarkGroup::Group1) ? found : -1;
}

int NextBookmarkFrom(const Storage& storage, int line)
{
    int found = line;
    return storage.NextBookmark(found, EBookmarkGroup::Group1) ? found : -1;
}

} // namespace

// --- Loading a text ---------------------------------------------------------------------------------------

TEST_CASE("SetText_WhenTextUsesDosLineEnds_SplitsTheLinesAndReportsDos")
{
    TestEditor editor("ab\r\ncd");
    const Storage& storage = editor.TextStorage();

    CHECK(storage.GetLineCount() == 2);
    CHECK(LineOf(storage, 0) == L"ab");
    CHECK(LineOf(storage, 1) == L"cd");
    CHECK(storage.IsMsDosFormat());
    CHECK(std::wstring(storage.GetFileFormatName()) == L" Dos ");
}

TEST_CASE("SetText_WhenTextUsesUnixLineEnds_ReportsUnix")
{
    TestEditor editor("ab\ncd");
    const Storage& storage = editor.TextStorage();

    CHECK(storage.GetLineCount() == 2);
    CHECK(storage.IsUnixFormat());
    CHECK_FALSE(storage.IsMsDosFormat());
    CHECK(std::wstring(storage.GetFileFormatName()) == L" Unix ");
}

TEST_CASE("SetText_WhenTextUsesMacLineEnds_ReportsMac")
{
    TestEditor editor("ab\n\rcd");
    const Storage& storage = editor.TextStorage();

    CHECK(storage.GetLineCount() == 2);
    CHECK(LineOf(storage, 1) == L"cd");
    CHECK(storage.IsMacFormat());
    CHECK(std::wstring(storage.GetFileFormatName()) == L" Mac ");
}

TEST_CASE("SetText_WhenADosTextHasALoneLineFeed_SplitsThereToo")
{
    TestEditor editor("a\r\nb\nc");
    const Storage& storage = editor.TextStorage();

    CHECK(storage.GetLineCount() == 3);
    CHECK(LineOf(storage, 1) == L"b");
    CHECK(LineOf(storage, 2) == L"c");
    CHECK(storage.IsMsDosFormat());
}

TEST_CASE("SetText_WhenTheFirstLineEndIsALoneCarriageReturn_KeepsTheFormatOfTheSettings")
{
    TestEditor editor("a\nb");
    Storage& storage = editor.TextStorage();

    Load(storage, "a\rb");

    CHECK(storage.GetLineCount() == 2);
    CHECK(storage.IsUnixFormat());
}

TEST_CASE("SetText_WhenTheTextEndsWithALineEnd_EndsWithAnEmptyLine")
{
    TestEditor editor("a\r\nb\r\n");
    const Storage& storage = editor.TextStorage();

    CHECK(storage.GetLineCount() == 3);
    CHECK(LineOf(storage, 2).empty());
    CHECK(TextOf(storage) == "a\r\nb\r\n");
}

TEST_CASE("SetText_WhenTheTextIsOneLineWithALineEnd_EndsWithAnEmptyLine")
{
    TestEditor editor("a\r\n");
    const Storage& storage = editor.TextStorage();

    CHECK(storage.GetLineCount() == 2);
    CHECK(TextOf(storage) == "a\r\n");
}

TEST_CASE("SetText_WhenTheTextIsEmpty_LeavesNoLine")
{
    TestEditor editor("");
    const Storage& storage = editor.TextStorage();

    CHECK(storage.GetLineCount() == 0);
    CHECK(storage.GetTextLengthA() == 0);
}

TEST_CASE("SetText_WhenTruncateSpacesIsOn_RemovesTheTrailingSpaces")
{
    TestEditor editor("");
    editor.Global().SetTruncateSpaces(true);
    Storage& storage = editor.TextStorage();

    Load(storage, "a  \r\nb\t");

    CHECK(LineOf(storage, 0) == L"a");
    CHECK(LineOf(storage, 1) == L"b");
}

TEST_CASE("SetText_WhenTextIsReadFromAPersistentBuffer_HoldsTheSameLines")
{
    static constexpr std::string_view buffer = "ab\r\ncd";
    TestEditor editor("");
    Storage& storage = editor.TextStorage();

    OpenEditor::TextLoad persistent;
    persistent.useBuffer = true;
    storage.SetText(buffer, persistent);

    CHECK(storage.GetLineCount() == 2);
    CHECK(TextOf(storage) == "ab\r\ncd");
}

TEST_CASE("SetText_WhenRefreshed_KeepsTheIdsOfTheLines")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();
    const OpenEditor::LineId first = storage.GetLineId(0);
    const OpenEditor::LineId second = storage.GetLineId(1);

    Refresh(storage, "x\r\ny");

    CHECK(storage.GetLineId(0) == first);
    CHECK(storage.GetLineId(1) == second);
    CHECK(TextOf(storage) == "x\r\ny");
}

TEST_CASE("SetText_WhenRefreshedWithMoreLines_AddsLinesWithNewIds")
{
    TestEditor editor("a");
    Storage& storage = editor.TextStorage();
    const OpenEditor::LineId first = storage.GetLineId(0);

    Refresh(storage, "x\r\ny\r\nz");

    CHECK(storage.GetLineCount() == 3);
    CHECK(storage.GetLineId(0) == first);
    CHECK_FALSE(storage.GetLineId(2) == first);
}

TEST_CASE("SetText_WhenRefreshedWithFewerLines_DropsTheLastLines")
{
    TestEditor editor("a\r\nb\r\nc");
    Storage& storage = editor.TextStorage();

    Refresh(storage, "x\r\n");

    CHECK(storage.GetLineCount() == 2);
    CHECK(TextOf(storage) == "x\r\n");
}

TEST_CASE("SetText_WhenALineIsRefreshedWithALineAndALineEnd_EndsWithAnEmptyLine")
{
    TestEditor editor("a");
    Storage& storage = editor.TextStorage();

    Refresh(storage, "x\r\n");

    CHECK(storage.GetLineCount() == 2);
    CHECK(TextOf(storage) == "x\r\n");
}

TEST_CASE("SetText_WhenAnEmptyLineIsRefreshedWithAnEmptyText_KeepsTheLine")
{
    TestEditor editor("");
    Storage& storage = editor.TextStorage();
    storage.ExpandLinesTo(0);

    Refresh(storage, "");

    CHECK(storage.GetLineCount() == 1);
}

TEST_CASE("SetText_WhenTheStorageIsLocked_ThrowsAndKeepsTheText")
{
    TestEditor editor("a");
    Storage& storage = editor.TextStorage();
    storage.Lock(true);

    CHECK_THROWS_AS(Load(storage, "b"), Platform::AppException);
    CHECK(TextOf(storage) == "a");
}

TEST_CASE("SetText_WhenTheStorageIsLockedAndTheTextIsRefreshed_ReplacesTheText")
{
    TestEditor editor("a");
    Storage& storage = editor.TextStorage();
    storage.Lock(true);

    Refresh(storage, "b");

    CHECK(TextOf(storage) == "b");
}

TEST_CASE("SetText_WhenTheStorageIsLockedAndTheCallIsOnError_ReplacesTheText")
{
    TestEditor editor("a");
    Storage& storage = editor.TextStorage();
    storage.Lock(true);

    OpenEditor::TextLoad onError;
    onError.onError = true;
    storage.SetText("b", onError);

    CHECK(TextOf(storage) == "b");
}

TEST_CASE("SetText_WhenTheNumberOfLinesChanges_NotifiesTheQuantityAndClearsTheUndo")
{
    TestEditor editor("a");
    Storage& storage = editor.TextStorage();
    storage.Insert(L'x', 0, 0);
    NotificationRecorder recorder;
    storage.LinkContext(&recorder);

    Refresh(storage, "a\r\nb\r\nc");

    CHECK(recorder.Quantities() == std::vector<LineRange>{{0, 2}});
    CHECK_FALSE(storage.CanUndo());
    storage.UnlinkContext(&recorder);
}

TEST_CASE("SetText_WhenTheChangeIsExternal_NotifiesEveryLineAndClearsTheUndo")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();
    storage.Insert(L'x', 0, 0);
    NotificationRecorder recorder;
    storage.LinkContext(&recorder);

    OpenEditor::TextLoad external;
    external.refresh = true;
    external.external = true;
    storage.SetText("c\r\nd", external);

    CHECK(recorder.Changed() == std::vector<LineRange>{{0, 1}});
    CHECK_FALSE(storage.CanUndo());
    CHECK(TextOf(storage) == "c\r\nd");
    storage.UnlinkContext(&recorder);
}

// --- Writing the text back --------------------------------------------------------------------------------

TEST_CASE("GetTextA_WhenTheFormatIsUnix_JoinsTheLinesWithALineFeed")
{
    TestEditor editor("ab\ncd\n");
    const Storage& storage = editor.TextStorage();

    CHECK(storage.GetTextLengthA() == 6);
    CHECK(TextOf(storage) == "ab\ncd\n");
}

TEST_CASE("GetTextA_WhenTheFormatIsMac_JoinsTheLinesWithALineFeedAndACarriageReturn")
{
    TestEditor editor("ab\n\rcd");
    const Storage& storage = editor.TextStorage();

    CHECK(TextOf(storage) == "ab\n\rcd");
}

TEST_CASE("GetTextW_WhenTheTextHasAnAccent_CountsCharactersInsteadOfBytes")
{
    TestEditor editor("a\xC3\xA9\r\nb");
    const Storage& storage = editor.TextStorage();

    CHECK(storage.GetTextLengthA() == 6);
    CHECK(storage.GetTextW() == L"a\x00e9\r\nb");
}

TEST_CASE("SetFileFormat_WhenChanged_ChangesTheLineEndsOfTheText")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();

    storage.SetFileFormat(OpenEditor::EFileFormat::Unix);

    CHECK(TextOf(storage) == "a\nb");
    CHECK(std::wstring(storage.GetFileFormatName()) == L" Unix ");
}

TEST_CASE("SetFileFormat_ThenUndo_RestoresTheFormerLineEnds")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();

    storage.SetFileFormat(OpenEditor::EFileFormat::Mac);
    UndoIn(storage);

    CHECK(TextOf(storage) == "a\r\nb");
}

TEST_CASE("SetFileFormat_WhenTheFormatIsUnchanged_RecordsNothingToUndo")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();

    storage.SetFileFormat(OpenEditor::EFileFormat::Dos);

    CHECK_FALSE(storage.CanUndo());
}

TEST_CASE("SetFileFormat_WhenUndoIsNotWanted_RecordsNothingToUndo")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();

    storage.SetFileFormat(OpenEditor::EFileFormat::Unix, false);

    CHECK_FALSE(storage.CanUndo());
    CHECK(TextOf(storage) == "a\nb");
}

// --- Lines ------------------------------------------------------------------------------------------------

TEST_CASE("GetLineLengthW_WhenTheLineHasAnAccent_CountsCharacters")
{
    TestEditor editor("a\xC3\xA9\r\n\r\nb");
    const Storage& storage = editor.TextStorage();

    CHECK(storage.GetLineLengthW(0) == 2);
    CHECK(storage.GetLineLengthW(1) == 0);
}

TEST_CASE("GetCharW_ReturnsTheCharacterAtTheColumn")
{
    TestEditor editor("a\xC3\xA9");
    const Storage& storage = editor.TextStorage();

    CHECK(storage.GetCharW(0, 1) == L'\x00e9');
}

TEST_CASE("GetLineA_ReturnsTheBytesOfTheLine")
{
    TestEditor editor("a\xC3\xA9\r\nb");
    const Storage& storage = editor.TextStorage();

    CHECK(BytesOf(storage, 0) == "a\xC3\xA9");
}

TEST_CASE("GetLineW_WhenGivenAnotherCodepage_DecodesTheBytesWithIt")
{
    TestEditor editor("\xC3\xA9");
    const Storage& storage = editor.TextStorage();
    Text::OEStringW text;

    storage.GetLineW(0, text, CP_ACP);

    CHECK(std::wstring(text.data(), text.length()) == L"\x00c3\x00a9");
}

TEST_CASE("FindById_WhenTheIdBelongsToALine_ReturnsTheLine")
{
    TestEditor editor("a\r\nb\r\nc");
    const Storage& storage = editor.TextStorage();
    int line = -1;

    CHECK(storage.FindById(storage.GetLineId(2), line));
    CHECK(line == 2);
}

TEST_CASE("FindById_WhenTheIdBelongsToNoLine_ReturnsFalse")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();
    const OpenEditor::LineId removed = storage.GetLineId(1);
    storage.DeleteLine(1);
    int line = -1;

    CHECK_FALSE(storage.FindById(removed, line));
    CHECK(line == -1);
}

// --- Edits ------------------------------------------------------------------------------------------------

TEST_CASE("Insert_WhenTheCharacterIsACarriageReturn_SplitsTheLine")
{
    TestEditor editor("abcd");
    Storage& storage = editor.TextStorage();

    storage.Insert(L'\r', 0, 2);

    CHECK(TextOf(storage) == "ab\r\ncd");
}

TEST_CASE("Insert_WhenTheStorageIsLocked_ThrowsAndKeepsTheText")
{
    TestEditor editor("ab");
    Storage& storage = editor.TextStorage();
    storage.Lock(true);

    CHECK_THROWS_AS(storage.Insert(L'x', 0, 0), Platform::AppException);
    CHECK(TextOf(storage) == "ab");
}

TEST_CASE("Insert_WhenTheCharacterIsAnAccent_StoresItsBytesInTheCodepage")
{
    TestEditor editor("ab");
    Storage& storage = editor.TextStorage();

    storage.Insert(L'\x00e9', 0, 1);

    CHECK(BytesOf(storage, 0) == "a\xC3\xA9"
                                 "b");
    CHECK(storage.GetLineStatus(0) == ELineStatus::Updated);
}

TEST_CASE("Overwrite_ThenUndo_RestoresTheCharacter")
{
    TestEditor editor("abc");
    Storage& storage = editor.TextStorage();

    storage.Overwrite(L'x', 0, 1);
    const std::string overwritten = TextOf(storage);
    UndoIn(storage);

    CHECK(overwritten == "axc");
    CHECK(TextOf(storage) == "abc");
}

TEST_CASE("Delete_WhenTheColumnIsInsideTheLine_RemovesTheCharacter")
{
    TestEditor editor("abc");
    Storage& storage = editor.TextStorage();

    storage.Delete(0, 1);

    CHECK(TextOf(storage) == "ac");
}

TEST_CASE("Delete_WhenTheColumnIsAtTheEndOfTheLine_JoinsTheNextLine")
{
    TestEditor editor("ab\r\ncd");
    Storage& storage = editor.TextStorage();

    storage.Delete(0, 2);

    CHECK(TextOf(storage) == "abcd");
}

TEST_CASE("Delete_WhenTheLineHasAnAccentAndTheColumnIsAtItsEnd_JoinsTheNextLine")
{
    TestEditor editor("a\xC3\xA9\r\nb");
    Storage& storage = editor.TextStorage();

    storage.Delete(0, 2);

    CHECK(TextOf(storage) == "a\xC3\xA9"
                             "b");
}

TEST_CASE("InsertLine_InsertsTheLineWithTheFirstStatusAndGivesTheSecondToTheNextLine")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();

    InsertLineAt(storage, 1, L"x");

    CHECK(TextOf(storage) == "a\r\nx\r\nb");
    CHECK(storage.GetLineStatus(1) == ELineStatus::Updated);
    CHECK(storage.GetLineStatus(2) == ELineStatus::UpdatedSaved);
}

TEST_CASE("InsertLine_WhenTheLineIsAfterTheLast_AppendsIt")
{
    TestEditor editor("a");
    Storage& storage = editor.TextStorage();

    InsertLineAt(storage, 1, L"x");

    CHECK(TextOf(storage) == "a\r\nx");
}

TEST_CASE("InsertLines_WhenStatusesAreGiven_GivesThemToTheNewLines")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();
    const std::vector<ELineStatus> statuses{ELineStatus::Nothing, ELineStatus::UpdatedSaved};

    storage.InsertLines(1, WideLines({L"x", L"y"}), ELineStatus::RevertedBeforeSaved, &statuses);

    CHECK(TextOf(storage) == "a\r\nx\r\ny\r\nb");
    CHECK(storage.GetLineStatus(1) == ELineStatus::Nothing);
    CHECK(storage.GetLineStatus(2) == ELineStatus::UpdatedSaved);
    CHECK(storage.GetLineStatus(3) == ELineStatus::RevertedBeforeSaved);
}

TEST_CASE("InsertLines_WhenNoStatusIsGiven_MarksTheNewLinesUpdated")
{
    TestEditor editor("a");
    Storage& storage = editor.TextStorage();

    storage.InsertLines(1, WideLines({L"x"}));

    CHECK(TextOf(storage) == "a\r\nx");
    CHECK(storage.GetLineStatus(1) == ELineStatus::Updated);
}

TEST_CASE("DeleteLine_WhenTheLineIsBookmarked_RemovesItsBookmark")
{
    TestEditor editor("a\r\nb\r\nc");
    Storage& storage = editor.TextStorage();
    storage.SetBookmark(1, EBookmarkGroup::Group1, true);

    storage.DeleteLine(1, ELineStatus::UpdatedSaved);

    CHECK(TextOf(storage) == "a\r\nc");
    CHECK(storage.GetBookmarkNumber(EBookmarkGroup::Group1) == 0);
    CHECK(storage.GetLineStatus(1) == ELineStatus::UpdatedSaved);
}

TEST_CASE("DeleteLines_WhenTheCountGoesBeyondTheText_DeletesUpToTheLastLine")
{
    TestEditor editor("a\r\nb\r\nc");
    Storage& storage = editor.TextStorage();
    storage.SetBookmark(2, EBookmarkGroup::Group1, true);

    storage.DeleteLines(1, 10);

    CHECK(TextOf(storage) == "a");
    CHECK(storage.GetBookmarkNumber(EBookmarkGroup::Group1) == 0);
}

TEST_CASE("DeleteLines_WhenLinesFollow_GivesTheStatusToTheNextLine")
{
    TestEditor editor("a\r\nb\r\nc");
    Storage& storage = editor.TextStorage();

    storage.DeleteLines(0, 2, ELineStatus::UpdatedSaved);

    CHECK(TextOf(storage) == "c");
    CHECK(storage.GetLineStatus(0) == ELineStatus::UpdatedSaved);
}

TEST_CASE("Reorder_PutsTheLinesInTheGivenOrderAndMarksThemUpdated")
{
    TestEditor editor("a\r\nb\r\nc");
    Storage& storage = editor.TextStorage();

    storage.Reorder(0, {2, 0, 1});

    CHECK(TextOf(storage) == "c\r\na\r\nb");
    CHECK(storage.GetLineStatus(0) == ELineStatus::Updated);
}

TEST_CASE("Reorder_WhenStatusesAreGiven_GivesThemToTheLines")
{
    TestEditor editor("a\r\nb\r\nc");
    Storage& storage = editor.TextStorage();
    const std::vector<ELineStatus> statuses{ELineStatus::UpdatedSaved, ELineStatus::Nothing};

    storage.Reorder(1, {2, 1}, &statuses);

    CHECK(TextOf(storage) == "a\r\nc\r\nb");
    CHECK(storage.GetLineStatus(1) == ELineStatus::UpdatedSaved);
    CHECK(storage.GetLineStatus(2) == ELineStatus::Nothing);
}

TEST_CASE("DeleteLinePart_RemovesTheColumnsAndUndoRestoresThem")
{
    TestEditor editor("abcd");
    Storage& storage = editor.TextStorage();

    storage.DeleteLinePart(0, OpenEditor::IndexSpan{1, 3});
    const std::string deleted = TextOf(storage);
    UndoIn(storage);

    CHECK(deleted == "ad");
    CHECK(TextOf(storage) == "abcd");
}

TEST_CASE("DeleteLinePart_WhenTheEndIsBeyondTheLine_RemovesUpToTheEnd")
{
    TestEditor editor("abcd");
    Storage& storage = editor.TextStorage();

    storage.DeleteLinePart(0, OpenEditor::IndexSpan{2, 10});

    CHECK(TextOf(storage) == "ab");
}

TEST_CASE("DeleteLinePart_WhenTheStartIsAtTheEndOfTheLine_RecordsNothingToUndo")
{
    TestEditor editor("ab");
    Storage& storage = editor.TextStorage();

    storage.DeleteLinePart(0, OpenEditor::IndexSpan{2, 3});

    CHECK_FALSE(storage.CanUndo());
}

TEST_CASE("DeleteLinePart_WhenTheStartIsAtTheEndOfALineWithAnAccent_RecordsNothingToUndo")
{
    TestEditor editor("a\xC3\xA9");
    Storage& storage = editor.TextStorage();

    storage.DeleteLinePart(0, OpenEditor::IndexSpan{2, 3});

    CHECK_FALSE(storage.CanUndo());
}

TEST_CASE("ReplaceLinePart_ReplacesTheColumnsAndUndoRestoresThem")
{
    TestEditor editor("abcd");
    Storage& storage = editor.TextStorage();

    ReplaceIn(storage, 0, {1, 3}, L"xyz");
    const std::string replaced = TextOf(storage);
    UndoIn(storage);

    CHECK(replaced == "axyzd");
    CHECK(TextOf(storage) == "abcd");
}

TEST_CASE("ReplaceLinePart_WhenTheLineIsEmpty_InsertsTheText")
{
    TestEditor editor("a\r\n\r\nb");
    Storage& storage = editor.TextStorage();

    ReplaceIn(storage, 1, {0, 0}, L"xy");

    CHECK(TextOf(storage) == "a\r\nxy\r\nb");
}

TEST_CASE("ReplaceLinePart_WhenTheStartIsAtTheEndOfTheLine_LeavesTheLine")
{
    TestEditor editor("ab");
    Storage& storage = editor.TextStorage();

    ReplaceIn(storage, 0, {2, 2}, L"x");

    CHECK(TextOf(storage) == "ab");
}

TEST_CASE("ReplaceLinePart_WhenTheStartIsAtTheEndOfALineWithAnAccent_LeavesTheLine")
{
    TestEditor editor("a\xC3\xA9");
    Storage& storage = editor.TextStorage();

    ReplaceIn(storage, 0, {2, 2}, L"x");

    CHECK(TextOf(storage) == "a\xC3\xA9");
}

TEST_CASE("SplitLine_WhenTheColumnIsZero_InsertsAnEmptyLineAboveWithTheFirstStatus")
{
    TestEditor editor("ab");
    Storage& storage = editor.TextStorage();
    storage.SetBookmark(0, EBookmarkGroup::Group1, true);

    storage.SplitLine(Position{0, 0}, OpenEditor::LineStatusPair{ELineStatus::UpdatedSaved,
                                                                 ELineStatus::RevertedBeforeSaved});

    CHECK(TextOf(storage) == "\r\nab");
    CHECK(storage.GetLineStatus(0) == ELineStatus::UpdatedSaved);
    CHECK(storage.GetLineStatus(1) == ELineStatus::RevertedBeforeSaved);
    CHECK(storage.IsBookmarked(1, EBookmarkGroup::Group1));
}

TEST_CASE("SplitLine_WhenTheColumnIsBeyondTheEnd_AddsAnEmptyLineBelow")
{
    TestEditor editor("ab");
    Storage& storage = editor.TextStorage();

    storage.SplitLine(Position{5, 0}, OpenEditor::LineStatusPair{ELineStatus::UpdatedSaved,
                                                                 ELineStatus::RevertedBeforeSaved});

    CHECK(TextOf(storage) == "ab\r\n");
    CHECK(storage.GetLineStatus(0) == ELineStatus::UpdatedSaved);
    CHECK(storage.GetLineStatus(1) == ELineStatus::RevertedBeforeSaved);
}

TEST_CASE("MergeLines_ThenUndo_SplitsTheLinesAgain")
{
    TestEditor editor("ab\r\ncd");
    Storage& storage = editor.TextStorage();

    storage.MergeLines(0);
    const std::string merged = TextOf(storage);
    UndoIn(storage);

    CHECK(merged == "abcd");
    CHECK(TextOf(storage) == "ab\r\ncd");
}

TEST_CASE("MergeLines_WhenTheFirstLineHasAnAccent_UndoSplitsAfterItsLastCharacter")
{
    TestEditor editor("a\xC3\xA9\r\nb");
    Storage& storage = editor.TextStorage();

    storage.MergeLines(0);
    UndoIn(storage);

    CHECK(TextOf(storage) == "a\xC3\xA9\r\nb");
}

TEST_CASE("MergeLines_WhenTheFirstLineIsEmptyAndTheSecondBookmarked_KeepsTheBookmark")
{
    TestEditor editor("\r\nb");
    Storage& storage = editor.TextStorage();
    storage.SetBookmark(1, EBookmarkGroup::Group1, true);
    const OpenEditor::LineId second = storage.GetLineId(1);

    storage.MergeLines(0);

    CHECK(storage.IsBookmarked(0, EBookmarkGroup::Group1));
    CHECK(storage.GetBookmarkNumber(EBookmarkGroup::Group1) == 1);
    CHECK(storage.GetLineId(0) == second);
}

TEST_CASE("MergeLines_WhenBothLinesAreBookmarked_CountsOneBookmark")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();
    storage.SetBookmark(0, EBookmarkGroup::Group1, true);
    storage.SetBookmark(1, EBookmarkGroup::Group1, true);

    storage.MergeLines(0);

    CHECK(storage.IsBookmarked(0, EBookmarkGroup::Group1));
    CHECK(storage.GetBookmarkNumber(EBookmarkGroup::Group1) == 1);
}

TEST_CASE("MergeLines_WhenTheLineIsTheLast_ChangesNothing")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();

    storage.MergeLines(1);

    CHECK(TextOf(storage) == "a\r\nb");
    CHECK_FALSE(storage.CanUndo());
}

TEST_CASE("ExpandLinesTo_AddsEmptyUpdatedLinesUpToTheLine")
{
    TestEditor editor("a");
    Storage& storage = editor.TextStorage();

    storage.ExpandLinesTo(2);

    CHECK(storage.GetLineCount() == 3);
    CHECK(TextOf(storage) == "a\r\n\r\n");
    CHECK(storage.GetLineStatus(2) == ELineStatus::Updated);
}

TEST_CASE("ExpandLinesTo_WhenTheLineExists_ChangesNothing")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();

    storage.ExpandLinesTo(1);

    CHECK(storage.GetLineCount() == 2);
    CHECK_FALSE(storage.CanUndo());
}

TEST_CASE("TruncateSpaces_WhenForced_RemovesTheTrailingSpacesAndUndoRestoresThem")
{
    TestEditor editor("");
    Storage& storage = editor.TextStorage();
    LoadKeepingSpaces(editor, "a  \r\nb\r\nc\t");

    storage.TruncateSpaces(true);
    const std::string truncated = TextOf(storage);
    UndoIn(storage);

    CHECK(truncated == "a\r\nb\r\nc");
    CHECK(TextOf(storage) == "a  \r\nb\r\nc\t");
}

TEST_CASE("TruncateSpaces_WhenNotForcedAndTheSettingIsOff_LeavesTheSpaces")
{
    TestEditor editor("");
    Storage& storage = editor.TextStorage();
    LoadKeepingSpaces(editor, "a  ");

    storage.TruncateSpaces();

    CHECK(TextOf(storage) == "a  ");
}

TEST_CASE("TruncateSpaces_WhenNotForcedAndTheSettingIsOn_RemovesTheSpaces")
{
    TestEditor editor("");
    Storage& storage = editor.TextStorage();
    LoadKeepingSpaces(editor, "a  ");
    editor.Global().SetTruncateSpaces(true);

    storage.TruncateSpaces();

    CHECK(TextOf(storage) == "a");
}

TEST_CASE("TruncateSpaces_WhenTheStorageIsLocked_Throws")
{
    TestEditor editor("a  ");
    Storage& storage = editor.TextStorage();
    storage.Lock(true);

    CHECK_THROWS_AS(storage.TruncateSpaces(true), Platform::AppException);
}

TEST_CASE("Clear_WhenTheStorageIsLocked_ThrowsUnlessTheStorageIsDestroyed")
{
    TestEditor editor("a");
    Storage& storage = editor.TextStorage();
    storage.Lock(true);

    CHECK_THROWS_AS(storage.Clear(false), Platform::AppException);
    storage.Clear(true);
    CHECK(storage.GetLineCount() == 0);
}

// --- Code page --------------------------------------------------------------------------------------------

TEST_CASE("SetCodepage_WhenChanged_NotifiesEveryLineAndRecordsAnUndo")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();
    NotificationRecorder recorder;
    storage.LinkContext(&recorder);

    storage.SetCodepage(CP_ACP, true);

    CHECK(storage.GetCodepage() == CP_ACP);
    CHECK(recorder.Changed() == std::vector<LineRange>{{0, 1}});
    CHECK(storage.CanUndo());
    storage.UnlinkContext(&recorder);
}

TEST_CASE("SetCodepage_WhenUndoIsNotWanted_RecordsNothingToUndo")
{
    TestEditor editor("a");
    Storage& storage = editor.TextStorage();

    storage.SetCodepage(CP_ACP, false);

    CHECK(storage.GetCodepage() == CP_ACP);
    CHECK_FALSE(storage.CanUndo());
}

TEST_CASE("ConvertToCodepage_WhenTheTextHasAnAccent_EncodesItInTheNewCodepage")
{
    TestEditor editor("a\xC3\xA9\r\nb");
    Storage& storage = editor.TextStorage();

    storage.ConvertToCodepage(CP_ACP);

    CHECK(storage.GetCodepage() == CP_ACP);
    CHECK(BytesOf(storage, 0) == "a\xE9");
    CHECK(LineOf(storage, 0) == L"a\x00e9");
    CHECK(storage.GetLineStatus(0) == ELineStatus::Updated);
    CHECK(storage.GetLineStatus(1) == ELineStatus::Nothing);
}

TEST_CASE("ConvertToCodepage_ThenUndoAndRedo_RestoresTheBytesAndTheCodepage")
{
    TestEditor editor("a\xC3\xA9");
    Storage& storage = editor.TextStorage();

    storage.ConvertToCodepage(CP_ACP);
    UndoIn(storage);
    const std::string undone = BytesOf(storage, 0);
    const int undoneCodepage = storage.GetCodepage();
    RedoIn(storage);

    CHECK(undone == "a\xC3\xA9");
    CHECK(undoneCodepage == CP_UTF8);
    CHECK(BytesOf(storage, 0) == "a\xE9");
    CHECK(storage.GetCodepage() == CP_ACP);
}

TEST_CASE("ConvertToCodepage_WhenBothCodepagesAreTheSameAnsi_KeepsTheBytes")
{
    TestEditor editor("a");
    Storage& storage = editor.TextStorage();
    storage.ConvertToCodepage(CP_ACP);
    storage.Insert(L'\x00e9', 0, 1);

    storage.ConvertToCodepage(static_cast<int>(GetACP()));

    CHECK(BytesOf(storage, 0) == "a\xE9");
    CHECK(storage.GetCodepage() == static_cast<int>(GetACP()));
}

TEST_CASE("ConvertToCodepage_WhenTheCodepageIsTheSame_RecordsNothingToUndo")
{
    TestEditor editor("a");
    Storage& storage = editor.TextStorage();

    storage.ConvertToCodepage(CP_UTF8);

    CHECK_FALSE(storage.CanUndo());
}

// --- Bookmarks --------------------------------------------------------------------------------------------

TEST_CASE("SetBookmark_WhenSetTwice_CountsOneBookmark")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();

    storage.SetBookmark(1, EBookmarkGroup::Group1, true);
    storage.SetBookmark(1, EBookmarkGroup::Group1, true);

    CHECK(storage.IsBookmarked(1, EBookmarkGroup::Group1));
    CHECK_FALSE(storage.IsBookmarked(0, EBookmarkGroup::Group1));
    CHECK(storage.GetBookmarkNumber(EBookmarkGroup::Group1) == 1);
}

TEST_CASE("SetBookmark_WhenTurnedOff_RemovesTheBookmark")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();
    storage.SetBookmark(1, EBookmarkGroup::Group1, true);

    storage.SetBookmark(1, EBookmarkGroup::Group1, false);

    CHECK_FALSE(storage.IsBookmarked(1, EBookmarkGroup::Group1));
    CHECK(storage.GetBookmarkNumber(EBookmarkGroup::Group1) == 0);
}

TEST_CASE("RemoveAllBookmark_RemovesTheBookmarksOfTheGroupOnly")
{
    TestEditor editor("a\r\nb\r\nc");
    Storage& storage = editor.TextStorage();
    storage.SetBookmark(0, EBookmarkGroup::Group1, true);
    storage.SetBookmark(2, EBookmarkGroup::Group1, true);
    storage.SetRandomBookmark(RandomBookmark(3), 1, true);
    NotificationRecorder recorder;
    storage.LinkContext(&recorder);

    storage.RemoveAllBookmark(EBookmarkGroup::Group1);

    CHECK(storage.GetBookmarkNumber(EBookmarkGroup::Group1) == 0);
    CHECK_FALSE(storage.IsBookmarked(2, EBookmarkGroup::Group1));
    CHECK(storage.IsBookmarked(1, EBookmarkGroup::Random));
    CHECK(recorder.Changed() == std::vector<LineRange>{{0, 3}, {0, 2}, {0, 3}});
    storage.UnlinkContext(&recorder);
}

TEST_CASE("RemoveAllBookmark_WhenNoLineIsBookmarked_NotifiesNoNegativeLine")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();
    NotificationRecorder recorder;
    storage.LinkContext(&recorder);

    storage.RemoveAllBookmark(EBookmarkGroup::Group1);

    CHECK(recorder.Changed() == std::vector<LineRange>{{0, 2}, {0, 2}});
    storage.UnlinkContext(&recorder);
}

TEST_CASE("NextBookmark_FindsTheNextBookmarkAndWrapsAround")
{
    TestEditor editor("a\r\nb\r\nc\r\nd");
    Storage& storage = editor.TextStorage();
    storage.SetBookmark(0, EBookmarkGroup::Group1, true);
    storage.SetBookmark(2, EBookmarkGroup::Group1, true);

    CHECK(NextBookmarkFrom(storage, 0) == 2);
    CHECK(NextBookmarkFrom(storage, 2) == 0);
    CHECK(NextBookmarkFrom(storage, 3) == 0);
}

TEST_CASE("NextBookmark_WhenOnlyTheCurrentLineIsBookmarked_ReturnsFalse")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();
    storage.SetBookmark(1, EBookmarkGroup::Group1, true);

    CHECK(NextBookmarkFrom(storage, 1) == -1);
}

TEST_CASE("PreviousBookmark_FindsThePreviousBookmarkAndWrapsAround")
{
    TestEditor editor("a\r\nb\r\nc\r\nd");
    Storage& storage = editor.TextStorage();
    storage.SetBookmark(1, EBookmarkGroup::Group1, true);
    storage.SetBookmark(3, EBookmarkGroup::Group1, true);

    CHECK(PreviousBookmarkFrom(storage, 3) == 1);
    CHECK(PreviousBookmarkFrom(storage, 1) == 3);
    CHECK(PreviousBookmarkFrom(storage, 0) == 3);
}

TEST_CASE("PreviousBookmark_WhenTheFirstLineIsBookmarked_FindsIt")
{
    TestEditor editor("a\r\nb\r\nc");
    Storage& storage = editor.TextStorage();
    storage.SetBookmark(0, EBookmarkGroup::Group1, true);

    CHECK(PreviousBookmarkFrom(storage, 2) == 0);
}

TEST_CASE("PreviousBookmark_WhenNoLineIsBookmarked_ReturnsFalse")
{
    TestEditor editor("a\r\nb");
    const Storage& storage = editor.TextStorage();

    CHECK(PreviousBookmarkFrom(storage, 1) == -1);
}

TEST_CASE("GetBookmarkedLines_ListsTheBookmarkedLinesInOrder")
{
    TestEditor editor("a\r\nb\r\nc\r\nd");
    Storage& storage = editor.TextStorage();
    storage.SetBookmark(3, EBookmarkGroup::Group1, true);
    storage.SetBookmark(1, EBookmarkGroup::Group1, true);
    std::vector<int> lines{7};

    storage.GetBookmarkedLines(lines, EBookmarkGroup::Group1);

    CHECK(lines == std::vector<int>{1, 3});
}

TEST_CASE("SetRandomBookmark_ThenGetRandomBookmark_ReturnsItsLine")
{
    TestEditor editor("a\r\nb\r\nc");
    Storage& storage = editor.TextStorage();
    storage.SetRandomBookmark(RandomBookmark(5), 2, true);
    int line = -1;
    RandomBookmark found;

    CHECK(storage.GetRandomBookmark(RandomBookmark(5), line));
    CHECK(line == 2);
    CHECK(storage.IsRandomBookmarked(2, found));
    CHECK(found.GetId() == 5);
    CHECK_FALSE(storage.IsRandomBookmarked(1, found));
}

TEST_CASE("GetRandomBookmark_WhenTheBookmarkIsNotSet_ReturnsFalse")
{
    TestEditor editor("a\r\nb");
    const Storage& storage = editor.TextStorage();
    int line = -1;

    CHECK_FALSE(storage.GetRandomBookmark(RandomBookmark(4), line));
    CHECK(line == -1);
}

TEST_CASE("GetRandomBookmarks_WhenTheBookmarkedLineMoves_FollowsIt")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();
    storage.SetRandomBookmark(RandomBookmark(2), 1, true);
    CHECK(storage.GetRandomBookmarks().GetLine(RandomBookmark(2)) == 1);

    storage.Insert(L'\r', 0, 0);

    CHECK(storage.GetRandomBookmarks().GetLine(RandomBookmark(2)) == 2);
}

// --- Views and statuses -----------------------------------------------------------------------------------

TEST_CASE("LinkContext_WhenLinkedTwice_NotifiesTheContextOnce")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();
    NotificationRecorder recorder;
    storage.LinkContext(&recorder);
    storage.LinkContext(&recorder);

    storage.Insert(L'x', 1, 0);

    CHECK(recorder.Changed() == std::vector<LineRange>{{1, 1}});
    storage.UnlinkContext(&recorder);
}

TEST_CASE("UnlinkContext_WhenTheContextIsNotLinked_KeepsTheLinkedOnes")
{
    TestEditor editor("a");
    Storage& storage = editor.TextStorage();
    NotificationRecorder linked;
    NotificationRecorder stranger;
    storage.LinkContext(&linked);

    storage.UnlinkContext(&stranger);
    storage.Insert(L'x', 0, 0);

    CHECK(linked.Changed() == std::vector<LineRange>{{0, 0}});
    CHECK(stranger.Changed().empty());
    storage.UnlinkContext(&linked);
}

TEST_CASE("UnlinkContext_ThenEdit_NotifiesTheContextNoMore")
{
    TestEditor editor("a");
    Storage& storage = editor.TextStorage();
    NotificationRecorder recorder;
    storage.LinkContext(&recorder);

    storage.UnlinkContext(&recorder);
    storage.Insert(L'x', 0, 0);

    CHECK(recorder.Changed().empty());
}

TEST_CASE("GetFirstEditContext_ReturnsTheContextLinkedFirst")
{
    TestEditor editor("a");
    Storage& storage = editor.TextStorage();
    NotificationRecorder recorder;
    storage.LinkContext(&recorder);

    CHECK(storage.GetFirstEditContext() == &editor.View());
    storage.UnlinkContext(&recorder);
}

TEST_CASE("Lock_WhenTheStateChanges_TellsEveryContextThatTheSettingsChanged")
{
    TestEditor editor("a");
    Storage& storage = editor.TextStorage();
    NotificationRecorder recorder;
    storage.LinkContext(&recorder);

    storage.Lock(true);
    storage.Lock(true);

    CHECK(storage.IsLocked());
    CHECK(recorder.SettingsChanges() == 1);
    storage.UnlinkContext(&recorder);
}

TEST_CASE("NotificationDisabler_WhileAlive_HoldsTheNotificationsAndThenNotifiesEveryLine")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();
    NotificationRecorder recorder;
    storage.LinkContext(&recorder);
    {
        const Storage::NotificationDisabler disabler(storage);
        storage.Insert(L'x', 0, 0);
        storage.Insert(L'\r', 1, 0);
        CHECK(recorder.Changed().empty());
        CHECK(recorder.Quantities().empty());
    }

    CHECK(recorder.Changed() == std::vector<LineRange>{{0, 3}});
    storage.UnlinkContext(&recorder);
}

TEST_CASE("NotificationDisabler_WhenUndone_NotifiesEveryLine")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();
    NotificationRecorder recorder;
    storage.LinkContext(&recorder);
    {
        const Storage::UndoGroup group(storage);
        const Storage::NotificationDisabler disabler(storage);
        storage.Insert(L'x', 0, 0);
    }
    recorder.Forget();

    UndoIn(storage);

    CHECK(TextOf(storage) == "a\r\nb");
    CHECK_FALSE(recorder.Changed().empty());
    CHECK(recorder.Changed().back() == LineRange{0, 3});
    storage.UnlinkContext(&recorder);
}

TEST_CASE("Notify_ChangedLinesStatus_ReachesEveryContext")
{
    TestEditor editor("a\r\nb");
    Storage& storage = editor.TextStorage();
    NotificationRecorder recorder;
    storage.LinkContext(&recorder);

    storage.Notify_ChangedLinesStatus(0, 1);

    CHECK(recorder.Statuses() == std::vector<LineRange>{{0, 1}});
    storage.UnlinkContext(&recorder);
}

TEST_CASE("SetSavedUndoPos_MarksTheUpdatedLinesSavedAndTheRevertedOnesUnchanged")
{
    TestEditor editor("a\r\nb\r\nc");
    Storage& storage = editor.TextStorage();
    storage.Insert(L'x', 0, 0);
    InsertLineAt(storage, 3, L"d");
    storage.Reorder(1, {1}, nullptr);
    const std::vector<ELineStatus> reverted{ELineStatus::RevertedBeforeSaved};
    storage.Reorder(2, {2}, &reverted);
    NotificationRecorder recorder;
    storage.LinkContext(&recorder);

    storage.SetSavedUndoPos();

    CHECK(storage.GetLineStatus(0) == ELineStatus::UpdatedSaved);
    CHECK(storage.GetLineStatus(2) == ELineStatus::Nothing);
    CHECK(recorder.Statuses() == std::vector<LineRange>{{0, 4}});
    CHECK_FALSE(storage.IsModified());
    storage.UnlinkContext(&recorder);
}

TEST_CASE("SetSavedUndoPos_WhenTheTextWasNeverEdited_LeavesTheStatuses")
{
    TestEditor editor("");
    Storage& storage = editor.TextStorage();
    storage.ExpandLinesTo(0);
    storage.ClearUndo();
    NotificationRecorder recorder;
    storage.LinkContext(&recorder);

    storage.SetSavedUndoPos();

    CHECK(recorder.Statuses().size() <= 1);
    storage.UnlinkContext(&recorder);
}

TEST_CASE("GetMemoryUsage_CountsTheBytesOfTheLines")
{
    TestEditor editor("ab\r\n\xC3\xA9");
    const Storage& storage = editor.TextStorage();

    const Storage::MemoryUsage memory = storage.GetMemoryUsage();

    CHECK(memory.used == 4);
    CHECK(memory.allocated >= memory.used);
    CHECK(memory.undo > 0);
}
