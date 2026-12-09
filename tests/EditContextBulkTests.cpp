// EditContext, OEContextBulk.cpp: the edits of whole lines (sort, bookmarked lines, blank lines), the code
// fragments and templates inserted at the cursor, and the search for the bracket or keyword that pairs with
// the one under the cursor.
#include "OpenEditor/BlockMode.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/OELanguageSupport.h"
#include "OpenEditor/OETemplates.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"
#include "OpenEditor/StorageString.h"
#include "TestEditor.h"

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <vector>

using OpenEditor::EBlockMode;
using OpenEditor::EBookmarkGroup;
using OpenEditor::LanguageSupport;
using OpenEditor::Position;
using OpenEditor::SortCtx;
using OpenEditor::Square;
using OpenEditor::Template;
using OpenEditor::TemplatePtr;

namespace {

constexpr int wideTabs = 4;

Square SelectionOf(TestEditor& editor)
{
    Square selection;
    editor.View().GetSelection(selection);
    return selection;
}

void SelectStream(TestEditor& editor, Position start, Position end)
{
    editor.View().SetSelection(Square{start, end});
    REQUIRE(editor.View().MoveTo(end, true));
}

SortCtx SortOnTheWholeLine()
{
    SortCtx order;
    order.mKeyStartColumn = 1;
    return order;
}

// One template of the PL/SQL class: `keyword` expands to `text`, with the cursor put at `cursor`, counted
// from the start of the text.
TemplatePtr TemplateOf(const char* keyword, const char* text, Position cursor)
{
    Template::Entry entry;
    entry.name = keyword;
    entry.keyword = keyword;
    entry.text = text;
    entry.curLine = cursor.line;
    entry.curPos = cursor.column;
    auto templates = std::make_shared<Template>();
    templates->AppendEntry(entry);
    return templates;
}

} // namespace

TEST_CASE("Sort_WhenDuplicatesAreRemoved_KeepsOneLineOfEachAndReportsHowManyWereRemoved")
{
    TestEditor editor("b\r\na\r\nb\r\na");
    SortCtx order = SortOnTheWholeLine();
    order.mRemoveDuplicates = true;

    editor.View().Sort(order);

    CHECK(editor.View().GetLineCount() == 2);
    CHECK(editor.Line(0) == L"a");
    CHECK(editor.Line(1) == L"b");
    CHECK(editor.View().Statuses().back() == "4 line(s) sorted, 2 duplicated line(s) removed.");
}

TEST_CASE("Sort_WhenTheOrderIsDescending_PutsTheGreatestKeyFirst")
{
    TestEditor editor("alpha\r\ncharlie\r\nbravo");
    SortCtx order = SortOnTheWholeLine();
    order.mKeyOrder = 1;

    editor.View().Sort(order);

    CHECK(editor.Line(0) == L"charlie");
    CHECK(editor.Line(1) == L"bravo");
    CHECK(editor.Line(2) == L"alpha");
}

TEST_CASE("Sort_WhenTwoLinesAreSelected_LeavesTheOtherLinesInPlace")
{
    TestEditor editor("d\r\nc\r\nb\r\na");
    SelectStream(editor, Position{0, 1}, Position{0, 3});

    editor.View().Sort(SortOnTheWholeLine());

    CHECK(editor.Line(0) == L"d");
    CHECK(editor.Line(1) == L"b");
    CHECK(editor.Line(2) == L"c");
    CHECK(editor.Line(3) == L"a");
    CHECK(SelectionOf(editor).start == Position{0, 1});
    CHECK(SelectionOf(editor).end == Position{0, 3});
}

TEST_CASE("Sort_WhenUndone_BringsBackTheOriginalOrder")
{
    TestEditor editor("charlie\r\nalpha\r\nbravo");
    editor.View().Sort(SortOnTheWholeLine());

    editor.View().Undo();

    CHECK(editor.Line(0) == L"charlie");
    CHECK(editor.Line(1) == L"alpha");
    CHECK(editor.Line(2) == L"bravo");
}

TEST_CASE("CopyBookmarkedLines_WhenTwoLinesAreBookmarked_AppendsThemToTheBufferWithALineBreakEach")
{
    TestEditor editor("a\r\nb\r\nc");
    editor.View().SetBookmark(0, EBookmarkGroup::Group1, true);
    editor.View().SetBookmark(2, EBookmarkGroup::Group1, true);
    std::wstring buffer = L"x";

    editor.View().CopyBookmarkedLines(buffer);

    CHECK(buffer == L"xa\r\nc\r\n");
}

TEST_CASE("CopyBookmarkedLines_WhenNoLineIsBookmarked_LeavesTheBufferUnchanged")
{
    TestEditor editor("a\r\nb");
    std::wstring buffer = L"x";

    editor.View().CopyBookmarkedLines(buffer);

    CHECK(buffer == L"x");
}

