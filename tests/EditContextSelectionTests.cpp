// EditContext, OEContextSelection.cpp: undo and redo with the selection they bring back, and the selection
// itself (set, clear, whole lines, the whole text, a line, extended by the cursor) with the repaints it asks
// of the view.
#include "OpenEditor/BlockMode.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"
#include "TestEditor.h"

#include <doctest/doctest.h>

#include <utility>
#include <vector>

using OpenEditor::EBlockMode;
using OpenEditor::Position;
using OpenEditor::Square;

namespace {

constexpr int wideTabs = 4;

using LineRanges = std::vector<std::pair<int, int>>;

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

// A stream selection from `start` to `end` with the cursor at its end, deleted as Del deletes it.
void DeleteSelection(TestEditor& editor, Position start, Position end)
{
    editor.View().SetSelection(Square{start, end});
    REQUIRE(editor.View().MoveTo(end));
    editor.View().DeleteBlock();
}

} // namespace

TEST_CASE("Undo_AfterDeletingAStreamSelection_RestoresTheTextTheSelectionAndTheCursor")
{
    TestEditor editor("abc\r\ndef");
    DeleteSelection(editor, Position{1, 0}, Position{2, 1});
    REQUIRE(editor.Line(0) == L"af");

    editor.View().Undo();

    CHECK(editor.Line(0) == L"abc");
    CHECK(editor.Line(1) == L"def");
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{2, 1});
    CHECK(editor.View().GetPosition() == Position{2, 1});
}

TEST_CASE("Undo_WhenTheLinesKeepTheirTabs_ConvertsTheSavedIndexesBackToColumns")
{
    TestEditor editor("\tabc");
    KeepTabs(editor, wideTabs);
    DeleteSelection(editor, Position{5, 0}, Position{6, 0});
    REQUIRE(editor.Line(0) == L"\tac");

    editor.View().Undo();

    CHECK(editor.Line(0) == L"\tabc");
    CHECK(SelectionOf(editor).start == Position{5, 0});
    CHECK(SelectionOf(editor).end == Position{6, 0});
    CHECK(editor.View().GetPosition() == Position{6, 0});
}

TEST_CASE("Undo_AfterDeletingAnAlternativeColumnSelection_RestoresTheAlternativeColumnMode")
{
    TestEditor editor("abc\r\ndef");
    editor.View().SetBlockMode(EBlockMode::Column, true);
    DeleteSelection(editor, Position{1, 0}, Position{2, 1});
    editor.View().ClearSelection(true);
    REQUIRE(editor.View().GetBlockMode() == EBlockMode::Stream);

    editor.View().Undo();

    CHECK(editor.Line(0) == L"abc");
    CHECK(editor.Line(1) == L"def");
    CHECK(editor.View().GetBlockMode() == EBlockMode::Column);
    CHECK(editor.View().IsAltColumnarMode());
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{2, 1});
}

TEST_CASE("Undo_WhenTheActionSavedNoSelection_ClearsTheSelectionAndTheAlternativeColumnMode")
{
    TestEditor editor("abc");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));
    editor.View().Insert(L'x');
    editor.View().SetBlockMode(EBlockMode::Column, true);
    editor.View().SetSelection(Square{Position{0, 0}, Position{2, 0}});

    editor.View().Undo();

    CHECK(editor.Line(0) == L"abc");
    CHECK(editor.View().IsSelectionEmpty());
    CHECK(editor.View().GetBlockMode() == EBlockMode::Stream);
    CHECK_FALSE(editor.View().IsAltColumnarMode());
    CHECK(editor.View().GetPosition() == Position{1, 0});
}

