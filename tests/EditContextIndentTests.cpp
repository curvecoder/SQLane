// EditContext, OEContextIndent.cpp: Tab and Shift+Tab without a selection, the indentation of the line that
// Enter opens (copied from the line above, or computed by the language's rules), the dedent of a closing
// keyword as it is typed, and the indentation of a block of lines.
#include "OpenEditor/IndentType.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"
#include "TestEditor.h"

#include <doctest/doctest.h>

#include <cstring>
#include <string>

using OpenEditor::EIndent;
using OpenEditor::Position;
using OpenEditor::Square;

namespace {

constexpr int wideTabs = 4;
constexpr int widestTabs = 8;

// The text class of the application: tabs are kept, every `tabSpacing` columns.
void KeepTabs(TestEditor& editor, int tabSpacing)
{
    editor.FileSettings().SetTabExpand(false);
    editor.FileSettings().SetTabSpacing(tabSpacing);
}

void UseIndent(TestEditor& editor, EIndent indent)
{
    editor.FileSettings().SetIndentType(static_cast<int>(indent));
}

// A language without indentation rules: the smart indentation behaves as the automatic one.
void UseLanguageWithoutRules(TestEditor& editor)
{
    editor.TextClass().SetLanguage("Shell");
}

// Loading a text drops the blanks that end its lines, unless the global setting says otherwise.
void LoadKeepingTrailingBlanks(TestEditor& editor, const char* text)
{
    editor.Global().SetTruncateSpaces(false);
    editor.TextStorage().SetText(text, static_cast<unsigned long>(std::strlen(text)));
}

} // namespace

TEST_CASE("DoIndent_WhenMoveOnly_MovesToTheNextIndentStopWithoutChangingTheLine")
{
    TestEditor editor("abc");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().DoIndent(true);

    CHECK(editor.Line(0) == L"abc");
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("DoIndent_WhenTheCursorIsAtTheEndOfTheLine_PadsTheLineUpToTheNextIndentStop")
{
    TestEditor editor("ab");
    REQUIRE(editor.View().MoveTo(Position{2, 0}));

    editor.View().DoIndent();

    CHECK(editor.Line(0) == L"ab  ");
    CHECK(editor.View().GetPosition() == Position{4, 0});
}

TEST_CASE("DoIndent_WhenTheCursorCanGoBeyondTheEndAndIsAtTheEnd_OnlyMovesTheCursor")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOL(true);
    REQUIRE(editor.View().MoveTo(Position{2, 0}));

    editor.View().DoIndent();

    CHECK(editor.Line(0) == L"ab");
    CHECK(editor.View().GetPosition() == Position{4, 0});
}

TEST_CASE("DoIndent_WhenTheCursorCanGoBeyondTheEndAndIsInsideTheLine_InsertsTheBlanks")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOL(true);
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().DoIndent();

    CHECK(editor.Line(0) == L"a b");
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("DoIndent_WhenUndone_RestoresTheLineAndTheCursor")
{
    TestEditor editor("ab");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));
    editor.View().DoIndent();

    editor.View().Undo();

    CHECK(editor.Line(0) == L"ab");
    CHECK(editor.View().GetPosition() == Position{1, 0});
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("DoUndent_WhenTheCursorIsBetweenTwoIndentStops_MovesBackToThePreviousStop")
{
    TestEditor editor("abcdef");
    REQUIRE(editor.View().MoveTo(Position{5, 0}));

    editor.View().DoUndent();

    CHECK(editor.View().GetPosition() == Position{4, 0});
}

