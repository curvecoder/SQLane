// EditContext, OEContextColumns.cpp: the edits of a column selection (typing, surrounding, indenting,
// deleting), with the tabs they turn into spaces first and what Undo brings back.
#include "OpenEditor/BlockMode.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"
#include "TestEditor.h"

#include <doctest/doctest.h>

#include <vector>

using OpenEditor::EBlockMode;
using OpenEditor::Position;
using OpenEditor::Square;
using OpenEditor::SurroundPair;

namespace {

constexpr int wideTabs = 4;

Square SelectionOf(TestEditor& editor)
{
    Square selection;
    editor.View().GetSelection(selection);
    return selection;
}

// The text class of the application: tabs are kept, every `tabSpacing` columns.
void KeepTabs(TestEditor& editor, int tabSpacing)
{
    editor.FileSettings().SetTabExpand(false);
    editor.FileSettings().SetTabSpacing(tabSpacing);
}

// A column selection from `start` to `end` with the cursor at its end, as Alt and the mouse leave it.
void SelectColumns(TestEditor& editor, Position start, Position end)
{
    editor.View().SetBlockMode(EBlockMode::Column);
    editor.View().SetSelection(Square{start, end});
    REQUIRE(editor.View().MoveTo(end, true));
}

} // namespace

TEST_CASE("UntabifyForColumnarOperation_WhenATabCrossesTheBlock_TurnsItIntoSpacesAndKeepsTheSelection")
{
    TestEditor editor("a\tb\r\nc\td");
    KeepTabs(editor, wideTabs);
    SelectColumns(editor, Position{1, 0}, Position{2, 1});

    editor.View().UntabifyForColumnarOperation(Square{Position{1, 0}, Position{2, 1}});

    CHECK(editor.Line(0) == L"a   b");
    CHECK(editor.Line(1) == L"c   d");
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{2, 1});
}

TEST_CASE("UntabifyForColumnarOperation_WhenATabIsPastTheNextTabStop_KeepsIt")
{
    TestEditor editor("a\t\tb");
    KeepTabs(editor, wideTabs);
    SelectColumns(editor, Position{0, 0}, Position{1, 0});

    editor.View().UntabifyForColumnarOperation(Square{Position{1, 0}, Position{0, 0}});

    CHECK(editor.Line(0) == L"a   \tb");
}

TEST_CASE("UntabifyForColumnarOperation_WhenTheLinesHaveNoTab_LeavesNothingToUndo")
{
    TestEditor editor("abc\r\ndef");
    SelectColumns(editor, Position{1, 0}, Position{2, 1});

    editor.View().UntabifyForColumnarOperation(Square{Position{1, 0}, Position{2, 1}});

    CHECK(editor.Line(0) == L"abc");
    CHECK(editor.View().RevealedLines().empty());
}

TEST_CASE("ColumnarInsert_WhenTheSelectionHasNoWidth_TypesTheCharacterOnEachLine")
{
    TestEditor editor("abc\r\ndef\r\nghi");
    SelectColumns(editor, Position{1, 0}, Position{1, 2});

    editor.View().ColumnarInsert(L'x');

    CHECK(editor.Line(0) == L"axbc");
    CHECK(editor.Line(1) == L"dxef");
    CHECK(editor.Line(2) == L"gxhi");
    CHECK(SelectionOf(editor).start == Position{2, 0});
    CHECK(SelectionOf(editor).end == Position{2, 2});
    CHECK(editor.View().GetPosition() == Position{2, 2});
}

TEST_CASE("ColumnarInsert_WhenTheSelectionHasWidth_ReplacesItsColumnsWithTheCharacter")
{
    TestEditor editor("abcd\r\nefgh\r\nijkl");
    SelectColumns(editor, Position{1, 0}, Position{3, 1});

    editor.View().ColumnarInsert(L'x');

    CHECK(editor.Line(0) == L"axxd");
    CHECK(editor.Line(1) == L"exxh");
    CHECK(editor.Line(2) == L"ijkl");
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{3, 1});
    CHECK(editor.View().GetPosition() == Position{3, 1});
}

