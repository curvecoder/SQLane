// EditContext, OEContextTyping.cpp: typing a character in insert and overwrite modes, Backspace and Delete,
// the removal of a line or of a word, and the blanks that fill the virtual space up to the cursor.
#include "OpenEditor/BlockMode.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"
#include "TestEditor.h"

#include <doctest/doctest.h>

#include <string>

using OpenEditor::EBlockMode;
using OpenEditor::Position;
using OpenEditor::Square;

namespace {

constexpr int wideTabs = 4;
constexpr int widestTabs = 8;

// The text class of the application: tabs are kept, every wideTabs (or widestTabs) columns.
void KeepTabs(TestEditor& editor, int tabSpacing)
{
    editor.FileSettings().SetTabExpand(false);
    editor.FileSettings().SetTabSpacing(tabSpacing);
}

} // namespace

TEST_CASE("Insert_WhenTheCursorIsInsideTheLine_InsertsTheCharacterAndMovesRight")
{
    TestEditor editor("abc");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().Insert(L'x');

    CHECK(editor.Line(0) == L"axbc");
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("Insert_WhenTheCursorIsBeyondTheEndOfTheLineAndTabsAreExpanded_PadsWithSpaces")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOL(true);
    REQUIRE(editor.View().MoveTo(Position{5, 0}));

    editor.View().Insert(L'x');

    CHECK(editor.Line(0) == L"ab   x");
    CHECK(editor.View().GetPosition() == Position{6, 0});
}

TEST_CASE("Insert_WhenTheCursorIsBeyondTheEndOfTheLineAndTabsAreKept_PadsWithTabsThenSpaces")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOL(true);
    KeepTabs(editor, wideTabs);
    REQUIRE(editor.View().MoveTo(Position{9, 0}));

    editor.View().Insert(L'x');

    CHECK(editor.Line(0) == L"ab\t\t x");
    CHECK(editor.View().GetPosition() == Position{10, 0});
}

TEST_CASE("Insert_WhenTheCursorIsBeyondTheEndOfTheLineInTheSameTabCell_PadsOnlyUpToTheCursor")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOL(true);
    KeepTabs(editor, widestTabs);
    REQUIRE(editor.View().MoveTo(Position{3, 0}));

    editor.View().Insert(L'x');

    CHECK(editor.Line(0) == L"ab x");
    CHECK(editor.View().GetPosition() == Position{4, 0});
}

TEST_CASE("Insert_WhenTheCursorIsBelowTheText_AddsTheLinesUpToIt")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOL(true);
    editor.Global().SetCursorBeyondEOF(true);
    REQUIRE(editor.View().MoveTo(Position{2, 2}));

    editor.View().Insert(L'x');

    CHECK(editor.View().GetLineCount() == 3);
    CHECK(editor.Line(1).empty());
    CHECK(editor.Line(2) == L"  x");
    CHECK(editor.View().GetPosition() == Position{3, 2});
}

TEST_CASE("Insert_WhenTheCharacterIsACarriageReturn_SplitsTheLine")
{
    TestEditor editor("abcd");
    REQUIRE(editor.View().MoveTo(Position{2, 0}));

    editor.View().Insert(L'\r');

    CHECK(editor.View().GetLineCount() == 2);
    CHECK(editor.Line(0) == L"ab");
    CHECK(editor.Line(1) == L"cd");
    CHECK(editor.View().GetPosition() == Position{0, 1});
}