TEST_CASE("DoUndent_WhenTheCursorIsOnAnIndentStop_MovesBackOneIndent")
{
    TestEditor editor("abcdef");
    REQUIRE(editor.View().MoveTo(Position{4, 0}));

    editor.View().DoUndent();

    CHECK(editor.Line(0) == L"abcdef");
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("DoUndent_WhenTheCursorIsAtTheStartOfTheLine_StaysThere")
{
    TestEditor editor("abc");

    editor.View().DoUndent();

    CHECK(editor.View().GetPosition() == Position{0, 0});
}

TEST_CASE("DoCarriageReturn_WhenIndentIsNone_StartsTheNewLineAtColumnZero")
{
    TestEditor editor("  ab");
    UseIndent(editor, EIndent::None);
    REQUIRE(editor.View().MoveTo(Position{4, 0}));

    editor.View().DoCarriageReturn();

    CHECK(editor.Line(1).empty());
    CHECK(editor.View().GetPosition() == Position{0, 1});
}

TEST_CASE("DoCarriageReturn_WhenIndentIsAuto_CopiesTheIndentationOfTheLineAbove")
{
    TestEditor editor("  ab");
    REQUIRE(editor.View().MoveTo(Position{4, 0}));

    editor.View().DoCarriageReturn();

    CHECK(editor.Line(0) == L"  ab");
    CHECK(editor.Line(1) == L"  ");
    CHECK(editor.View().GetPosition() == Position{2, 1});
}

TEST_CASE("DoCarriageReturn_WhenTheCursorSplitsTheLine_IndentsTheTail")
{
    TestEditor editor("  abcd");
    REQUIRE(editor.View().MoveTo(Position{4, 0}));

    editor.View().DoCarriageReturn();

    CHECK(editor.Line(0) == L"  ab");
    CHECK(editor.Line(1) == L"  cd");
    CHECK(editor.View().GetPosition() == Position{2, 1});
}

TEST_CASE("DoCarriageReturn_WhenTheCursorIsAtColumnZero_MovesTheLineDownWithoutIndentingIt")
{
    TestEditor editor("  ab");

    editor.View().DoCarriageReturn();

    CHECK(editor.Line(0).empty());
    CHECK(editor.Line(1) == L"  ab");
    CHECK(editor.View().GetPosition() == Position{0, 1});
}

TEST_CASE("DoCarriageReturn_WhenTheLineAboveIsEmpty_TakesTheIndentationOfTheLastLineWithText")
{
    TestEditor editor("    ab\r\n\r\ncd");
    editor.Global().SetCursorBeyondEOL(true);
    REQUIRE(editor.View().MoveTo(Position{4, 1}));

    editor.View().DoCarriageReturn();

    CHECK(editor.Line(1).empty());
    CHECK(editor.Line(2).empty());
    CHECK(editor.View().GetPosition() == Position{4, 2});
}

TEST_CASE("DoCarriageReturn_WhenTabsAreKept_IndentsWithTabs")
{
    TestEditor editor("\t ab");
    KeepTabs(editor, wideTabs);
    REQUIRE(editor.View().MoveTo(Position{7, 0}));

    editor.View().DoCarriageReturn();

    CHECK(editor.Line(1) == L"\t ");
    CHECK(editor.View().GetPosition() == Position{5, 1});
}

TEST_CASE("DoCarriageReturn_WhenTheCursorCanGoBeyondTheEndAndTheNewLineIsEmpty_OnlyMovesTheCursor")
{
    TestEditor editor("  ab");
    editor.Global().SetCursorBeyondEOL(true);
    REQUIRE(editor.View().MoveTo(Position{4, 0}));

    editor.View().DoCarriageReturn();

    CHECK(editor.Line(1).empty());
    CHECK(editor.View().GetPosition() == Position{2, 1});
}

TEST_CASE("DoCarriageReturn_WhenTheCursorIsBeyondTheEndOfTheLine_SplitsAtTheEndOfTheLine")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOL(true);
    REQUIRE(editor.View().MoveTo(Position{5, 0}));

    editor.View().DoCarriageReturn();

    CHECK(editor.Line(0) == L"ab");
    CHECK(editor.Line(1).empty());
    CHECK(editor.View().GetPosition() == Position{0, 1});
}