TEST_CASE("ColumnarInsert_WhenTheSelectionIsReversed_TypesOnTheSameColumns")
{
    TestEditor editor("abc\r\ndef");
    SelectColumns(editor, Position{1, 1}, Position{1, 0});

    editor.View().ColumnarInsert(L'x');

    CHECK(editor.Line(0) == L"axbc");
    CHECK(editor.Line(1) == L"dxef");
    CHECK(SelectionOf(editor).start == Position{2, 0});
    CHECK(SelectionOf(editor).end == Position{2, 1});
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("ColumnarInsert_WhenATabIsUnderTheSelection_TurnsItIntoSpacesFirst")
{
    TestEditor editor("a\tb\r\nc\td");
    KeepTabs(editor, wideTabs);
    SelectColumns(editor, Position{2, 0}, Position{2, 1});

    editor.View().ColumnarInsert(L'x');

    CHECK(editor.Line(0) == L"a x  b");
    CHECK(editor.Line(1) == L"c x  d");
}

TEST_CASE("ColumnarInsert_WhenAShortLineIsInTheSelection_PadsItUpToTheColumn")
{
    TestEditor editor("abc\r\nd\r\nefg");
    SelectColumns(editor, Position{2, 0}, Position{2, 2});

    editor.View().ColumnarInsert(L'x');

    CHECK(editor.Line(0) == L"abxc");
    CHECK(editor.Line(1) == L"d x");
    CHECK(editor.Line(2) == L"efxg");
}

TEST_CASE("ColumnarInsert_WhenTheRevealSettingIsOn_RevealsEachLineOfTheSelection")
{
    TestEditor editor("abc\r\ndef\r\nghi");
    SelectColumns(editor, Position{1, 0}, Position{1, 2});

    editor.View().ColumnarInsert(L'x');

    CHECK(editor.View().RevealedLines() == std::vector<int>{0, 1, 2});
}

TEST_CASE("ColumnarInsert_WhenTheRevealSettingIsOff_RevealsNoLine")
{
    TestEditor editor("abc\r\ndef\r\nghi");
    editor.Global().SetColInsertRevealLine(false);
    SelectColumns(editor, Position{1, 0}, Position{1, 2});

    editor.View().ColumnarInsert(L'x');

    CHECK(editor.View().RevealedLines().empty());
}

TEST_CASE("ColumnarInsert_WhenUndone_BringsBackTheTextTheSelectionAndTheCursor")
{
    TestEditor editor("abcd\r\nefgh");
    SelectColumns(editor, Position{1, 0}, Position{3, 1});

    editor.View().ColumnarInsert(L'x');
    editor.View().Undo();

    CHECK(editor.Line(0) == L"abcd");
    CHECK(editor.Line(1) == L"efgh");
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{3, 1});
    CHECK(editor.View().GetPosition() == Position{3, 1});
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("ColumnarInsert_WhenUndoneAndRedone_TypesAgain")
{
    TestEditor editor("abc\r\ndef");
    SelectColumns(editor, Position{1, 0}, Position{1, 1});

    editor.View().ColumnarInsert(L'x');
    editor.View().Undo();
    editor.View().Redo();

    CHECK(editor.Line(0) == L"axbc");
    CHECK(editor.Line(1) == L"dxef");
    CHECK(SelectionOf(editor).start == Position{2, 0});
    CHECK(SelectionOf(editor).end == Position{2, 1});
    CHECK(editor.View().GetPosition() == Position{2, 1});
}

TEST_CASE("ColumnarSurround_WhenTheSelectionHasWidth_WrapsItsColumnsOnEachLine")
{
    TestEditor editor("abc\r\ndef");
    SelectColumns(editor, Position{1, 0}, Position{2, 1});

    editor.View().ColumnarSurround(SurroundPair{L'(', L')'});

    CHECK(editor.Line(0) == L"a(b)c");
    CHECK(editor.Line(1) == L"d(e)f");
    CHECK(SelectionOf(editor).start == Position{2, 0});
    CHECK(SelectionOf(editor).end == Position{3, 1});
    CHECK(editor.View().GetPosition() == Position{3, 1});
}

TEST_CASE("ColumnarSurround_WhenALineIsShorterThanTheSelection_PadsItBeforeTheCloser")
{
    TestEditor editor("a\r\nbcd");
    SelectColumns(editor, Position{1, 0}, Position{3, 1});

    editor.View().ColumnarSurround(SurroundPair{L'[', L']'});

    CHECK(editor.Line(0) == L"a[  ]");
    CHECK(editor.Line(1) == L"b[cd]");
}

TEST_CASE("ColumnarSurround_WhenTheSelectionGoesBelowTheText_LeavesTheMissingLines")
{
    TestEditor editor("abc");
    SelectColumns(editor, Position{1, 0}, Position{2, 2});

    editor.View().ColumnarSurround(SurroundPair{L'(', L')'});

    CHECK(editor.Line(0) == L"a(b)c");
    CHECK(editor.View().GetLineCount() == 1);
}

TEST_CASE("ColumnarSurround_WhenATabIsUnderAnEdge_TurnsItIntoSpacesFirst")
{
    TestEditor editor("a\tb");
    KeepTabs(editor, wideTabs);
    SelectColumns(editor, Position{2, 0}, Position{5, 0});

    editor.View().ColumnarSurround(SurroundPair{L'(', L')'});

    CHECK(editor.Line(0) == L"a (  b)");
}

TEST_CASE("ColumnarSurround_WhenUndone_RemovesBothCharactersOfEachLine")
{
    TestEditor editor("abc\r\ndef");
    SelectColumns(editor, Position{1, 0}, Position{2, 1});

    editor.View().ColumnarSurround(SurroundPair{L'(', L')'});
    editor.View().Undo();

    CHECK(editor.Line(0) == L"abc");
    CHECK(editor.Line(1) == L"def");
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{2, 1});
    CHECK(editor.View().GetPosition() == Position{2, 1});
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("ColumnarIndent_WhenTheSelectionIsInsideTheText_IndentsEachLineFromItsStartColumn")
{
    TestEditor editor("ab\r\ncd");
    SelectColumns(editor, Position{1, 0}, Position{1, 1});

    editor.View().ColumnarIndent();

    CHECK(editor.Line(0) == L"a b");
    CHECK(editor.Line(1) == L"c d");
    CHECK(SelectionOf(editor).start == Position{2, 0});
    CHECK(SelectionOf(editor).end == Position{2, 1});
    CHECK(editor.View().GetPosition() == Position{2, 1});
}

TEST_CASE("ColumnarIndent_WhenTheSelectionStartsAtAnIndentStop_MovesItAFullIndent")
{
    TestEditor editor("abcd\r\nefgh");
    SelectColumns(editor, Position{2, 0}, Position{3, 1});

    editor.View().ColumnarIndent();

    CHECK(editor.Line(0) == L"ab  cd");
    CHECK(editor.Line(1) == L"ef  gh");
    CHECK(SelectionOf(editor).start == Position{4, 0});
    CHECK(SelectionOf(editor).end == Position{5, 1});
    CHECK(editor.View().GetPosition() == Position{5, 1});
}

TEST_CASE("ColumnarIndent_WhenTheSelectionGoesBelowTheText_IndentsTheLinesOfTheText")
{
    TestEditor editor("ab");
    SelectColumns(editor, Position{1, 0}, Position{1, 2});

    editor.View().ColumnarIndent();

    CHECK(editor.Line(0) == L"a b");
    CHECK(editor.View().GetLineCount() == 1);
}

TEST_CASE("ColumnarIndent_WhenUndone_BringsBackTheTextAndTheSelection")
{
    TestEditor editor("ab\r\ncd");
    SelectColumns(editor, Position{1, 0}, Position{1, 1});

    editor.View().ColumnarIndent();
    editor.View().Undo();

    CHECK(editor.Line(0) == L"ab");
    CHECK(editor.Line(1) == L"cd");
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{1, 1});
    CHECK(editor.View().GetPosition() == Position{1, 1});
}

