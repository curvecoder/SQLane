// EditContext, OEContext_5.cpp: the scan of a block line by line, and the text tools that rewrite each line
// of the selection (case, tabs, justification, spaces) through it.
#include "OpenEditor/BlockMode.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"
#include "TestEditor.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

namespace {

using OpenEditor::EBlockMode;
using OpenEditor::EditContext;
using OpenEditor::Position;
using OpenEditor::Square;

constexpr int wideTabs = 4;

// Each line the scan reads, with where it reads it.
struct ScannedLine {
    int line = 0;
    int start = 0;
    int end = 0;
    std::wstring text;

    bool operator==(const ScannedLine& other) const
    {
        return line == other.line && start == other.start && end == other.end && text == other.text;
    }
};

std::vector<ScannedLine> Scan(EditContext& context, EBlockMode mode, const Square* square)
{
    std::vector<ScannedLine> lines;
    context.StartScan(mode, square);
    for (bool more = !context.Eof(); more; more = context.Next()) {
        const OpenEditor::ScanPosition at = context.GetScanPosition();
        ScannedLine scanned{at.line, at.start, at.end, {}};
        context.GetScanLine(scanned.text);
        lines.push_back(scanned);
    }
    context.StopScan();
    return lines;
}

void Select(TestEditor& editor, EBlockMode mode, Square square)
{
    editor.View().SetBlockMode(mode);
    editor.View().SetSelection(square);
}

bool RefuseEveryLine(const EditContext& /*context*/, std::wstring& /*line*/)
{
    return false;
}

} // namespace

TEST_CASE("StartScan_WhenThereIsNoBlock_ReadsEveryLineWhole")
{
    TestEditor editor("ab\r\n\r\ncde");

    CHECK(Scan(editor.View(), EBlockMode::Stream, nullptr) ==
          std::vector<ScannedLine>{{0, 0, 2, L"ab"}, {1, 0, 0, L""}, {2, 0, 3, L"cde"}});
}

TEST_CASE("StartScan_WhenTheBlockEndsBeforeItStarts_ReadsFromItsFirstLine")
{
    TestEditor editor("abcdef\r\nghij\r\nklmnop");
    const Square block{Position{4, 2}, Position{2, 0}};

    CHECK(Scan(editor.View(), EBlockMode::Stream, &block) ==
          std::vector<ScannedLine>{{0, 2, 6, L"cdef"}, {1, 0, 4, L"ghij"}, {2, 0, 4, L"klmn"}});
}

TEST_CASE("StartScan_WhenAStreamBlockIsGiven_ReadsFromItsStartToItsEnd")
{
    TestEditor editor("abcdef\r\nghij\r\nklmnop");
    const Square block{Position{2, 0}, Position{4, 2}};

    CHECK(Scan(editor.View(), EBlockMode::Stream, &block) ==
          std::vector<ScannedLine>{{0, 2, 6, L"cdef"}, {1, 0, 4, L"ghij"}, {2, 0, 4, L"klmn"}});
}

TEST_CASE("StartScan_WhenAStreamBlockEndsPastTheText_ReadsTheLastLineWhole")
{
    TestEditor editor("abcdef\r\nghij");
    const Square block{Position{1, 0}, Position{2, 5}};

    CHECK(Scan(editor.View(), EBlockMode::Stream, &block) ==
          std::vector<ScannedLine>{{0, 1, 6, L"bcdef"}, {1, 0, 4, L"ghij"}});
}

TEST_CASE("StartScan_WhenAColumnBlockIsGiven_ReadsItsColumnsOnEachLine")
{
    TestEditor editor("abcdef\r\na\tbc\r\nab");
    editor.FileSettings().SetTabSpacing(wideTabs);
    const Square block{Position{5, 0}, Position{1, 2}};

    CHECK(Scan(editor.View(), EBlockMode::Column, &block) ==
          std::vector<ScannedLine>{{0, 1, 5, L"bcde"}, {1, 1, 3, L"\tb"}, {2, 1, 2, L"b"}});
}

TEST_CASE("StartScan_WhenAColumnBlockEndsPastTheText_KeepsItsColumns")
{
    TestEditor editor("abcdef\r\nabcdef");
    const Square block{Position{1, 0}, Position{3, 4}};

    CHECK(Scan(editor.View(), EBlockMode::Column, &block) ==
          std::vector<ScannedLine>{{0, 1, 3, L"bc"}, {1, 1, 3, L"bc"}});
}