TEST_CASE("Undo_WhenNothingCanBeUndone_KeepsTheSelectionAndTheCursor")
{
    TestEditor editor("abc");
    editor.View().SetSelection(Square{Position{0, 0}, Position{2, 0}});
    REQUIRE(editor.View().MoveTo(Position{2, 0}));

    editor.View().Undo();

    CHECK(SelectionOf(editor).start == Position{0, 0});
    CHECK(SelectionOf(editor).end == Position{2, 0});
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("Redo_AfterUndoingAStreamDeletion_DeletesAgainAndLeavesTheCursorWithoutSelection")
{
    TestEditor editor("abc\r\ndef");
    DeleteSelection(editor, Position{1, 0}, Position{2, 1});
    editor.View().Undo();

    editor.View().Redo();

    CHECK(editor.Line(0) == L"af");
    CHECK(editor.View().GetLineCount() == 1);
    CHECK(editor.View().IsSelectionEmpty());
    CHECK(editor.View().GetPosition() == Position{1, 0});
}

TEST_CASE("Redo_WhenTheSelectionBroughtBackIsEmpty_RepaintsTheOldSelectionWithoutRepaintingTheCursorLine")
{
    TestEditor editor("a\r\nbbbb\r\ncccc\r\ndddd\r\ne");
    editor.View().HighlightCurrentLine(false);
    DeleteSelection(editor, Position{1, 1}, Position{2, 2});
    editor.View().Undo();
    editor.View().ForgetInvalidatedLines();

    editor.View().Redo();

    CHECK(editor.View().InvalidatedLines() == LineRanges{{1, 2}, {1, 2}});
    CHECK(editor.View().IsSelectionEmpty());
    CHECK(editor.View().GetPosition() == Position{1, 1});
}

TEST_CASE("Redo_AfterUndoingAColumnDeletion_RestoresTheEmptiedColumnSelection")
{
    TestEditor editor("abc\r\ndef");
    editor.View().SetBlockMode(EBlockMode::Column);
    DeleteSelection(editor, Position{1, 0}, Position{2, 1});
    editor.View().Undo();

    editor.View().Redo();

    CHECK(editor.View().GetBlockMode() == EBlockMode::Column);
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{1, 1});
    CHECK(editor.View().GetPosition() == Position{1, 1});
}