TEST_CASE("ColumnarUndent_WhenBlanksAreBeforeTheSelection_MovesItBackToThePreviousIndentStop")
{
    TestEditor editor("    ab\r\n    cd");
    SelectColumns(editor, Position{4, 0}, Position{5, 1});

    editor.View().ColumnarUndent();

    CHECK(editor.Line(0) == L"  ab");
    CHECK(editor.Line(1) == L"  cd");
    CHECK(SelectionOf(editor).start == Position{2, 0});
    CHECK(SelectionOf(editor).end == Position{3, 1});
    CHECK(editor.View().GetPosition() == Position{3, 1});
}

TEST_CASE("ColumnarUndent_WhenTheSelectionIsBetweenIndentStops_MovesItBackToTheStopBefore")
{
    TestEditor editor("     ab\r\n     cd");
    SelectColumns(editor, Position{5, 0}, Position{5, 1});

    editor.View().ColumnarUndent();

    CHECK(editor.Line(0) == L"    ab");
    CHECK(editor.Line(1) == L"    cd");
    CHECK(SelectionOf(editor).start == Position{4, 0});
    CHECK(SelectionOf(editor).end == Position{4, 1});
}

TEST_CASE("ColumnarUndent_WhenALineHasTextBeforeTheSelection_StopsAfterThatText")
{
    TestEditor editor("    ab\r\n  x ab");
    SelectColumns(editor, Position{4, 0}, Position{4, 1});

    editor.View().ColumnarUndent();

    CHECK(editor.Line(0) == L"   ab");
    CHECK(editor.Line(1) == L"  xab");
    CHECK(SelectionOf(editor).start == Position{3, 0});
    CHECK(SelectionOf(editor).end == Position{3, 1});
}