TEST_CASE("GetScanLine_WhenTheBlockStartsPastTheEndOfTheLine_ReadsNothing")
{
    TestEditor editor("abcdef\r\nab");
    const Square block{Position{3, 0}, Position{5, 1}};

    CHECK(Scan(editor.View(), EBlockMode::Column, &block) ==
          std::vector<ScannedLine>{{0, 3, 5, L"de"}, {1, 2, 2, L""}});
}

TEST_CASE("PutLine_WhenTheScanIsOnAColumnBlock_ReplacesOnlyItsColumns")
{
    TestEditor editor("abcdef\r\nghijkl");
    const Square block{Position{1, 0}, Position{3, 1}};
    editor.View().StartScan(EBlockMode::Column, &block);

    editor.View().PutLine(L"XYZ");
    editor.View().Next();
    editor.View().PutLine(L"");
    editor.View().StopScan();

    CHECK(editor.Line(0) == L"aXYZdef");
    CHECK(editor.Line(1) == L"gjkl");
}

TEST_CASE("Next_WhenTheLastLineIsReached_ReturnsFalse")
{
    TestEditor editor("ab\r\ncd");
    editor.View().StartScan(EBlockMode::Stream, nullptr);

    CHECK(editor.View().Next());
    CHECK_FALSE(editor.View().Next());
    CHECK(editor.View().Eof());
}

TEST_CASE("ScanAndReplaceText_WhenAStreamBlockIsSelected_RewritesOnlyTheSelectedTextAndRevealsChangedLines")
{
    TestEditor editor("select a\r\nFROM\r\ndual");
    Select(editor, EBlockMode::Stream, Square{Position{7, 0}, Position{2, 2}});

    editor.View().ScanAndReplaceText(EditContext::UpperText, false);

    CHECK(editor.Line(0) == L"select A");
    CHECK(editor.Line(1) == L"FROM");
    CHECK(editor.Line(2) == L"DUal");
    CHECK(editor.View().RevealedLines() == std::vector<int>{0, 2});
}

TEST_CASE("ScanAndReplaceText_WhenUndone_RestoresTheTextAndTheSelection")
{
    TestEditor editor("select a");
    const Square selection{Position{0, 0}, Position{6, 0}};
    Select(editor, EBlockMode::Stream, selection);
    editor.View().ScanAndReplaceText(EditContext::UpperText, false);
    REQUIRE(editor.View().CanUndo());

    editor.View().Undo();

    CHECK(editor.Line(0) == L"select a");
    Square restored;
    editor.View().GetSelection(restored);
    CHECK(restored.start == selection.start);
    CHECK(restored.end == selection.end);
}

TEST_CASE("ScanAndReplaceText_WhenTheCurrentWordIsAskedAndTheCursorIsOnAWord_RewritesThatWord")
{
    TestEditor editor("select dual from x");
    REQUIRE(editor.View().MoveTo(Position{9, 0}));

    editor.View().ScanAndReplaceText(EditContext::UpperText, true);

    CHECK(editor.Line(0) == L"select DUAL from x");
}