TEST_CASE("Insert_WhenTheCharacterIsATab_IndentsToTheNextIndentStop")
{
    TestEditor editor("ab");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().Insert(L'\t');

    CHECK(editor.Line(0) == L"a b");
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("Insert_WhenTheCharacterIsATabAndTheIndentStopIsInTheSameTabCell_InsertsOnlyTheBlanksUpToTheStop")
{
    TestEditor editor("ab");
    KeepTabs(editor, widestTabs);
    editor.FileSettings().SetIndentSpacing(wideTabs);
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().Insert(L'\t');

    CHECK(editor.Line(0) == L"a   b");
    CHECK(editor.View().GetPosition() == Position{4, 0});
}

TEST_CASE("Insert_WhenUndone_RestoresTheLineAndTheCursor")
{
    TestEditor editor("abc");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));
    editor.View().Insert(L'x');

    editor.View().Undo();

    CHECK(editor.Line(0) == L"abc");
    CHECK(editor.View().GetPosition() == Position{1, 0});
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("Insert_WhenTypedBeyondTheEndAndUndone_RemovesThePaddingWithTheCharacterAndStopsAtTheEndOfTheLine")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOL(true);
    REQUIRE(editor.View().MoveTo(Position{5, 0}));
    editor.View().Insert(L'x');

    editor.View().Undo();

    CHECK(editor.Line(0) == L"ab");
    CHECK(editor.View().GetPosition() == Position{2, 0});
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("Insert_WhenTheLineHasTabsAndTheInsertIsUndone_RestoresTheCursorColumn")
{
    TestEditor editor("\tab");
    KeepTabs(editor, wideTabs);
    REQUIRE(editor.View().MoveTo(Position{5, 0}));
    editor.View().Insert(L'x');

    editor.View().Undo();

    CHECK(editor.Line(0) == L"\tab");
    CHECK(editor.View().GetPosition() == Position{5, 0});
}

TEST_CASE("Overwrite_WhenTheCursorIsInsideTheLine_ReplacesTheCharacterUnderIt")
{
    TestEditor editor("abc");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().Overwrite(L'x');

    CHECK(editor.Line(0) == L"axc");
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("Overwrite_WhenTheCursorIsAtTheEndOfTheLine_AppendsTheCharacter")
{
    TestEditor editor("ab");
    REQUIRE(editor.View().MoveTo(Position{2, 0}));

    editor.View().Overwrite(L'x');

    CHECK(editor.Line(0) == L"abx");
    CHECK(editor.View().GetPosition() == Position{3, 0});
}

TEST_CASE("Overwrite_WhenTheCursorIsAtTheEndOfTheLineAndTabsAreKept_AppendsTheCharacterWithoutBlanksAfterIt")
{
    TestEditor editor("ab");
    KeepTabs(editor, wideTabs);
    REQUIRE(editor.View().MoveTo(Position{2, 0}));

    editor.View().Overwrite(L'x');

    CHECK(editor.Line(0) == L"abx");
    CHECK(editor.View().GetPosition() == Position{3, 0});
}

TEST_CASE("Overwrite_WhenATabIsUnderTheCursor_ReplacesTheTab")
{
    TestEditor editor("\tab");
    KeepTabs(editor, wideTabs);

    editor.View().Overwrite(L'x');

    CHECK(editor.Line(0) == L"xab");
    CHECK(editor.View().GetPosition() == Position{1, 0});
}

TEST_CASE("Overwrite_WhenTheCharacterIsACarriageReturn_MovesToTheStartOfTheNextLine")
{
    TestEditor editor("ab\r\ncd");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().Overwrite(L'\r');

    CHECK(editor.Line(0) == L"ab");
    CHECK(editor.Line(1) == L"cd");
    CHECK(editor.View().GetPosition() == Position{0, 1});
}

TEST_CASE("Overwrite_WhenTheCharacterIsACarriageReturnOnTheLastLine_LeavesTheCursorInPlace")
{
    TestEditor editor("ab");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().Overwrite(L'\r');

    CHECK(editor.View().GetLineCount() == 1);
    CHECK(editor.View().GetPosition() == Position{1, 0});
}

TEST_CASE("Overwrite_WhenTheCharacterIsATab_IndentsToTheNextIndentStop")
{
    TestEditor editor("ab");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().Overwrite(L'\t');

    CHECK(editor.Line(0) == L"a b");
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("Overwrite_WhenUndone_RestoresTheCharacter")
{
    TestEditor editor("abc");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));
    editor.View().Overwrite(L'x');

    editor.View().Undo();

    CHECK(editor.Line(0) == L"abc");
    CHECK(editor.View().GetPosition() == Position{1, 0});
}