TEST_CASE("DoCarriageReturn_WhenTheCursorIsBelowTheText_AddsTheLinesUpToItAndOneMore")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOL(true);
    editor.Global().SetCursorBeyondEOF(true);
    REQUIRE(editor.View().MoveTo(Position{3, 2}));

    editor.View().DoCarriageReturn();

    CHECK(editor.View().GetLineCount() == 4);
    CHECK(editor.Line(2).empty());
    CHECK(editor.View().GetPosition() == Position{0, 3});
}

TEST_CASE("DoCarriageReturn_WhenUndone_RestoresTheLineAndTheCursor")
{
    TestEditor editor("  abcd");
    REQUIRE(editor.View().MoveTo(Position{4, 0}));
    editor.View().DoCarriageReturn();

    editor.View().Undo();

    CHECK(editor.View().GetLineCount() == 1);
    CHECK(editor.Line(0) == L"  abcd");
    CHECK(editor.View().GetPosition() == Position{4, 0});
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("DoCarriageReturn_WhenIndentIsSmartAfterAnOpeningKeyword_IndentsOneLevelMore")
{
    TestEditor editor("begin");
    UseIndent(editor, EIndent::Smart);
    REQUIRE(editor.View().MoveTo(Position{5, 0}));

    editor.View().DoCarriageReturn();

    CHECK(editor.Line(1) == L"  ");
    CHECK(editor.View().GetPosition() == Position{2, 1});
}

TEST_CASE("DoCarriageReturn_WhenIndentIsSmartAndTheTailIsAClosingKeyword_DedentsTheTail")
{
    TestEditor editor("begin\r\n  null;end;");
    UseIndent(editor, EIndent::Smart);
    REQUIRE(editor.View().MoveTo(Position{7, 1}));

    editor.View().DoCarriageReturn();

    CHECK(editor.Line(1) == L"  null;");
    CHECK(editor.Line(2) == L"end;");
    CHECK(editor.View().GetPosition() == Position{0, 2});
}

TEST_CASE("DoCarriageReturn_WhenIndentIsSmartInsideABlankIndentation_ClearsTheBlankHead")
{
    TestEditor editor("");
    LoadKeepingTrailingBlanks(editor, "begin\r\n    ");
    UseIndent(editor, EIndent::Smart);
    REQUIRE(editor.View().MoveTo(Position{2, 1}));

    editor.View().DoCarriageReturn();

    CHECK(editor.Line(1).empty());
    CHECK(editor.Line(2) == L"  ");
    CHECK(editor.View().GetPosition() == Position{2, 2});
}

TEST_CASE("DoCarriageReturn_WhenIndentIsSmartInsideAComment_CopiesTheIndentationOfTheLineAbove")
{
    TestEditor editor("  /* begin");
    UseIndent(editor, EIndent::Smart);
    REQUIRE(editor.View().MoveTo(Position{10, 0}));

    editor.View().DoCarriageReturn();

    CHECK(editor.Line(1) == L"  ");
    CHECK(editor.View().GetPosition() == Position{2, 1});
}

TEST_CASE("DoCarriageReturn_WhenIndentIsSmartAndTheLanguageHasNoRules_CopiesTheIndentationOfTheLineAbove")
{
    TestEditor editor("  begin");
    UseIndent(editor, EIndent::Smart);
    UseLanguageWithoutRules(editor);
    REQUIRE(editor.View().MoveTo(Position{7, 0}));

    editor.View().DoCarriageReturn();

    CHECK(editor.Line(1) == L"  ");
    CHECK(editor.View().GetPosition() == Position{2, 1});
}

TEST_CASE("insertAutoIndent_WhenTheLineIsEmpty_IndentsItAndMovesTheCursorThere")
{
    TestEditor editor("ab\r\n");

    editor.View().insertAutoIndent(Position{4, 1});

    CHECK(editor.Line(1) == L"    ");
    CHECK(editor.View().GetPosition() == Position{4, 1});
}

TEST_CASE("smartDedentColumn_WhenAClosingKeywordEndsAtTheCursor_ReturnsTheColumnOfItsBlock")
{
    TestEditor editor("begin\r\n  null;\r\n  end");
    UseIndent(editor, EIndent::Smart);

    CHECK(editor.View().smartDedentColumn(Position{5, 2}) == 0);
}

TEST_CASE("smartDedentColumn_WhenAClosingParenthesisStartsTheLine_ReturnsTheColumnOfItsOpener")
{
    TestEditor editor("begin\r\n  f(\r\n    a\r\n    )");
    UseIndent(editor, EIndent::Smart);

    CHECK(editor.View().smartDedentColumn(Position{5, 3}) == 2);
}

TEST_CASE("smartDedentColumn_WhenIndentIsAuto_ReturnsMinusOne")
{
    TestEditor editor("begin\r\n  null;\r\n  end");

    CHECK(editor.View().smartDedentColumn(Position{5, 2}) == -1);
}

TEST_CASE("smartDedentColumn_WhenTheLanguageHasNoRules_ReturnsMinusOne")
{
    TestEditor editor("begin\r\n  null;\r\n  end");
    UseIndent(editor, EIndent::Smart);
    UseLanguageWithoutRules(editor);

    CHECK(editor.View().smartDedentColumn(Position{5, 2}) == -1);
}

TEST_CASE("smartDedentColumn_WhenTheLineIsBelowTheText_ReturnsMinusOne")
{
    TestEditor editor("begin");
    UseIndent(editor, EIndent::Smart);

    CHECK(editor.View().smartDedentColumn(Position{0, 3}) == -1);
}

TEST_CASE("smartDedentColumn_WhenOnlyIndentationPrecedesTheCursor_ReturnsMinusOne")
{
    TestEditor editor("begin\r\n  null;\r\n  end");
    UseIndent(editor, EIndent::Smart);

    CHECK(editor.View().smartDedentColumn(Position{2, 2}) == -1);
}

TEST_CASE("smartDedentColumn_WhenTheWordOnlyStartsWithAClosingKeyword_ReturnsMinusOne")
{
    TestEditor editor("begin\r\n  null;\r\n  end_x");
    UseIndent(editor, EIndent::Smart);

    CHECK(editor.View().smartDedentColumn(Position{7, 2}) == -1);
}

TEST_CASE("smartDedentColumn_WhenTheClosingKeywordIsNotTheFirstWord_ReturnsMinusOne")
{
    TestEditor editor("begin\r\n  x := 1; end");
    UseIndent(editor, EIndent::Smart);

    CHECK(editor.View().smartDedentColumn(Position{13, 1}) == -1);
}

TEST_CASE("smartDedentColumn_WhenNoBlockIsOpen_ReturnsMinusOne")
{
    TestEditor editor("  )");
    UseIndent(editor, EIndent::Smart);

    CHECK(editor.View().smartDedentColumn(Position{3, 0}) == -1);
}

TEST_CASE("completesDedentToken_WhenTheCharacterEndsAClosingKeyword_ReturnsTrue")
{
    TestEditor editor("begin\r\n  en");
    UseIndent(editor, EIndent::Smart);

    CHECK(editor.View().completesDedentToken(L'd', Position{4, 1}));
}

TEST_CASE("completesDedentToken_WhenTheCharacterEndsTheLongestClosingKeyword_ReturnsTrue")
{
    TestEditor editor("begin\r\n  exceptio");
    UseIndent(editor, EIndent::Smart);

    CHECK(editor.View().completesDedentToken(L'n', Position{10, 1}));
}

TEST_CASE("completesDedentToken_WhenTheWordWouldBeLongerThanAnyClosingKeyword_ReturnsFalse")
{
    TestEditor editor("begin\r\n  exception");
    UseIndent(editor, EIndent::Smart);

    CHECK_FALSE(editor.View().completesDedentToken(L's', Position{11, 1}));
}

TEST_CASE("completesDedentToken_WhenTheWordIsNotAClosingKeyword_ReturnsFalse")
{
    TestEditor editor("begin\r\n  nul");
    UseIndent(editor, EIndent::Smart);

    CHECK_FALSE(editor.View().completesDedentToken(L'l', Position{5, 1}));
}

TEST_CASE("completesDedentToken_WhenAnotherWordPrecedesTheKeyword_ReturnsFalse")
{
    TestEditor editor("begin\r\n  x en");
    UseIndent(editor, EIndent::Smart);

    CHECK_FALSE(editor.View().completesDedentToken(L'd', Position{6, 1}));
}

TEST_CASE("completesDedentToken_WhenAClosingParenthesisIsTypedFirstOnTheLine_ReturnsTrue")
{
    TestEditor editor("f(\r\n  ");
    UseIndent(editor, EIndent::Smart);

    CHECK(editor.View().completesDedentToken(L')', Position{2, 1}));
}

TEST_CASE("completesDedentToken_WhenAClosingParenthesisFollowsText_ReturnsFalse")
{
    TestEditor editor("f(\r\n  a");
    UseIndent(editor, EIndent::Smart);

    CHECK_FALSE(editor.View().completesDedentToken(L')', Position{3, 1}));
}

TEST_CASE("completesDedentToken_WhenTheCharacterIsNeitherALetterNorACloser_ReturnsFalse")
{
    TestEditor editor("begin\r\n  end");
    UseIndent(editor, EIndent::Smart);

    CHECK_FALSE(editor.View().completesDedentToken(L';', Position{5, 1}));
}

TEST_CASE("completesDedentToken_WhenTheCursorIsInsideTheIndentation_ReturnsFalse")
{
    TestEditor editor("begin\r\n    end");
    UseIndent(editor, EIndent::Smart);

    CHECK_FALSE(editor.View().completesDedentToken(L')', Position{2, 1}));
}

TEST_CASE("completesDedentToken_WhenTheLineIsBelowTheText_ReturnsFalse")
{
    TestEditor editor("begin");
    UseIndent(editor, EIndent::Smart);

    CHECK_FALSE(editor.View().completesDedentToken(L'd', Position{0, 3}));
}

TEST_CASE("completesDedentToken_WhenIndentIsAuto_ReturnsFalse")
{
    TestEditor editor("begin\r\n  en");

    CHECK_FALSE(editor.View().completesDedentToken(L'd', Position{4, 1}));
}

TEST_CASE("completesDedentToken_WhenTheLanguageHasNoRules_ReturnsFalse")
{
    TestEditor editor("begin\r\n  en");
    UseIndent(editor, EIndent::Smart);
    UseLanguageWithoutRules(editor);

    CHECK_FALSE(editor.View().completesDedentToken(L'd', Position{4, 1}));
}

TEST_CASE("setLineIndent_WhenTheIndentationShrinks_RewritesItAndMovesTheCursorWithTheText")
{
    TestEditor editor("    abc");

    const int delta = editor.View().setLineIndent(2, Position{6, 0});

    CHECK(delta == -2);
    CHECK(editor.Line(0) == L"  abc");
    CHECK(editor.View().GetPosition() == Position{4, 0});
}

TEST_CASE("setLineIndent_WhenTheLineIsFlushLeft_IndentsIt")
{
    TestEditor editor("abc");

    const int delta = editor.View().setLineIndent(2, Position{1, 0});

    CHECK(delta == 2);
    CHECK(editor.Line(0) == L"  abc");
    CHECK(editor.View().GetPosition() == Position{3, 0});
}

TEST_CASE("setLineIndent_WhenTheTargetIsColumnZero_RemovesTheIndentation")
{
    TestEditor editor("    abc");

    const int delta = editor.View().setLineIndent(0, Position{4, 0});

    CHECK(delta == -4);
    CHECK(editor.Line(0) == L"abc");
    CHECK(editor.View().GetPosition() == Position{0, 0});
}

TEST_CASE("setLineIndent_WhenTabsAreKept_CountsTheCharactersWritten")
{
    TestEditor editor("\tabc");
    KeepTabs(editor, wideTabs);

    const int delta = editor.View().setLineIndent(6, Position{4, 0});

    CHECK(delta == 2);
    CHECK(editor.Line(0) == L"\t  abc");
    CHECK(editor.View().GetPosition() == Position{6, 0});
}

TEST_CASE("setLineIndent_WhenTheIndentationIsAlreadyThere_ChangesNothing")
{
    TestEditor editor("  abc");

    CHECK(editor.View().setLineIndent(2, Position{3, 0}) == 0);
    CHECK(editor.Line(0) == L"  abc");
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("setLineIndent_WhenTheLineIsBelowTheText_ChangesNothing")
{
    TestEditor editor("abc");

    CHECK(editor.View().setLineIndent(2, Position{0, 3}) == 0);
    CHECK(editor.View().GetLineCount() == 1);
}

TEST_CASE("undentTargetColumn_WhenTheLineIsOnAnIndentStop_ReturnsThePreviousStop")
{
    TestEditor editor("    abc");

    CHECK(editor.View().undentTargetColumn(0) == 2);
}

TEST_CASE("undentTargetColumn_WhenTheLineIsBetweenTwoStops_ReturnsTheStopBelow")
{
    TestEditor editor("   abc");

    CHECK(editor.View().undentTargetColumn(0) == 2);
}

TEST_CASE("undentTargetColumn_WhenTheLineIsOneIndentIn_ReturnsZero")
{
    TestEditor editor("  abc");

    CHECK(editor.View().undentTargetColumn(0) == 0);
}

TEST_CASE("undentTargetColumn_WhenTheLineIsFlushLeft_ReturnsMinusOne")
{
    TestEditor editor("abc");

    CHECK(editor.View().undentTargetColumn(0) == -1);
}

TEST_CASE("undentTargetColumn_WhenTheLineIsBlank_ReturnsMinusOne")
{
    TestEditor editor("    ");

    CHECK(editor.View().undentTargetColumn(0) == -1);
}

TEST_CASE("undentTargetColumn_WhenTheLineIsBelowTheText_ReturnsMinusOne")
{
    TestEditor editor("abc");

    CHECK(editor.View().undentTargetColumn(2) == -1);
}

TEST_CASE("undentTargetColumn_WhenTabsAreKept_CountsATabAsItsWidth")
{
    TestEditor editor("\tabc");
    KeepTabs(editor, wideTabs);

    CHECK(editor.View().undentTargetColumn(0) == 2);
}

TEST_CASE("IndentBlock_WhenNothingIsSelected_ChangesNothing")
{
    TestEditor editor("ab");

    editor.View().IndentBlock();

    CHECK(editor.Line(0) == L"ab");
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("IndentBlock_WhenTwoLinesAreSelected_IndentsBothAndKeepsTheSelectionOnTheText")
{
    TestEditor editor("ab\r\ncd\r\nef");
    editor.View().SetSelection(Square{Position{0, 0}, Position{1, 1}});

    editor.View().IndentBlock();

    CHECK(editor.Line(0) == L"  ab");
    CHECK(editor.Line(1) == L"  cd");
    CHECK(editor.Line(2) == L"ef");
    Square selection;
    editor.View().GetSelection(selection);
    CHECK(selection.start == Position{2, 0});
    CHECK(selection.end == Position{3, 1});
    CHECK(editor.View().GetPosition() == Position{3, 1});
}

TEST_CASE("IndentBlock_WhenTheSelectionEndsAtColumnZero_LeavesItsLastLine")
{
    TestEditor editor("ab\r\ncd");
    editor.View().SetSelection(Square{Position{0, 0}, Position{0, 1}});

    editor.View().IndentBlock();

    CHECK(editor.Line(0) == L"  ab");
    CHECK(editor.Line(1) == L"cd");
    Square selection;
    editor.View().GetSelection(selection);
    CHECK(selection.start == Position{2, 0});
    CHECK(selection.end == Position{0, 1});
}

TEST_CASE("IndentBlock_WhenALineIsEmptyOrBlank_LeavesIt")
{
    TestEditor editor("");
    LoadKeepingTrailingBlanks(editor, "ab\r\n\r\n   \r\ncd");
    editor.View().SetSelection(Square{Position{0, 0}, Position{2, 3}});

    editor.View().IndentBlock();

    CHECK(editor.Line(0) == L"  ab");
    CHECK(editor.Line(1).empty());
    CHECK(editor.Line(2) == L"   ");
    CHECK(editor.Line(3) == L"  cd");
}

TEST_CASE("IndentBlock_WhenTheLinesAreIndentedOffTheStops_AlignsEachOnTheNextStop")
{
    TestEditor editor(" ab\r\n    cd");
    editor.View().SetSelection(Square{Position{0, 0}, Position{6, 1}});

    editor.View().IndentBlock();

    CHECK(editor.Line(0) == L"  ab");
    CHECK(editor.Line(1) == L"      cd");
}

TEST_CASE("IndentBlock_WhenTheSelectionStartsInsideTheIndentation_LeavesItsStart")
{
    TestEditor editor("    ab");
    editor.View().SetSelection(Square{Position{1, 0}, Position{6, 0}});

    editor.View().IndentBlock();

    CHECK(editor.Line(0) == L"      ab");
    Square selection;
    editor.View().GetSelection(selection);
    CHECK(selection.start == Position{1, 0});
    CHECK(selection.end == Position{8, 0});
}

TEST_CASE("IndentBlock_WhenTheSelectionWasMadeUpwards_KeepsItsDirection")
{
    TestEditor editor("ab\r\ncd");
    editor.View().SetSelection(Square{Position{2, 1}, Position{0, 0}});

    editor.View().IndentBlock();

    Square selection;
    editor.View().GetSelection(selection);
    CHECK(selection.start == Position{4, 1});
    CHECK(selection.end == Position{2, 0});
    CHECK(editor.View().GetPosition() == Position{2, 0});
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

TEST_CASE("IndentBlock_WhenUndone_RestoresTheLinesAndTheSelection")
{
    TestEditor editor("ab\r\ncd");
    editor.View().SetSelection(Square{Position{0, 0}, Position{2, 1}});
    editor.View().IndentBlock();

    editor.View().Undo();

    CHECK(editor.Line(0) == L"ab");
    CHECK(editor.Line(1) == L"cd");
    Square selection;
    editor.View().GetSelection(selection);
    CHECK(selection.start == Position{0, 0});
    CHECK(selection.end == Position{2, 1});
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("UndentBlock_WhenNothingIsSelected_ChangesNothing")
{
    TestEditor editor("  ab");

    editor.View().UndentBlock();

    CHECK(editor.Line(0) == L"  ab");
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("UndentBlock_WhenTwoLinesAreSelected_UndentsBothAndKeepsTheSelectionOnTheText")
{
    TestEditor editor("    ab\r\n  cd");
    editor.View().SetSelection(Square{Position{4, 0}, Position{4, 1}});

    editor.View().UndentBlock();

    CHECK(editor.Line(0) == L"  ab");
    CHECK(editor.Line(1) == L"cd");
    Square selection;
    editor.View().GetSelection(selection);
    CHECK(selection.start == Position{2, 0});
    CHECK(selection.end == Position{2, 1});
    CHECK(editor.View().GetPosition() == Position{2, 1});
}

TEST_CASE("UndentBlock_WhenALineIsFlushLeftOrBlank_LeavesIt")
{
    TestEditor editor("");
    LoadKeepingTrailingBlanks(editor, "ab\r\n   \r\n  cd");
    editor.View().SetSelection(Square{Position{0, 0}, Position{4, 2}});

    editor.View().UndentBlock();

    CHECK(editor.Line(0) == L"ab");
    CHECK(editor.Line(1) == L"   ");
    CHECK(editor.Line(2) == L"cd");
}

TEST_CASE("UndentBlock_WhenALineIsOffTheStops_AlignsItOnTheStopBelow")
{
    TestEditor editor("   ab");
    editor.View().SetSelection(Square{Position{0, 0}, Position{5, 0}});

    editor.View().UndentBlock();

    CHECK(editor.Line(0) == L"  ab");
}

TEST_CASE("UndentBlock_WhenTheSelectionStartsInsideTheIndentation_LeavesItsStart")
{
    TestEditor editor("    ab");
    editor.View().SetSelection(Square{Position{1, 0}, Position{6, 0}});

    editor.View().UndentBlock();

    CHECK(editor.Line(0) == L"  ab");
    Square selection;
    editor.View().GetSelection(selection);
    CHECK(selection.start == Position{1, 0});
    CHECK(selection.end == Position{4, 0});
}

TEST_CASE("UndentBlock_WhenTheSelectionWasMadeUpwards_KeepsItsDirection")
{
    TestEditor editor("  ab\r\n  cd");
    editor.View().SetSelection(Square{Position{4, 1}, Position{2, 0}});

    editor.View().UndentBlock();

    Square selection;
    editor.View().GetSelection(selection);
    CHECK(selection.start == Position{2, 1});
    CHECK(selection.end == Position{0, 0});
    CHECK(editor.View().GetPosition() == Position{0, 0});
}

TEST_CASE("UndentBlock_WhenTabsAreWiderThanTheIndent_ReplacesTheLastTabWithSpaces")
{
    TestEditor editor("\t\tab");
    KeepTabs(editor, wideTabs);
    editor.View().SetSelection(Square{Position{0, 0}, Position{10, 0}});

    editor.View().UndentBlock();

    CHECK(editor.Line(0) == L"\t  ab");
}

TEST_CASE("UndentBlock_WhenTabsAreWiderThanTheIndentAndOneTabIsLeft_ReplacesItWithSpaces")
{
    TestEditor editor("\tab");
    KeepTabs(editor, wideTabs);
    editor.View().SetSelection(Square{Position{0, 0}, Position{6, 0}});

    editor.View().UndentBlock();

    CHECK(editor.Line(0) == L"  ab");
}

TEST_CASE("UndentBlock_WhenTheStopBelowIsATabStop_RemovesTheWholeTab")
{
    TestEditor editor("\t\tab");
    KeepTabs(editor, wideTabs);
    editor.FileSettings().SetIndentSpacing(wideTabs);
    editor.View().SetSelection(Square{Position{0, 0}, Position{10, 0}});

    editor.View().UndentBlock();

    CHECK(editor.Line(0) == L"\tab");
}

TEST_CASE("UndentBlock_WhenUndone_RestoresTheLinesAndTheSelection")
{
    TestEditor editor("    ab\r\n  cd");
    editor.View().SetSelection(Square{Position{4, 0}, Position{4, 1}});
    editor.View().UndentBlock();

    editor.View().Undo();

    CHECK(editor.Line(0) == L"    ab");
    CHECK(editor.Line(1) == L"  cd");
    Square selection;
    editor.View().GetSelection(selection);
    CHECK(selection.start == Position{4, 0});
    CHECK(selection.end == Position{4, 1});
    CHECK_FALSE(editor.View().CanUndo());
}