TEST_CASE("DeleteBookmarkedLines_WhenTwoLinesAreBookmarked_RemovesThemAndClearsTheSelection")
{
    TestEditor editor("a\r\nb\r\nc");
    editor.View().SetBookmark(0, EBookmarkGroup::Group1, true);
    editor.View().SetBookmark(2, EBookmarkGroup::Group1, true);
    SelectStream(editor, Position{0, 1}, Position{1, 1});
    const int adjustments = editor.View().CaretAdjustmentCount();

    editor.View().DeleteBookmarkedLines();

    CHECK(editor.View().GetLineCount() == 1);
    CHECK(editor.Line(0) == L"b");
    CHECK(editor.View().CaretAdjustmentCount() == adjustments + 1);
    CHECK(editor.View().IsSelectionEmpty());
}

TEST_CASE("DeleteBookmarkedLines_WhenUndone_BringsTheLinesBack")
{
    TestEditor editor("a\r\nb\r\nc");
    editor.View().SetBookmark(1, EBookmarkGroup::Group1, true);
    editor.View().DeleteBookmarkedLines();

    editor.View().Undo();

    CHECK(editor.View().GetLineCount() == 3);
    CHECK(editor.Line(1) == L"b");
}

TEST_CASE("DeleteBookmarkedLines_WhenNoLineIsBookmarked_LeavesTheTextAndTheCaret")
{
    TestEditor editor("a\r\nb");
    const int adjustments = editor.View().CaretAdjustmentCount();

    editor.View().DeleteBookmarkedLines();

    CHECK(editor.View().GetLineCount() == 2);
    CHECK(editor.View().CaretAdjustmentCount() == adjustments);
}

TEST_CASE("RemoveBlankLines_WhenAllAreRemoved_KeepsTheLineWhereTheSelectionEnds")
{
    TestEditor editor("a\r\n\r\nb\r\n\r\nc");
    SelectStream(editor, Position{0, 0}, Position{0, 3});

    editor.View().RemoveBlankLines(false);

    CHECK(editor.View().GetLineCount() == 4);
    CHECK(editor.Line(0) == L"a");
    CHECK(editor.Line(1) == L"b");
    CHECK(editor.Line(2).empty());
    CHECK(editor.Line(3) == L"c");
    CHECK(SelectionOf(editor).end == Position{0, 2});
    CHECK(editor.View().GetPosition() == Position{0, 2});
}

TEST_CASE("RemoveBlankLines_WhenOnlyExcessiveOnesAreRemoved_KeepsOneBlankLineOfEachRun")
{
    TestEditor editor("a\r\n\r\n\r\n\r\nb");
    SelectStream(editor, Position{0, 0}, Position{1, 4});

    editor.View().RemoveBlankLines(true);

    CHECK(editor.View().GetLineCount() == 3);
    CHECK(editor.Line(0) == L"a");
    CHECK(editor.Line(1).empty());
    CHECK(editor.Line(2) == L"b");
}

TEST_CASE("RemoveBlankLines_WhenTheSelectionStartsInsideALine_KeepsThatLine")
{
    TestEditor editor("\r\n\r\na\r\nb");
    SelectStream(editor, Position{1, 0}, Position{0, 3});

    editor.View().RemoveBlankLines(false);

    CHECK(editor.View().GetLineCount() == 3);
    CHECK(editor.Line(0).empty());
    CHECK(editor.Line(1) == L"a");
}

TEST_CASE("RemoveBlankLines_WhenNoLineIsBlank_LeavesTheTextAndTheSelection")
{
    TestEditor editor("a\r\nb\r\nc");
    SelectStream(editor, Position{0, 0}, Position{0, 2});

    editor.View().RemoveBlankLines(false);

    CHECK(editor.View().GetLineCount() == 3);
    CHECK(SelectionOf(editor).end == Position{0, 2});
}

TEST_CASE("AlignCodeFragment_WhenTheCursorIsIndented_IndentsTheLinesAfterTheFirstToItsColumn")
{
    TestEditor editor("  x");
    REQUIRE(editor.View().MoveTo(Position{2, 0}));
    std::wstring text;

    const int indent = editor.View().AlignCodeFragment(L"a\r\nb", text);

    CHECK(indent == 2);
    CHECK(text == L"a\n  b");
}

TEST_CASE("AlignCodeFragment_WhenTheBlockModeIsColumn_ReturnsZeroAndLeavesTheText")
{
    TestEditor editor("  x");
    editor.View().SetBlockMode(EBlockMode::Column);
    std::wstring text = L"kept";

    const int indent = editor.View().AlignCodeFragment(L"a\r\nb", text);

    CHECK(indent == 0);
    CHECK(text == L"kept");
}

TEST_CASE("ExpandTemplate_WhenTheWordUnderTheCursorIsAKeyword_ReplacesItAndPutsTheCursorInTheText")
{
    TestEditor editor("sel");
    REQUIRE(editor.View().MoveTo(Position{3, 0}));

    const bool expanded =
        editor.View().ExpandTemplate(TemplateOf("sel", "select * from dual", Position{7, 0}));

    CHECK(expanded);
    CHECK(editor.Line(0) == L"select * from dual");
    CHECK(editor.View().GetPosition() == Position{7, 0});
    CHECK(editor.View().IsSelectionEmpty());
}