TEST_CASE("Backspace_WhenTheCursorIsInsideTheLine_DeletesTheCharacterBeforeIt")
{
    TestEditor editor("abc");
    REQUIRE(editor.View().MoveTo(Position{2, 0}));

    editor.View().Backspace();

    CHECK(editor.Line(0) == L"ac");
    CHECK(editor.View().GetPosition() == Position{1, 0});
}

TEST_CASE("Backspace_WhenTheCursorIsAtTheStartOfALine_JoinsItToTheLineAbove")
{
    TestEditor editor("ab\r\ncd");
    REQUIRE(editor.View().MoveTo(Position{0, 1}));

    editor.View().Backspace();

    CHECK(editor.View().GetLineCount() == 1);
    CHECK(editor.Line(0) == L"abcd");
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("Backspace_WhenTheCursorIsAtTheStartOfTheText_ChangesNothing")
{
    TestEditor editor("ab");

    editor.View().Backspace();

    CHECK(editor.Line(0) == L"ab");
    CHECK(editor.View().GetPosition() == Position{0, 0});
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("Backspace_WhenTheCharacterBeforeIsATab_DeletesItAndMovesToWhereItStarted")
{
    TestEditor editor("a\tb");
    KeepTabs(editor, wideTabs);
    REQUIRE(editor.View().MoveTo(Position{4, 0}));

    editor.View().Backspace();

    CHECK(editor.Line(0) == L"ab");
    CHECK(editor.View().GetPosition() == Position{1, 0});
}

TEST_CASE("Backspace_WhenTheCursorIsBeyondTheEndUpToTheNextIndentStop_MovesToTheEndOfTheLine")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOL(true);
    REQUIRE(editor.View().MoveTo(Position{4, 0}));

    editor.View().Backspace();

    CHECK(editor.Line(0) == L"ab");
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("Backspace_WhenTheCursorIsFurtherBeyondTheEnd_MovesBackToThePreviousIndentStop")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOL(true);
    REQUIRE(editor.View().MoveTo(Position{7, 0}));

    editor.View().Backspace();
    CHECK(editor.View().GetPosition() == Position{6, 0});
    editor.View().Backspace();
    CHECK(editor.View().GetPosition() == Position{4, 0});
    CHECK(editor.Line(0) == L"ab");
}

TEST_CASE("Backspace_WhenTheCursorIsBelowTheTextAtColumnZero_MovesToTheEndOfTheLineAbove")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOL(true);
    editor.Global().SetCursorBeyondEOF(true);
    REQUIRE(editor.View().MoveTo(Position{0, 1}));

    editor.View().Backspace();

    CHECK(editor.View().GetLineCount() == 1);
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("Backspace_WhenTheCursorIsBelowTheTextPastColumnZero_MovesBackToThePreviousIndentStop")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOL(true);
    editor.Global().SetCursorBeyondEOF(true);
    REQUIRE(editor.View().MoveTo(Position{3, 1}));

    editor.View().Backspace();

    CHECK(editor.View().GetLineCount() == 1);
    CHECK(editor.View().GetPosition() == Position{2, 1});
}