TEST_CASE("ColumnarUndent_WhenTextTouchesTheSelection_ChangesNothing")
{
    TestEditor editor("abcd\r\nefgh");
    SelectColumns(editor, Position{2, 0}, Position{2, 1});

    editor.View().ColumnarUndent();

    CHECK(editor.Line(0) == L"abcd");
    CHECK(editor.Line(1) == L"efgh");
    CHECK(SelectionOf(editor).start == Position{2, 0});
    CHECK(SelectionOf(editor).end == Position{2, 1});
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("ColumnarUndent_WhenTheSelectionStartsAtColumnZero_ChangesNothing")
{
    TestEditor editor("ab\r\ncd");
    SelectColumns(editor, Position{0, 0}, Position{1, 1});

    editor.View().ColumnarUndent();

    CHECK(editor.Line(0) == L"ab");
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("ColumnarUndent_WhenTheSelectionGoesBelowTheText_UndentsTheLinesOfTheText")
{
    TestEditor editor("    ab");
    SelectColumns(editor, Position{4, 0}, Position{4, 2});

    editor.View().ColumnarUndent();

    CHECK(editor.Line(0) == L"  ab");
    CHECK(editor.View().GetLineCount() == 1);
}

TEST_CASE("ColumnarUndent_WhenUndone_BringsBackTheBlanks")
{
    TestEditor editor("    ab\r\n    cd");
    SelectColumns(editor, Position{4, 0}, Position{5, 1});

    editor.View().ColumnarUndent();
    editor.View().Undo();

    CHECK(editor.Line(0) == L"    ab");
    CHECK(editor.Line(1) == L"    cd");
    CHECK(SelectionOf(editor).start == Position{4, 0});
    CHECK(SelectionOf(editor).end == Position{5, 1});
    CHECK(editor.View().GetPosition() == Position{5, 1});
}

TEST_CASE("ColumnarBackspace_WhenTheSelectionHasNoWidth_DeletesTheColumnBeforeItOnEachLine")
{
    TestEditor editor("abc\r\ndef");
    SelectColumns(editor, Position{2, 0}, Position{2, 1});

    editor.View().ColumnarBackspace();

    CHECK(editor.Line(0) == L"ac");
    CHECK(editor.Line(1) == L"df");
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{1, 1});
    CHECK(editor.View().GetPosition() == Position{1, 1});
}

TEST_CASE("ColumnarBackspace_WhenTheSelectionIsAtColumnZero_ChangesNothing")
{
    TestEditor editor("abc\r\ndef");
    SelectColumns(editor, Position{0, 0}, Position{0, 1});

    editor.View().ColumnarBackspace();

    CHECK(editor.Line(0) == L"abc");
    CHECK(SelectionOf(editor).start == Position{0, 0});
    CHECK(SelectionOf(editor).end == Position{0, 1});
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("ColumnarBackspace_WhenTheSelectionHasWidth_DeletesItsColumns")
{
    TestEditor editor("abcd\r\nefgh");
    SelectColumns(editor, Position{1, 0}, Position{3, 1});

    editor.View().ColumnarBackspace();

    CHECK(editor.Line(0) == L"ad");
    CHECK(editor.Line(1) == L"eh");
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{1, 1});
}

TEST_CASE("ColumnarBackspace_WhenUndone_BringsBackTheColumn")
{
    TestEditor editor("abc\r\ndef");
    SelectColumns(editor, Position{2, 0}, Position{2, 1});

    editor.View().ColumnarBackspace();
    editor.View().Undo();

    CHECK(editor.Line(0) == L"abc");
    CHECK(editor.Line(1) == L"def");
    CHECK(SelectionOf(editor).start == Position{2, 0});
    CHECK(SelectionOf(editor).end == Position{2, 1});
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("ColumnarDelete_WhenTheSelectionHasNoWidth_DeletesTheColumnAfterItOnEachLine")
{
    TestEditor editor("abc\r\ndef");
    SelectColumns(editor, Position{1, 0}, Position{1, 1});

    editor.View().ColumnarDelete();

    CHECK(editor.Line(0) == L"ac");
    CHECK(editor.Line(1) == L"df");
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{1, 1});
    CHECK(editor.View().GetPosition() == Position{1, 1});
}

TEST_CASE("ColumnarDelete_WhenTheSelectionIsPastTheEndOfTheLines_ChangesNoText")
{
    TestEditor editor("abc\r\ndef");
    editor.Global().SetCursorBeyondEOL(true);
    SelectColumns(editor, Position{5, 0}, Position{5, 1});

    editor.View().ColumnarDelete();

    CHECK(editor.Line(0) == L"abc");
    CHECK(editor.Line(1) == L"def");
    CHECK(SelectionOf(editor).start == Position{5, 0});
    CHECK(SelectionOf(editor).end == Position{5, 1});
}

TEST_CASE("ColumnarDelete_WhenTheSelectionHasWidth_DeletesItsColumns")
{
    TestEditor editor("abcd\r\nefgh");
    SelectColumns(editor, Position{1, 0}, Position{3, 1});

    editor.View().ColumnarDelete();

    CHECK(editor.Line(0) == L"ad");
    CHECK(editor.Line(1) == L"eh");
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{1, 1});
}

TEST_CASE("ColumnarDelete_WhenUndone_BringsBackTheColumn")
{
    TestEditor editor("abc\r\ndef");
    SelectColumns(editor, Position{1, 0}, Position{1, 1});

    editor.View().ColumnarDelete();
    editor.View().Undo();

    CHECK(editor.Line(0) == L"abc");
    CHECK(editor.Line(1) == L"def");
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{1, 1});
    CHECK_FALSE(editor.View().CanUndo());
}