TEST_CASE("ExpandTemplate_WhenTheTextHasTwoLines_IndentsTheSecondToTheWordAndItsCursor")
{
    TestEditor editor("  sel");
    REQUIRE(editor.View().MoveTo(Position{5, 0}));

    const bool expanded = editor.View().ExpandTemplate(TemplateOf("sel", "begin\r\nend;", Position{1, 1}));

    CHECK(expanded);
    CHECK(editor.Line(0) == L"  begin");
    CHECK(editor.Line(1) == L"  end;");
    CHECK(editor.View().GetPosition() == Position{3, 1});
}

TEST_CASE("ExpandTemplate_WhenAnIndexIsGiven_ReplacesTheSelectionAndRestoresTheColumnMode")
{
    TestEditor editor("ab cd");
    editor.View().SetBlockMode(EBlockMode::Column);
    editor.View().SetSelection(Square{Position{0, 0}, Position{2, 0}});

    const bool expanded = editor.View().ExpandTemplate(TemplateOf("zz", "xyz", Position{3, 0}), 0);

    CHECK(expanded);
    CHECK(editor.Line(0) == L"xyz cd");
    CHECK(editor.View().GetBlockMode() == EBlockMode::Column);
    CHECK(editor.View().GetPosition() == Position{3, 0});
}

TEST_CASE("ExpandTemplate_WhenNoKeywordMatches_ReturnsFalseAndLeavesTheText")
{
    TestEditor editor("abc");
    REQUIRE(editor.View().MoveTo(Position{3, 0}));

    const bool expanded = editor.View().ExpandTemplate(TemplateOf("sel", "select", Position{6, 0}));

    CHECK_FALSE(expanded);
    CHECK(editor.Line(0) == L"abc");
}

TEST_CASE("GetMatchInfo_WhenTheCursorIsOnAnOpeningBracket_GivesTheColumnsOfBothBrackets")
{
    TestEditor editor("\t(1)");
    editor.FileSettings().SetTabExpand(false);
    editor.FileSettings().SetTabSpacing(wideTabs);
    LanguageSupport::Match match;

    const bool found = editor.View().GetMatchInfo(Position{4, 0}, match);

    CHECK(found);
    CHECK_FALSE(match.broken);
    CHECK(match.line[0] == 0);
    CHECK(match.offset[0] == 4);
    CHECK(match.line[1] == 0);
    CHECK(match.offset[1] == 6);
}

TEST_CASE("GetMatchInfo_WhenTheCursorIsJustAfterTheClosingBracket_StepsBackToIt")
{
    TestEditor editor("(1)");
    LanguageSupport::Match match;

    const bool found = editor.View().GetMatchInfo(Position{3, 0}, match);

    CHECK(found);
    CHECK(match.offset[0] == 2);
    CHECK(match.offset[1] == 0);
}

TEST_CASE("GetMatchInfo_WhenTheBracketIsClosedByAnotherKind_ReportsABrokenMatch")
{
    TestEditor editor("(1]");
    LanguageSupport::Match match;

    const bool found = editor.View().GetMatchInfo(Position{0, 0}, match);

    CHECK(found);
    CHECK(match.broken);
}

TEST_CASE("GetMatchInfo_WhenThereIsNoBracket_ReturnsFalse")
{
    TestEditor editor("abc");
    LanguageSupport::Match match;

    CHECK_FALSE(editor.View().GetMatchInfo(Position{1, 0}, match));
}

TEST_CASE("FindMatch_WhenSelecting_SelectsFromTheOpenerToAfterTheCloser")
{
    TestEditor editor("select (1) from dual");
    REQUIRE(editor.View().MoveTo(Position{7, 0}));

    editor.View().FindMatch(true);

    CHECK(SelectionOf(editor).start == Position{7, 0});
    CHECK(SelectionOf(editor).end == Position{10, 0});
    CHECK(editor.View().GetPosition() == Position{10, 0});
}

TEST_CASE("FindMatch_WhenNotSelecting_ClearsTheSelection")
{
    TestEditor editor("select (1) from dual");
    SelectStream(editor, Position{0, 0}, Position{7, 0});

    editor.View().FindMatch();

    CHECK(editor.View().IsSelectionEmpty());
    CHECK(editor.View().GetPosition() == Position{9, 0});
}

TEST_CASE("FindMatch_WhenTheDocumentIsEmpty_ReportsThatNoMatchWasFound")
{
    TestEditor editor("");

    editor.View().FindMatch();

    CHECK(editor.View().Statuses() == std::vector<std::string>{"Match not found."});
    CHECK(editor.View().GetPosition() == Position{0, 0});
}

TEST_CASE("GetMatchInfo_WhenTheDocumentIsEmpty_FindsNothing")
{
    TestEditor editor("");
    LanguageSupport::Match match;

    CHECK_FALSE(editor.View().GetMatchInfo(Position{0, 0}, match));
}

TEST_CASE("FindMatch_WhenNothingPairs_ReportsThatNoMatchWasFound")
{
    TestEditor editor("abc");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().FindMatch();

    CHECK(editor.View().Statuses() == std::vector<std::string>{"Match not found."});
    CHECK(editor.View().GetPosition() == Position{1, 0});
}