TEST_CASE("ScanAndReplaceText_WhenNothingIsSelected_ChangesNothing")
{
    TestEditor editor("select dual");
    REQUIRE(editor.View().MoveTo(Position{9, 0}));

    editor.View().ScanAndReplaceText(EditContext::UpperText, false);

    CHECK(editor.Line(0) == L"select dual");
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("ScanAndReplaceText_WhenTheToolRefusesALine_StopsThere")
{
    TestEditor editor("select\r\ndual");
    Select(editor, EBlockMode::Stream, Square{Position{0, 0}, Position{4, 1}});

    editor.View().ScanAndReplaceText(RefuseEveryLine, false);

    CHECK(editor.Line(0) == L"select");
    CHECK(editor.View().RevealedLines().empty());
}

TEST_CASE("ScanAndReplaceText_WhenTheCaseToolsRun_ChangeTheCaseOfTheSelection")
{
    TestEditor editor("sELect dual");
    Select(editor, EBlockMode::Stream, Square{Position{0, 0}, Position{11, 0}});

    editor.View().ScanAndReplaceText(EditContext::LowerText, false);
    CHECK(editor.Line(0) == L"select dual");

    editor.View().ScanAndReplaceText(EditContext::CapitalizeText, false);
    CHECK(editor.Line(0) == L"Select Dual");

    editor.View().ScanAndReplaceText(EditContext::InvertCaseText, false);
    CHECK(editor.Line(0) == L"sELECT dUAL");
}

TEST_CASE("ScanAndReplaceText_WhenTabifyingAColumnBlock_PlacesTheTabStopsFromTheLineStart")
{
    TestEditor editor("ab      x\r\nab  y");
    editor.FileSettings().SetTabSpacing(wideTabs);
    Select(editor, EBlockMode::Column, Square{Position{2, 0}, Position{9, 1}});

    editor.View().ScanAndReplaceText(EditContext::TabifyText, false);

    CHECK(editor.Line(0) == L"ab\t\tx");
    CHECK(editor.Line(1) == L"ab\ty");
}

TEST_CASE("ScanAndReplaceText_WhenTabifyingLeadingSpaces_LeavesTheInnerSpaces")
{
    TestEditor editor("    a    b");
    editor.FileSettings().SetTabSpacing(wideTabs);
    Select(editor, EBlockMode::Stream, Square{Position{0, 0}, Position{10, 0}});

    editor.View().ScanAndReplaceText(EditContext::TabifyLeadingSpaces, false);

    CHECK(editor.Line(0) == L"\ta    b");
}

TEST_CASE("ScanAndReplaceText_WhenUntabifying_ExpandsTheTabsToTheirColumns")
{
    TestEditor editor("\ta\tb\r\n\ta\tb");
    editor.FileSettings().SetTabSpacing(wideTabs);
    Select(editor, EBlockMode::Stream, Square{Position{0, 0}, Position{9, 0}});

    editor.View().ScanAndReplaceText(EditContext::UntabifyText, false);
    Select(editor, EBlockMode::Stream, Square{Position{0, 1}, Position{9, 1}});
    editor.View().ScanAndReplaceText(EditContext::UntabifyLeadingSpaces, false);

    CHECK(editor.Line(0) == L"    a   b");
    CHECK(editor.Line(1) == L"    a\tb");
}

TEST_CASE("ScanAndReplaceText_WhenJustifyingAColumnBlock_AlignsEachLineInTheBlockWidth")
{
    TestEditor editor("|  ab  |\r\n|  ab  |\r\n|  ab  |");
    Select(editor, EBlockMode::Column, Square{Position{1, 0}, Position{7, 0}});
    editor.View().ScanAndReplaceText(EditContext::ColumnLeftJustify, false);
    Select(editor, EBlockMode::Column, Square{Position{1, 1}, Position{7, 1}});
    editor.View().ScanAndReplaceText(EditContext::ColumnRightJustify, false);
    Select(editor, EBlockMode::Column, Square{Position{1, 2}, Position{7, 2}});

    editor.View().ScanAndReplaceText(EditContext::ColumnCenterJustify, false);

    CHECK(editor.Line(0) == L"|ab    |");
    CHECK(editor.Line(1) == L"|    ab|");
    CHECK(editor.Line(2) == L"|  ab  |");
}

TEST_CASE("ScanAndReplaceText_WhenTrimming_RemovesTheSpacesEachToolTargets")
{
    TestEditor editor("  a   b  \r\n  a   b  \r\n  a   b  ");
    editor.Global().SetTruncateSpaces(
        false); // or the storage drops the trailing spaces of every line it writes
    Select(editor, EBlockMode::Stream, Square{Position{0, 0}, Position{9, 0}});
    editor.View().ScanAndReplaceText(EditContext::TrimLeadingSpaces, false);
    Select(editor, EBlockMode::Stream, Square{Position{0, 1}, Position{9, 1}});
    editor.View().ScanAndReplaceText(EditContext::TrimTrailingSpaces, false);
    Select(editor, EBlockMode::Stream, Square{Position{0, 2}, Position{9, 2}});

    editor.View().ScanAndReplaceText(EditContext::TrimExcessiveSpaces, false);

    CHECK(editor.Line(0) == L"a   b"); // the trailing blanks too
    CHECK(editor.Line(1) == L"  a   b");
    CHECK(editor.Line(2) == L"  a b"); // the leading blanks stay
}