TEST_CASE("Redo_WhenTheActionSavedNoSelection_ClearsTheSelectionAndTheAlternativeColumnMode")
{
    TestEditor editor("abc");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));
    editor.View().Insert(L'x');
    editor.View().Undo();
    editor.View().SetBlockMode(EBlockMode::Column, true);
    editor.View().SetSelection(Square{Position{0, 0}, Position{2, 0}});

    editor.View().Redo();

    CHECK(editor.Line(0) == L"axbc");
    CHECK(editor.View().IsSelectionEmpty());
    CHECK(editor.View().GetBlockMode() == EBlockMode::Stream);
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("Redo_WhenNothingCanBeRedone_KeepsTheSelectionAndTheCursor")
{
    TestEditor editor("abc");
    editor.View().SetSelection(Square{Position{0, 0}, Position{2, 0}});
    REQUIRE(editor.View().MoveTo(Position{2, 0}));

    editor.View().Redo();

    CHECK(SelectionOf(editor).start == Position{0, 0});
    CHECK(SelectionOf(editor).end == Position{2, 0});
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("ClearSelection_WhenTheSelectionIsAStream_RepaintsItsLines")
{
    TestEditor editor("ab\r\ncd\r\nef");
    editor.View().SetSelection(Square{Position{1, 0}, Position{1, 2}});
    editor.View().ForgetInvalidatedLines();

    editor.View().ClearSelection();

    CHECK(editor.View().InvalidatedLines() == LineRanges{{0, 2}});
    CHECK(editor.View().IsSelectionEmpty());
}

TEST_CASE("ClearSelection_WhenTheSelectionIsCleared_CollapsesItOnItsEnd")
{
    TestEditor editor("ab\r\ncd\r\nef");
    editor.View().SetSelection(Square{Position{1, 0}, Position{1, 2}});
    editor.View().ClearSelection();
    editor.View().ForgetInvalidatedLines();

    editor.View().SetBlockMode(EBlockMode::Stream);

    CHECK(editor.View().InvalidatedLines() == LineRanges{{2, 2}});
}

TEST_CASE("ClearSelection_WhenTheSelectionIsAColumn_RepaintsItsRectangle")
{
    TestEditor editor("ab\r\ncd\r\nef");
    editor.View().SetBlockMode(EBlockMode::Column);
    editor.View().SetSelection(Square{Position{1, 0}, Position{2, 2}});
    editor.View().ForgetInvalidatedLines();
    const int repaints = editor.View().RepaintCount();

    editor.View().ClearSelection();

    CHECK(editor.View().RepaintCount() == repaints + 1);
    CHECK(editor.View().InvalidatedLines().empty());
    CHECK(editor.View().IsSelectionEmpty());
}

TEST_CASE("ClearSelection_WhenThereIsNoSelection_RepaintsNothing")
{
    TestEditor editor("ab");
    const int repaints = editor.View().RepaintCount();

    editor.View().ClearSelection();

    CHECK(editor.View().RepaintCount() == repaints);
}

TEST_CASE("ClearSelection_WhenAskedToClearTheAlternativeColumnMode_ReturnsToTheStreamMode")
{
    TestEditor editor("ab\r\ncd");
    editor.View().SetBlockMode(EBlockMode::Column, true);
    editor.View().SetSelection(Square{Position{0, 0}, Position{1, 1}});

    editor.View().ClearSelection(true);

    CHECK(editor.View().GetBlockMode() == EBlockMode::Stream);
    CHECK_FALSE(editor.View().IsAltColumnarMode());
}

TEST_CASE("ClearSelection_WhenThereIsNoSelectionInTheAlternativeColumnMode_StillReturnsToTheStreamMode")
{
    TestEditor editor("ab\r\ncd");
    editor.View().SetBlockMode(EBlockMode::Column, true);

    editor.View().ClearSelection(true);

    CHECK(editor.View().GetBlockMode() == EBlockMode::Stream);
}

TEST_CASE("ClearSelection_WhenNotAskedToClearTheAlternativeColumnMode_KeepsIt")
{
    TestEditor editor("ab\r\ncd");
    editor.View().SetBlockMode(EBlockMode::Column, true);
    editor.View().SetSelection(Square{Position{0, 0}, Position{1, 1}});

    editor.View().ClearSelection();

    CHECK(editor.View().GetBlockMode() == EBlockMode::Column);
    CHECK(editor.View().IsAltColumnarMode());
}

TEST_CASE("ClearSelection_WhenTheColumnModeIsNotTheAlternativeOne_KeepsIt")
{
    TestEditor editor("ab\r\ncd");
    editor.View().SetBlockMode(EBlockMode::Column);
    editor.View().SetSelection(Square{Position{0, 0}, Position{1, 1}});

    editor.View().ClearSelection(true);

    CHECK(editor.View().GetBlockMode() == EBlockMode::Column);
}

TEST_CASE("ClearSelection_WhenTheCursorWasForcedPastTheEndOfTheLine_BringsItBackToTheText")
{
    TestEditor editor("ab");
    REQUIRE(editor.View().MoveTo(Position{10, 0}, true));
    editor.View().SetSelection(Square{Position{0, 0}, Position{1, 0}});

    editor.View().ClearSelection();

    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("ClearSelection_WhenThereIsNoSelection_LeavesAForcedCursorWhereItIs")
{
    TestEditor editor("ab");
    REQUIRE(editor.View().MoveTo(Position{10, 0}, true));

    editor.View().ClearSelection();

    CHECK(editor.View().GetPosition() == Position{10, 0});
}

TEST_CASE("ConvertSelectionToLines_WhenTheEndsAreInsideLines_SelectsTheWholeLinesAndForcesTheCursorToTheEnd")
{
    TestEditor editor("abc\r\ndef\r\nghi");
    editor.View().SetSelection(Square{Position{1, 0}, Position{2, 1}});

    editor.View().ConvertSelectionToLines();

    CHECK(SelectionOf(editor).start == Position{0, 0});
    CHECK(SelectionOf(editor).end == Position{0, 2});
    CHECK(editor.View().GetPosition() == Position{0, 2});
}

TEST_CASE("ConvertSelectionToLines_WhenTheSelectionIsAColumn_TurnsItIntoAStream")
{
    TestEditor editor("abc\r\ndef\r\nghi");
    editor.View().SetBlockMode(EBlockMode::Column, true);
    editor.View().SetSelection(Square{Position{1, 0}, Position{2, 1}});

    editor.View().ConvertSelectionToLines();

    CHECK(editor.View().GetBlockMode() == EBlockMode::Stream);
    CHECK_FALSE(editor.View().IsAltColumnarMode());
    CHECK(SelectionOf(editor).start == Position{0, 0});
    CHECK(SelectionOf(editor).end == Position{0, 2});
}

TEST_CASE("ConvertSelectionToLines_WhenTheSelectionIsReversed_PutsItInTextOrder")
{
    TestEditor editor("abc\r\ndef\r\nghi");
    editor.View().SetSelection(Square{Position{2, 1}, Position{1, 0}});

    editor.View().ConvertSelectionToLines();

    CHECK(SelectionOf(editor).start == Position{0, 0});
    CHECK(SelectionOf(editor).end == Position{0, 2});
}

TEST_CASE("ConvertSelectionToLines_WhenThereIsNoSelection_ChangesNothing")
{
    TestEditor editor("abc\r\ndef");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().ConvertSelectionToLines();

    CHECK(editor.View().IsSelectionEmpty());
    CHECK(editor.View().GetPosition() == Position{1, 0});
}

TEST_CASE("ConvertSelectionToLines_WhenTheSelectionAlreadyHoldsWholeLines_KeepsItAndTheCursor")
{
    TestEditor editor("abc\r\ndef\r\nghi");
    editor.View().SetSelection(Square{Position{0, 0}, Position{0, 2}});
    REQUIRE(editor.View().MoveTo(Position{1, 1}));

    editor.View().ConvertSelectionToLines();

    CHECK(SelectionOf(editor).start == Position{0, 0});
    CHECK(SelectionOf(editor).end == Position{0, 2});
    CHECK(editor.View().GetPosition() == Position{1, 1});
}

TEST_CASE("ConvertSelectionToLines_WhenTheSelectionEndsInAnEmptyLine_DoesNotTakeTheNextLine")
{
    TestEditor editor("abc\r\n\r\ndef");
    editor.View().SetSelection(Square{Position{1, 0}, Position{3, 1}});

    editor.View().ConvertSelectionToLines();

    CHECK(SelectionOf(editor).start == Position{0, 0});
    CHECK(SelectionOf(editor).end == Position{3, 1});
    CHECK(editor.View().GetPosition() == Position{3, 1});
}

TEST_CASE("ConvertSelectionToLines_WhenTheSelectionEndsOnTheLastLine_EndsPastTheTextWithTheCursor")
{
    TestEditor editor("abc\r\ndef");
    editor.View().SetSelection(Square{Position{0, 0}, Position{2, 1}});

    editor.View().ConvertSelectionToLines();

    CHECK(SelectionOf(editor).start == Position{0, 0});
    CHECK(SelectionOf(editor).end == Position{0, 2});
    CHECK(editor.View().GetPosition() == Position{0, 2});
}

TEST_CASE("SetSelection_WhenTheSelectionIsTheSame_RepaintsNothing")
{
    TestEditor editor("ab\r\ncd");
    editor.View().SetSelection(Square{Position{0, 0}, Position{1, 1}});
    const int repaints = editor.View().RepaintCount();

    editor.View().SetSelection(Square{Position{0, 0}, Position{1, 1}});

    CHECK(editor.View().RepaintCount() == repaints);
}

TEST_CASE("SetSelection_WhenTheSelectionIsAStream_RepaintsTheLinesOfTheOldThenOfTheNewSelection")
{
    TestEditor editor("ab\r\ncd\r\nef");
    editor.View().SetSelection(Square{Position{0, 0}, Position{1, 0}});
    editor.View().ForgetInvalidatedLines();

    editor.View().SetSelection(Square{Position{0, 1}, Position{1, 2}});

    CHECK(editor.View().InvalidatedLines() == LineRanges{{0, 0}, {1, 2}});
}

TEST_CASE("SetSelection_WhenTheSelectionIsAColumn_RepaintsTheOldThenTheNewRectangle")
{
    TestEditor editor("ab\r\ncd\r\nef");
    editor.View().SetBlockMode(EBlockMode::Column);
    editor.View().SetSelection(Square{Position{0, 0}, Position{1, 0}});
    editor.View().ForgetInvalidatedLines();
    const int repaints = editor.View().RepaintCount();

    editor.View().SetSelection(Square{Position{0, 1}, Position{1, 2}});

    CHECK(editor.View().RepaintCount() == repaints + 2);
    CHECK(editor.View().InvalidatedLines().empty());
}

TEST_CASE("SetSelection_WhenAskedToClearTheAlternativeColumnMode_SelectsAStream")
{
    TestEditor editor("ab\r\ncd");
    editor.View().SetBlockMode(EBlockMode::Column, true);
    editor.View().ForgetInvalidatedLines();

    editor.View().SetSelection(Square{Position{0, 0}, Position{1, 1}}, true);

    CHECK(editor.View().GetBlockMode() == EBlockMode::Stream);
    CHECK(editor.View().InvalidatedLines() == LineRanges{{0, 1}});
}

TEST_CASE("SetSelection_WhenTheSelectionIsReversed_KeepsItAsGiven")
{
    TestEditor editor("ab\r\ncd");

    editor.View().SetSelection(Square{Position{1, 1}, Position{0, 0}});

    CHECK(SelectionOf(editor).start == Position{1, 1});
    CHECK(SelectionOf(editor).end == Position{0, 0});
}

TEST_CASE("SelectAll_WhenTheTextHasLines_SelectsUpToTheEndOfTheLastLineWithTheCursorThere")
{
    TestEditor editor("ab\r\ncde");
    editor.View().SetBlockMode(EBlockMode::Column, true);

    editor.View().SelectAll();

    CHECK(editor.View().GetBlockMode() == EBlockMode::Stream);
    CHECK_FALSE(editor.View().IsAltColumnarMode());
    CHECK(SelectionOf(editor).start == Position{0, 0});
    CHECK(SelectionOf(editor).end == Position{3, 1});
    CHECK(editor.View().GetPosition() == Position{3, 1});
}

TEST_CASE("SelectAll_WhenTheTextIsEmpty_ChangesNothing")
{
    TestEditor editor("");
    editor.View().SetBlockMode(EBlockMode::Column);

    editor.View().SelectAll();

    CHECK(editor.View().IsSelectionEmpty());
    CHECK(editor.View().GetBlockMode() == EBlockMode::Column);
}

TEST_CASE("SelectLine_WhenTheLineIsInTheText_SelectsItWithItsLineBreakAndPutsTheCursorOnTheNextLine")
{
    TestEditor editor("ab\r\ncd\r\nef");
    editor.View().SetBlockMode(EBlockMode::Column, true);

    editor.View().SelectLine(1);

    CHECK(editor.View().GetBlockMode() == EBlockMode::Stream);
    CHECK(SelectionOf(editor).start == Position{0, 1});
    CHECK(SelectionOf(editor).end == Position{0, 2});
    CHECK(editor.View().GetPosition() == Position{0, 2});
}

TEST_CASE("SelectLine_WhenTheLineIsTheLastOne_EndsPastTheTextAndLeavesTheCursorOnTheLine")
{
    TestEditor editor("ab\r\ncd");

    editor.View().SelectLine(1);

    CHECK(SelectionOf(editor).start == Position{0, 1});
    CHECK(SelectionOf(editor).end == Position{0, 2});
    CHECK(editor.View().GetPosition() == Position{0, 1});
}

TEST_CASE("SelectLine_WhenTheLineIsBelowTheTextAndTheCursorMustStayInIt_OnlyClearsTheSelection")
{
    TestEditor editor("ab\r\ncd");
    editor.View().SetSelection(Square{Position{0, 0}, Position{1, 0}});

    editor.View().SelectLine(4);

    CHECK(editor.View().IsSelectionEmpty());
    CHECK(editor.View().GetPosition() == Position{0, 0});
}

TEST_CASE("SelectLine_WhenTheLineIsBelowTheTextAndTheCursorMayGoThere_SelectsIt")
{
    TestEditor editor("ab\r\ncd");
    editor.Global().SetCursorBeyondEOF(true);

    editor.View().SelectLine(4);

    CHECK(SelectionOf(editor).start == Position{0, 4});
    CHECK(SelectionOf(editor).end == Position{0, 5});
    CHECK(editor.View().GetPosition() == Position{0, 5});
}

TEST_CASE("SelectByCursor_WhenThereIsNoSelection_SelectsFromThePreviousPositionToTheCursor")
{
    TestEditor editor("abc\r\ndef");
    REQUIRE(editor.View().MoveTo(Position{2, 1}));

    editor.View().SelectByCursor(Position{1, 0});

    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{2, 1});
}

TEST_CASE("SelectByCursor_WhenThereIsASelection_MovesItsEndToTheCursor")
{
    TestEditor editor("abc\r\ndef\r\nghi");
    editor.View().SetSelection(Square{Position{1, 0}, Position{2, 0}});
    REQUIRE(editor.View().MoveTo(Position{2, 2}));

    editor.View().SelectByCursor(Position{2, 1});

    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{2, 2});
}