TEST_CASE("Backspace_WhenUndone_RestoresTheCharacterAndTheCursor")
{
    TestEditor editor("abc");
    REQUIRE(editor.View().MoveTo(Position{2, 0}));
    editor.View().Backspace();

    editor.View().Undo();

    CHECK(editor.Line(0) == L"abc");
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("Delete_WhenTheCursorIsInsideTheLine_DeletesTheCharacterUnderIt")
{
    TestEditor editor("abc");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().Delete();

    CHECK(editor.Line(0) == L"ac");
    CHECK(editor.View().GetPosition() == Position{1, 0});
}

TEST_CASE("Delete_WhenTheCursorIsAtTheEndOfALine_JoinsTheNextLine")
{
    TestEditor editor("ab\r\ncd");
    REQUIRE(editor.View().MoveTo(Position{2, 0}));

    editor.View().Delete();

    CHECK(editor.View().GetLineCount() == 1);
    CHECK(editor.Line(0) == L"abcd");
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("Delete_WhenTheCursorIsAtTheEndOfTheLastLine_ChangesNothing")
{
    TestEditor editor("ab");
    REQUIRE(editor.View().MoveTo(Position{2, 0}));

    editor.View().Delete();

    CHECK(editor.View().GetLineCount() == 1);
    CHECK(editor.Line(0) == L"ab");
}

TEST_CASE("Delete_WhenTheCursorIsBeyondTheEndOfALine_PadsItUpToTheCursorThenJoinsTheNextLine")
{
    TestEditor editor("ab\r\ncd");
    editor.Global().SetCursorBeyondEOL(true);
    REQUIRE(editor.View().MoveTo(Position{4, 0}));

    editor.View().Delete();

    CHECK(editor.View().GetLineCount() == 1);
    CHECK(editor.Line(0) == L"ab  cd");
    CHECK(editor.View().GetPosition() == Position{4, 0});
}

TEST_CASE("Delete_WhenTheCursorIsBeyondTheEndOfALineInTheSameTabCell_JoinsTheNextLine")
{
    TestEditor editor("ab\r\ncd");
    editor.Global().SetCursorBeyondEOL(true);
    KeepTabs(editor, widestTabs);
    REQUIRE(editor.View().MoveTo(Position{3, 0}));

    editor.View().Delete();

    CHECK(editor.View().GetLineCount() == 1);
    CHECK(editor.Line(0) == L"ab cd");
}

TEST_CASE("Delete_WhenTheCursorIsBelowTheText_ChangesNothing")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOF(true);
    REQUIRE(editor.View().MoveTo(Position{0, 2}));

    editor.View().Delete();

    CHECK(editor.View().GetLineCount() == 1);
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("DeleteLine_WhenTheCursorIsOnALine_RemovesItAndKeepsTheCursorPosition")
{
    TestEditor editor("ab\r\ncd\r\nef");
    REQUIRE(editor.View().MoveTo(Position{1, 1}));
    const int adjustments = editor.View().CaretAdjustmentCount();

    editor.View().DeleteLine();

    CHECK(editor.View().GetLineCount() == 2);
    CHECK(editor.Line(0) == L"ab");
    CHECK(editor.Line(1) == L"ef");
    CHECK(editor.View().GetPosition() == Position{1, 1});
    CHECK(editor.View().CaretAdjustmentCount() > adjustments);
}

TEST_CASE("DeleteLine_WhenTextIsSelected_ClearsTheSelection")
{
    TestEditor editor("ab\r\ncd\r\nef");
    editor.View().SetSelection(Square{Position{0, 0}, Position{1, 1}});
    REQUIRE(editor.View().MoveTo(Position{1, 1}));

    editor.View().DeleteLine();

    CHECK(editor.View().IsSelectionEmpty());
}

TEST_CASE("DeleteLine_WhenTheCursorIsOnTheLastLine_RemovesItAndMovesTheCursorToTheLineAbove")
{
    TestEditor editor("ab\r\ncd");
    REQUIRE(editor.View().MoveTo(Position{1, 1}));

    editor.View().DeleteLine();

    CHECK(editor.View().GetLineCount() == 1);
    CHECK(editor.Line(0) == L"ab");
    CHECK(editor.View().GetPosition() == Position{1, 0});
}

TEST_CASE("DeleteLine_WhenTheCursorIsBelowTheText_ChangesNothing")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOF(true);
    REQUIRE(editor.View().MoveTo(Position{0, 2}));

    editor.View().DeleteLine();

    CHECK(editor.View().GetLineCount() == 1);
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("DeleteLine_WhenUndone_RestoresTheLine")
{
    TestEditor editor("ab\r\ncd\r\nef");
    REQUIRE(editor.View().MoveTo(Position{1, 1}));
    editor.View().DeleteLine();

    editor.View().Undo();

    CHECK(editor.View().GetLineCount() == 3);
    CHECK(editor.Line(1) == L"cd");
}

TEST_CASE("DeleteWordToLeft_WhenTheCursorFollowsAWord_DeletesTheWord")
{
    TestEditor editor("abc def");
    REQUIRE(editor.View().MoveTo(Position{7, 0}));

    editor.View().DeleteWordToLeft();

    CHECK(editor.Line(0) == L"abc ");
    CHECK(editor.View().GetPosition() == Position{4, 0});
}

TEST_CASE("DeleteWordToLeft_WhenTheCursorIsAtTheStartOfTheText_ChangesNothing")
{
    TestEditor editor("abc");

    editor.View().DeleteWordToLeft();

    CHECK(editor.Line(0) == L"abc");
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("DeleteWordToLeft_WhenTheBlockModeIsColumnar_KeepsIt")
{
    TestEditor editor("abc def");
    editor.View().SetBlockMode(EBlockMode::Column);
    REQUIRE(editor.View().MoveTo(Position{7, 0}));

    editor.View().DeleteWordToLeft();

    CHECK(editor.Line(0) == L"abc ");
    CHECK(editor.View().GetBlockMode() == EBlockMode::Column);
}

TEST_CASE("DeleteWordToLeft_WhenTheColumnarModeComesFromAlt_LeavesTheStreamMode")
{
    TestEditor editor("abc def");
    editor.View().SetBlockMode(EBlockMode::Column, true);
    REQUIRE(editor.View().MoveTo(Position{7, 0}));

    editor.View().DeleteWordToLeft();

    CHECK(editor.Line(0) == L"abc ");
    CHECK(editor.View().GetBlockMode() == EBlockMode::Stream);
    CHECK_FALSE(editor.View().IsAltColumnarMode());
}

TEST_CASE("DeleteWordToLeft_WhenUndone_RestoresTheWordWithoutSelectingIt")
{
    TestEditor editor("abc def");
    REQUIRE(editor.View().MoveTo(Position{7, 0}));
    editor.View().DeleteWordToLeft();

    editor.View().Undo();

    CHECK(editor.Line(0) == L"abc def");
    CHECK(editor.View().GetPosition() == Position{7, 0});
    CHECK(editor.View().IsSelectionEmpty());
}

TEST_CASE("DeleteWordToRight_WhenTheCursorPrecedesAWord_DeletesTheWordAndTheBlanksAfterIt")
{
    TestEditor editor("abc def");

    editor.View().DeleteWordToRight();

    CHECK(editor.Line(0) == L"def");
    CHECK(editor.View().GetPosition() == Position{0, 0});
}

TEST_CASE("DeleteWordToRight_WhenTheCursorIsAtTheEndOfTheText_ChangesNothing")
{
    TestEditor editor("abc");
    REQUIRE(editor.View().MoveTo(Position{3, 0}));

    editor.View().DeleteWordToRight();

    CHECK(editor.Line(0) == L"abc");
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("DeleteWordToRight_WhenTheColumnarModeComesFromAlt_LeavesTheStreamMode")
{
    TestEditor editor("abc def");
    editor.View().SetBlockMode(EBlockMode::Column, true);

    editor.View().DeleteWordToRight();

    CHECK(editor.Line(0) == L"def");
    CHECK(editor.View().GetBlockMode() == EBlockMode::Stream);
}

TEST_CASE("DeleteWordToRight_WhenTheBlockModeIsColumnar_KeepsIt")
{
    TestEditor editor("abc def");
    editor.View().SetBlockMode(EBlockMode::Column);

    editor.View().DeleteWordToRight();

    CHECK(editor.Line(0) == L"def");
    CHECK(editor.View().GetBlockMode() == EBlockMode::Column);
}

TEST_CASE("IndentBlock_WhenTheIndentStopIsInTheSameTabCell_AddsOnlyTheBlanksUpToTheStop")
{
    TestEditor editor("  ab\r\ncd");
    KeepTabs(editor, widestTabs);
    editor.FileSettings().SetIndentSpacing(wideTabs);
    editor.View().SetSelection(Square{Position{0, 0}, Position{2, 0}});

    editor.View().IndentBlock();

    CHECK(editor.Line(0) == L"    ab");
}