TEST_CASE("SelectByCursor_WhenTheSelectionIsAStream_RepaintsFromTheOldEndLineToTheNewOne")
{
    TestEditor editor("abc\r\ndef\r\nghi");
    editor.View().HighlightCurrentLine(false);
    editor.View().SetSelection(Square{Position{1, 0}, Position{2, 0}});
    REQUIRE(editor.View().MoveTo(Position{1, 2}));
    editor.View().ForgetInvalidatedLines();

    editor.View().SelectByCursor(Position{2, 0});

    CHECK(editor.View().InvalidatedLines() == LineRanges{{0, 2}});
}

TEST_CASE("SelectByCursor_WhenAColumnSelectionGrows_RepaintsTheOldThenTheNewRectangle")
{
    TestEditor editor("abc\r\ndef\r\nghi");
    editor.View().SetBlockMode(EBlockMode::Column);
    editor.View().SetSelection(Square{Position{1, 0}, Position{2, 0}});
    REQUIRE(editor.View().MoveTo(Position{2, 2}));
    editor.View().ForgetInvalidatedLines();
    const int repaints = editor.View().RepaintCount();

    editor.View().SelectByCursor(Position{2, 0});

    CHECK(editor.View().RepaintCount() == repaints + 2);
    CHECK(editor.View().InvalidatedLines().empty());
}

TEST_CASE("SelectByCursor_WhenAColumnSelectionStarts_RepaintsOnlyTheNewRectangle")
{
    TestEditor editor("abc\r\ndef\r\nghi");
    editor.View().SetBlockMode(EBlockMode::Column);
    REQUIRE(editor.View().MoveTo(Position{2, 2}));
    const int repaints = editor.View().RepaintCount();

    editor.View().SelectByCursor(Position{1, 0});

    CHECK(editor.View().RepaintCount() == repaints + 1);
}
