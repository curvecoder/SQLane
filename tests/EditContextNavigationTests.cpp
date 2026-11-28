// EditContext, OEContext_2.cpp: the moves of the cursor (arrows, Home and End, start and end of the text,
// word by word, to a position), the words under a point, and the repaint of the highlighted current line
// when the cursor changes line.
#include "OpenEditor/OEContext.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"
#include "TestEditor.h"

#include <doctest/doctest.h>

#include <cstring>
#include <string>
#include <utility>
#include <vector>

using OpenEditor::Position;
using OpenEditor::Square;

namespace {

constexpr int wideTabs = 4;

using LineRanges = std::vector<std::pair<int, int>>;

// The storage drops the blanks that end the lines of a text it loads, unless told otherwise.
void LoadKeepingTrailingBlanks(TestEditor& editor, const char* text)
{
    editor.Global().SetTruncateSpaces(false);
    editor.TextStorage().SetText(text, static_cast<unsigned long>(std::strlen(text)));
}

} // namespace

TEST_CASE("GoToUp_WhenTheLineAboveIsShorter_StopsAtItsEndAndKeepsTheColumnForTheNextLine")
{
    TestEditor editor("longer\r\nab\r\nlonger");
    REQUIRE(editor.View().MoveTo(Position{5, 2}));

    CHECK(editor.View().GoToUp());
    CHECK(editor.View().GetPosition() == Position{2, 1});
    CHECK(editor.View().GoToUp());
    CHECK(editor.View().GetPosition() == Position{5, 0});
}

TEST_CASE("GoToUp_WhenTheCursorIsOnTheFirstLine_ReturnsFalse")
{
    TestEditor editor("ab\r\ncd");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    CHECK_FALSE(editor.View().GoToUp());

    CHECK(editor.View().GetPosition() == Position{1, 0});
}

TEST_CASE("GoToUp_WhenTheCursorMayGoBeyondTheEndOfALine_KeepsTheColumn")
{
    TestEditor editor("ab\r\nlonger");
    editor.Global().SetCursorBeyondEOL(true);
    REQUIRE(editor.View().MoveTo(Position{5, 1}));

    CHECK(editor.View().GoToUp());

    CHECK(editor.View().GetPosition() == Position{5, 0});
}

TEST_CASE("GoToUp_WhenForced_KeepsTheColumnPastTheEndOfTheLine")
{
    TestEditor editor("ab\r\nlonger");
    REQUIRE(editor.View().MoveTo(Position{5, 1}));

    CHECK(editor.View().GoToUp(true));

    CHECK(editor.View().GetPosition() == Position{5, 0});
}

TEST_CASE("GoToUp_WhenTheColumnFallsInsideATab_MovesToTheStartOfTheTab")
{
    TestEditor editor("\tab\r\nabcdef");
    editor.FileSettings().SetTabSpacing(wideTabs);
    REQUIRE(editor.View().MoveTo(Position{2, 1}));

    CHECK(editor.View().GoToUp());

    CHECK(editor.View().GetPosition() == Position{0, 0});
}

TEST_CASE("GoToUp_WhenThePositionIsDirty_OnlyAdjustsItFirst")
{
    TestEditor editor("ab\r\ncd");
    REQUIRE(editor.View().MoveTo(Position{9, 1}, true));

    CHECK_FALSE(editor.View().GoToUp());
    CHECK(editor.View().GetPosition() == Position{2, 1});
    CHECK(editor.View().GoToUp());
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("GoToUp_WhenTheLinesAboveAreFolded_LandsOnTheAnchorOfTheFold")
{
    TestEditor editor("a\r\nb\r\nc\r\nd");
    editor.View().Fold(0, 2);
    REQUIRE(editor.View().MoveTo(Position{0, 3}));

    CHECK(editor.View().GoToUp());

    CHECK(editor.View().GetPosition() == Position{0, 0});
}

TEST_CASE("GoToUp_WhenTheCurrentLineIsHighlighted_RepaintsTheLineLeftThenTheLineReached")
{
    TestEditor editor("ab\r\ncd");
    REQUIRE(editor.View().MoveTo(Position{0, 1}));
    editor.View().ForgetInvalidatedLines();

    REQUIRE(editor.View().GoToUp());

    CHECK(editor.View().InvalidatedLines() == LineRanges{{1, 1}, {0, 0}});
}

TEST_CASE("GoToUp_WhenTheCurrentLineIsNotHighlighted_RepaintsNoLine")
{
    TestEditor editor("ab\r\ncd");
    editor.View().HighlightCurrentLine(false);
    REQUIRE(editor.View().MoveTo(Position{0, 1}));

    REQUIRE(editor.View().GoToUp());

    CHECK(editor.View().InvalidatedLines().empty());
}

TEST_CASE("GoToUp_WhenTheCursorStaysOnItsLine_RepaintsNoLine")
{
    TestEditor editor("ab\r\ncd");

    REQUIRE_FALSE(editor.View().GoToUp());

    CHECK(editor.View().InvalidatedLines().empty());
}

TEST_CASE("GoToDown_WhenTheCursorIsOnTheLastLine_ReturnsFalse")
{
    TestEditor editor("ab\r\ncd");
    REQUIRE(editor.View().MoveTo(Position{1, 1}));

    CHECK_FALSE(editor.View().GoToDown());

    CHECK(editor.View().GetPosition() == Position{1, 1});
}

TEST_CASE("GoToDown_WhenTheCursorMayGoBeyondTheEndOfTheText_MovesToColumnZeroOfTheLineAfterTheLast")
{
    TestEditor editor("ab\r\ncd");
    editor.Global().SetCursorBeyondEOF(true);
    REQUIRE(editor.View().MoveTo(Position{1, 1}));

    CHECK(editor.View().GoToDown());

    CHECK(editor.View().GetPosition() == Position{0, 2});
}

TEST_CASE("GoToDown_WhenForcedOnTheLastLine_MovesBelowAndKeepsTheColumn")
{
    TestEditor editor("ab\r\ncd");
    REQUIRE(editor.View().MoveTo(Position{1, 1}));

    CHECK(editor.View().GoToDown(true));

    CHECK(editor.View().GetPosition() == Position{1, 2});
}

TEST_CASE("GoToDown_WhenTheLinesBelowAreFolded_LandsOnTheLineAfterTheFold")
{
    TestEditor editor("a\r\nb\r\nc\r\nd");
    editor.View().Fold(0, 2);

    CHECK(editor.View().GoToDown());

    CHECK(editor.View().GetPosition() == Position{0, 3});
}

TEST_CASE("GoToDown_WhenAFoldReachesTheEndOfTheText_StaysOnTheAnchor")
{
    TestEditor editor("a\r\nb\r\nc");
    editor.View().Fold(0, 2);

    CHECK_FALSE(editor.View().GoToDown());

    CHECK(editor.View().GetPosition() == Position{0, 0});
}

TEST_CASE("GoToDown_WhenThePositionIsDirty_OnlyAdjustsItFirst")
{
    TestEditor editor("ab\r\ncd");
    REQUIRE(editor.View().MoveTo(Position{9, 0}, true));

    CHECK_FALSE(editor.View().GoToDown());

    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("GoToLeft_WhenTheCursorIsInsideALine_MovesOneColumnLeft")
{
    TestEditor editor("abc");
    REQUIRE(editor.View().MoveTo(Position{2, 0}));

    CHECK(editor.View().GoToLeft());

    CHECK(editor.View().GetPosition() == Position{1, 0});
}

TEST_CASE("GoToLeft_WhenTheColumnBeforeIsInsideATab_MovesToTheStartOfTheTabAndKeepsThatColumn")
{
    TestEditor editor("\tab\r\nabcdef");
    editor.FileSettings().SetTabSpacing(wideTabs);
    REQUIRE(editor.View().MoveTo(Position{4, 0}));

    CHECK(editor.View().GoToLeft());
    CHECK(editor.View().GetPosition() == Position{0, 0});
    CHECK(editor.View().GoToDown());
    CHECK(editor.View().GetPosition() == Position{0, 1});
}

TEST_CASE("GoToLeft_WhenTheCursorStartsALine_MovesToTheEndOfThePreviousLine")
{
    TestEditor editor("abc\r\nde");
    REQUIRE(editor.View().MoveTo(Position{0, 1}));

    CHECK(editor.View().GoToLeft());

    CHECK(editor.View().GetPosition() == Position{3, 0});
}

TEST_CASE("GoToLeft_WhenTheCursorStartsTheText_ReturnsFalse")
{
    TestEditor editor("abc");

    CHECK_FALSE(editor.View().GoToLeft());

    CHECK(editor.View().GetPosition() == Position{0, 0});
}

TEST_CASE("GoToLeft_WhenTheCursorCrossesALine_RepaintsBothLinesTwice")
{
    TestEditor editor("abc\r\nde");
    REQUIRE(editor.View().MoveTo(Position{0, 1}));
    editor.View().ForgetInvalidatedLines();

    REQUIRE(editor.View().GoToLeft());

    CHECK(editor.View().InvalidatedLines() == LineRanges{{1, 1}, {0, 0}, {1, 1}, {0, 0}});
}

TEST_CASE("GoToLeft_WhenThePositionIsDirty_OnlyAdjustsItFirst")
{
    TestEditor editor("ab");
    REQUIRE(editor.View().MoveTo(Position{9, 0}, true));

    CHECK_FALSE(editor.View().GoToLeft());

    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("GoToRight_WhenTheCursorEndsALine_MovesToTheStartOfTheNextLine")
{
    TestEditor editor("ab\r\ncd");
    REQUIRE(editor.View().MoveTo(Position{2, 0}));

    CHECK(editor.View().GoToRight());

    CHECK(editor.View().GetPosition() == Position{0, 1});
}

TEST_CASE("GoToRight_WhenTheCursorMayGoBeyondTheEndOfALine_MovesPastIt")
{
    TestEditor editor("ab\r\ncd");
    editor.Global().SetCursorBeyondEOL(true);
    REQUIRE(editor.View().MoveTo(Position{2, 0}));

    CHECK(editor.View().GoToRight());

    CHECK(editor.View().GetPosition() == Position{3, 0});
}

TEST_CASE("GoToRight_WhenForcedAtTheEndOfALine_MovesPastIt")
{
    TestEditor editor("ab\r\ncd");
    REQUIRE(editor.View().MoveTo(Position{2, 0}));

    CHECK(editor.View().GoToRight(true));

    CHECK(editor.View().GetPosition() == Position{3, 0});
}

TEST_CASE("GoToRight_WhenTheCursorEndsTheText_ReturnsFalse")
{
    TestEditor editor("ab\r\ncd");
    REQUIRE(editor.View().MoveTo(Position{2, 1}));

    CHECK_FALSE(editor.View().GoToRight());

    CHECK(editor.View().GetPosition() == Position{2, 1});
}

TEST_CASE("GoToRight_WhenTheCursorIsBelowTheText_ReturnsFalse")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOF(true);
    REQUIRE(editor.View().MoveTo(Position{0, 1}));

    CHECK_FALSE(editor.View().GoToRight());

    CHECK(editor.View().GetPosition() == Position{0, 1});
}

TEST_CASE("GoToRight_WhenTheCursorCrossesALine_RepaintsBothLinesTwice")
{
    TestEditor editor("ab\r\ncd");
    REQUIRE(editor.View().MoveTo(Position{2, 0}));
    editor.View().ForgetInvalidatedLines();

    REQUIRE(editor.View().GoToRight());

    CHECK(editor.View().InvalidatedLines() == LineRanges{{0, 0}, {1, 1}, {0, 0}, {1, 1}});
}

TEST_CASE("GoToRight_WhenThePositionIsDirty_OnlyAdjustsItFirst")
{
    TestEditor editor("ab");
    REQUIRE(editor.View().MoveTo(Position{9, 0}, true));

    CHECK_FALSE(editor.View().GoToRight());

    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("GoToTop_WhenTheCursorIsInsideTheText_MovesToItsStartAndForgetsTheColumn")
{
    TestEditor editor("abc\r\nde\r\nfgh");
    REQUIRE(editor.View().MoveTo(Position{2, 2}));

    CHECK(editor.View().GoToTop());
    CHECK(editor.View().GetPosition() == Position{0, 0});
    CHECK(editor.View().GoToDown());
    CHECK(editor.View().GetPosition() == Position{0, 1});
}

TEST_CASE("GoToTop_WhenTheCursorStartsTheText_ReturnsFalse")
{
    TestEditor editor("abc\r\nde");

    CHECK_FALSE(editor.View().GoToTop());

    CHECK(editor.View().InvalidatedLines().empty());
}

TEST_CASE("GoToBottom_WhenTheCursorIsInsideTheText_MovesAfterTheLastCharacter")
{
    TestEditor editor("abc\r\nde");
    editor.View().ForgetInvalidatedLines();

    CHECK(editor.View().GoToBottom());

    CHECK(editor.View().GetPosition() == Position{2, 1});
    CHECK(editor.View().InvalidatedLines() == LineRanges{{0, 0}, {1, 1}});
}

TEST_CASE("GoToBottom_WhenTheCursorEndsTheText_ReturnsFalse")
{
    TestEditor editor("abc\r\nde");
    REQUIRE(editor.View().MoveTo(Position{2, 1}));

    CHECK_FALSE(editor.View().GoToBottom());
}

TEST_CASE("GoToBottom_WhenTheTextIsEmpty_MovesToItsStart")
{
    TestEditor editor("");
    REQUIRE(editor.View().GetLineCount() == 0);
    REQUIRE(editor.View().MoveTo(Position{3, 2}, true));

    CHECK(editor.View().GoToBottom());
    CHECK(editor.View().GetPosition() == Position{0, 0});
    CHECK_FALSE(editor.View().GoToBottom());
}

TEST_CASE("GoToStart_WhenTheCursorIsInsideALine_MovesToColumnZero")
{
    TestEditor editor("abc");
    REQUIRE(editor.View().MoveTo(Position{2, 0}));

    CHECK(editor.View().GoToStart());

    CHECK(editor.View().GetPosition() == Position{0, 0});
}

TEST_CASE("GoToStart_WhenTheCursorIsAtColumnZero_ReturnsFalse")
{
    TestEditor editor("abc");

    CHECK_FALSE(editor.View().GoToStart());
}

TEST_CASE("GoToStart_WhenOnlyTheColumnKeptForVerticalMovesIsSet_ForgetsIt")
{
    TestEditor editor("abc\r\n\r\nabc");
    REQUIRE(editor.View().MoveTo(Position{2, 0}));
    REQUIRE(editor.View().GoToDown());
    REQUIRE(editor.View().GetPosition() == Position{0, 1});

    CHECK(editor.View().GoToStart());
    CHECK(editor.View().GoToDown());
    CHECK(editor.View().GetPosition() == Position{0, 2});
}

TEST_CASE("GoToStart_WhenThePositionIsDirty_OnlyAdjustsItFirst")
{
    TestEditor editor("ab");
    REQUIRE(editor.View().MoveTo(Position{9, 0}, true));

    CHECK_FALSE(editor.View().GoToStart());

    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("GoToEnd_WhenTheCursorEndsTheLine_ReturnsFalse")
{
    TestEditor editor("abc");
    REQUIRE(editor.View().MoveTo(Position{3, 0}));

    CHECK_FALSE(editor.View().GoToEnd());
}

TEST_CASE("GoToEnd_WhenTheCursorIsBelowTheText_MovesToColumnZero")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOL(true);
    editor.Global().SetCursorBeyondEOF(true);
    REQUIRE(editor.View().MoveTo(Position{3, 1}));

    CHECK(editor.View().GoToEnd());

    CHECK(editor.View().GetPosition() == Position{0, 1});
}

TEST_CASE("GoToEnd_WhenThePositionIsDirty_OnlyAdjustsItFirst")
{
    TestEditor editor("ab");
    REQUIRE(editor.View().MoveTo(Position{9, 0}, true));

    CHECK_FALSE(editor.View().GoToEnd());

    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("WordRight_WhenTheCursorIsOnAWord_MovesToTheStartOfTheNextWord")
{
    TestEditor editor("select a, b");

    CHECK(editor.View().WordRight());

    CHECK(editor.View().GetPosition() == Position{7, 0});
}

TEST_CASE("WordRight_WhenTheLineHasATab_CountsItsColumns")
{
    TestEditor editor("\tab cd");
    editor.FileSettings().SetTabSpacing(wideTabs);
    REQUIRE(editor.View().MoveTo(Position{4, 0}));

    CHECK(editor.View().WordRight());

    CHECK(editor.View().GetPosition() == Position{7, 0});
}

TEST_CASE("WordRight_WhenTheCursorEndsALine_MovesToTheFirstWordOfTheNextLine")
{
    TestEditor editor("ab\r\n  cd");
    REQUIRE(editor.View().MoveTo(Position{2, 0}));

    CHECK(editor.View().WordRight());

    CHECK(editor.View().GetPosition() == Position{2, 1});
}

TEST_CASE("WordRight_WhenTheCursorEndsTheText_MovesToTheStartOfTheLastLine")
{
    TestEditor editor("ab\r\ncd");
    REQUIRE(editor.View().MoveTo(Position{2, 1}));

    CHECK(editor.View().WordRight());

    CHECK(editor.View().GetPosition() == Position{0, 1});
}

TEST_CASE("WordRight_WhenTheCursorMayGoBeyondTheEnds_MovesOneLineDownBelowTheText")
{
    TestEditor editor("ab\r\ncd");
    editor.Global().SetCursorBeyondEOL(true);
    editor.Global().SetCursorBeyondEOF(true);
    REQUIRE(editor.View().MoveTo(Position{2, 1}));

    CHECK(editor.View().WordRight());
    CHECK(editor.View().GetPosition() == Position{0, 2});
    CHECK(editor.View().WordRight());
    CHECK(editor.View().GetPosition() == Position{0, 3});
}

TEST_CASE("WordRight_WhenThePositionIsDirty_OnlyAdjustsItFirst")
{
    TestEditor editor("ab cd");
    REQUIRE(editor.View().MoveTo(Position{9, 0}, true));

    CHECK_FALSE(editor.View().WordRight());

    CHECK(editor.View().GetPosition() == Position{5, 0});
}

TEST_CASE("WordLeft_WhenTheCursorIsInsideAWord_MovesToItsStart")
{
    TestEditor editor("select abc");
    REQUIRE(editor.View().MoveTo(Position{9, 0}));

    CHECK(editor.View().WordLeft());

    CHECK(editor.View().GetPosition() == Position{7, 0});
}

TEST_CASE("WordLeft_WhenTheCursorStartsALine_MovesToTheLastWordOfThePreviousLine")
{
    TestEditor editor("ab cd\r\nef");
    REQUIRE(editor.View().MoveTo(Position{0, 1}));

    CHECK(editor.View().WordLeft());

    CHECK(editor.View().GetPosition() == Position{3, 0});
}

TEST_CASE("WordLeft_WhenTheCursorStartsTheText_ReturnsFalse")
{
    TestEditor editor("ab cd");

    CHECK_FALSE(editor.View().WordLeft());

    CHECK(editor.View().GetPosition() == Position{0, 0});
}

TEST_CASE("WordLeft_WhenTheCursorIsBelowTheTextPastColumnZero_MovesToColumnZero")
{
    TestEditor editor("ab\r\ncd");
    editor.Global().SetCursorBeyondEOL(true);
    editor.Global().SetCursorBeyondEOF(true);
    REQUIRE(editor.View().MoveTo(Position{3, 3}));

    CHECK(editor.View().WordLeft());

    CHECK(editor.View().GetPosition() == Position{0, 3});
}

TEST_CASE("WordLeft_WhenTheCursorIsAtColumnZeroFarBelowTheText_GoesUpOneLineOnly")
{
    TestEditor editor("ab\r\ncd");
    editor.Global().SetCursorBeyondEOL(true);
    editor.Global().SetCursorBeyondEOF(true);
    REQUIRE(editor.View().MoveTo(Position{0, 4}));

    CHECK(editor.View().WordLeft());

    CHECK(editor.View().GetPosition() == Position{0, 3});
}

TEST_CASE("WordLeft_WhenTheCursorIsAtColumnZeroJustBelowTheText_MovesToTheLastWordOfTheLastLine")
{
    TestEditor editor("ab\r\nxy cd");
    editor.Global().SetCursorBeyondEOL(true);
    editor.Global().SetCursorBeyondEOF(true);
    REQUIRE(editor.View().MoveTo(Position{0, 2}));

    CHECK(editor.View().WordLeft());

    CHECK(editor.View().GetPosition() == Position{3, 1});
}

TEST_CASE("WordLeft_WhenThePositionIsDirty_OnlyAdjustsItFirst")
{
    TestEditor editor("ab cd");
    REQUIRE(editor.View().MoveTo(Position{9, 0}, true));

    CHECK_FALSE(editor.View().WordLeft());

    CHECK(editor.View().GetPosition() == Position{5, 0});
}

TEST_CASE("DeleteWordToRight_WhenTheCursorIsOnDelimiters_DeletesOneDelimiter")
{
    TestEditor editor("a,,b");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().DeleteWordToRight();

    CHECK(editor.Line(0) == L"a,b");
}

TEST_CASE("DeleteWordToLeft_WhenTheCursorFollowsDelimiters_DeletesOneDelimiter")
{
    TestEditor editor("a,,b");
    REQUIRE(editor.View().MoveTo(Position{3, 0}));

    editor.View().DeleteWordToLeft();

    CHECK(editor.Line(0) == L"a,b");
}

TEST_CASE("MoveTo_WhenForced_KeepsThePositionAndLeavesItToTheNextMoveToAdjust")
{
    TestEditor editor("ab");

    CHECK(editor.View().MoveTo(Position{5, 0}, true));
    CHECK(editor.View().GetPosition() == Position{5, 0});
    CHECK_FALSE(editor.View().GoToEnd());
    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE("MoveTo_WhenForcedInsideATab_StillMovesToTheStartOfTheTab")
{
    TestEditor editor("\tab");
    editor.FileSettings().SetTabSpacing(wideTabs);

    CHECK(editor.View().MoveTo(Position{2, 0}, true));

    CHECK(editor.View().GetPosition() == Position{0, 0});
}

TEST_CASE("MoveTo_WhenTheCursorMayGoBeyondBothEnds_KeepsThePosition")
{
    TestEditor editor("ab\r\ncd");
    editor.Global().SetCursorBeyondEOL(true);
    editor.Global().SetCursorBeyondEOF(true);

    CHECK(editor.View().MoveTo(Position{5, 3}));

    CHECK(editor.View().GetPosition() == Position{5, 3});
}

TEST_CASE("MoveTo_WhenTheCursorMayGoBeyondTheEndOfALineOnly_StopsOnTheLastLineAtTheSameColumn")
{
    TestEditor editor("ab\r\ncd");
    editor.Global().SetCursorBeyondEOL(true);

    CHECK(editor.View().MoveTo(Position{5, 3}));

    CHECK(editor.View().GetPosition() == Position{5, 1});
}

TEST_CASE("MoveTo_WhenTheCursorMayGoBeyondTheEndOfTheTextOnly_StopsAtTheEndOfTheLine")
{
    TestEditor editor("ab\r\ncd");
    editor.Global().SetCursorBeyondEOF(true);

    CHECK(editor.View().MoveTo(Position{5, 0}));
    CHECK(editor.View().GetPosition() == Position{2, 0});
    CHECK(editor.View().MoveTo(Position{5, 3}));
    CHECK(editor.View().GetPosition() == Position{0, 3});
}

TEST_CASE("MoveTo_WhenTheCursorMayGoBeyondNeitherEnd_StopsAtTheEndOfTheLine")
{
    TestEditor editor("ab\r\ncd");

    CHECK(editor.View().MoveTo(Position{5, 0}));

    CHECK(editor.View().GetPosition() == Position{2, 0});
}

TEST_CASE(
    "MoveTo_WhenThePositionIsBelowTheTextAndTheCursorMayGoBeyondNeitherEnd_BoundsTheColumnByTheLastLine")
{
    TestEditor editor("abc\r\ndefgh\r\nijklmnop");

    CHECK(editor.View().MoveTo(Position{5, 100}));
    CHECK(editor.View().GetPosition() == Position{5, 2});
    CHECK(editor.View().MoveTo(Position{20, 100}));
    CHECK(editor.View().GetPosition() == Position{8, 2});
}

TEST_CASE("MoveTo_WhenThePositionIsNegative_MovesToTheStartOfTheText")
{
    TestEditor editor("ab\r\ncd");
    REQUIRE(editor.View().MoveTo(Position{1, 1}));

    CHECK(editor.View().MoveTo(Position{-3, -2}));

    CHECK(editor.View().GetPosition() == Position{0, 0});
}

TEST_CASE("MoveTo_WhenTheTextIsEmpty_MovesToItsStart")
{
    TestEditor editor("");

    CHECK(editor.View().MoveTo(Position{3, 2}));

    CHECK(editor.View().GetPosition() == Position{0, 0});
}

TEST_CASE("MoveTo_WhenTheLineChanges_RepaintsTheLineLeftThenTheLineReached")
{
    TestEditor editor("ab\r\ncd\r\nef");

    REQUIRE(editor.View().MoveTo(Position{1, 2}));
    CHECK(editor.View().InvalidatedLines() == LineRanges{{0, 0}, {2, 2}});
    editor.View().ForgetInvalidatedLines();
    REQUIRE(editor.View().MoveTo(Position{0, 2}));
    CHECK(editor.View().InvalidatedLines().empty());
}

TEST_CASE("MoveTo_WhenCalled_AdjustsTheCaretOfTheView")
{
    TestEditor editor("ab");
    const int before = editor.View().CaretAdjustmentCount();

    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    CHECK(editor.View().CaretAdjustmentCount() == before + 1);
}

TEST_CASE("AdjustPosition_WhenForced_OnlyRaisesNegativeValuesToZero")
{
    TestEditor editor("\tab");
    editor.FileSettings().SetTabSpacing(wideTabs);
    Position negative{-1, -2};
    Position far{9, 9};

    editor.View().AdjustPosition(negative, true);
    editor.View().AdjustPosition(far, true);

    CHECK(negative == Position{0, 0});
    CHECK(far == Position{9, 9});
}

TEST_CASE("AdjustPosition_WhenThePositionIsBelowTheTextAndTheCursorMayGoBeyondNeitherEnd_"
          "BoundsTheColumnByTheLastLine")
{
    TestEditor editor("abc\r\ndefgh\r\nijklmnop");
    Position inside{5, 100};
    Position past{20, 100};

    editor.View().AdjustPosition(inside);
    editor.View().AdjustPosition(past);

    CHECK(inside == Position{5, 2});
    CHECK(past == Position{8, 2});
}

TEST_CASE("AdjustPosition_WhenTheCursorMayGoBeyondOneEndOnly_BoundsTheOther")
{
    TestEditor editor("ab\r\ncd");
    Position pastTheLine{5, 0};
    Position belowTheText{5, 3};

    editor.Global().SetCursorBeyondEOF(true);
    editor.View().AdjustPosition(pastTheLine);
    editor.Global().SetCursorBeyondEOF(false);
    editor.Global().SetCursorBeyondEOL(true);
    editor.View().AdjustPosition(belowTheText);

    CHECK(pastTheLine == Position{2, 0});
    CHECK(belowTheText == Position{5, 1});
}

TEST_CASE("AdjustPosition_WhenTheTextIsEmpty_GivesItsStart")
{
    TestEditor editor("");
    Position pos{3, 2};

    editor.View().AdjustPosition(pos);

    CHECK(pos == Position{0, 0});
}

TEST_CASE("SmartGoToStart_WhenRepeated_AlternatesBetweenTheFirstCharacterAndColumnZero")
{
    TestEditor editor("   abc");
    REQUIRE(editor.View().MoveTo(Position{5, 0}));

    CHECK(editor.View().SmartGoToStart());
    CHECK(editor.View().GetPosition() == Position{3, 0});
    CHECK(editor.View().SmartGoToStart());
    CHECK(editor.View().GetPosition() == Position{0, 0});
    CHECK(editor.View().SmartGoToStart());
    CHECK(editor.View().GetPosition() == Position{3, 0});
}

TEST_CASE("SmartGoToStart_WhenTheLineStartsWithATab_MovesToTheColumnAfterTheTab")
{
    TestEditor editor("\tabc");
    editor.FileSettings().SetTabSpacing(wideTabs);
    REQUIRE(editor.View().MoveTo(Position{6, 0}));

    CHECK(editor.View().SmartGoToStart());

    CHECK(editor.View().GetPosition() == Position{4, 0});
}

TEST_CASE("SmartGoToStart_WhenTheLineIsEmpty_ReturnsFalse")
{
    TestEditor editor("\r\nab");

    CHECK_FALSE(editor.View().SmartGoToStart());
}

TEST_CASE("SmartGoToStart_WhenSmartHomeIsOff_MovesToColumnZero")
{
    TestEditor editor("   abc");
    editor.Global().SetUseSmartHome(false);
    REQUIRE(editor.View().MoveTo(Position{5, 0}));

    CHECK(editor.View().SmartGoToStart());

    CHECK(editor.View().GetPosition() == Position{0, 0});
}

TEST_CASE("SmartGoToStart_WhenTheCursorIsBelowTheText_MovesToColumnZero")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOL(true);
    editor.Global().SetCursorBeyondEOF(true);
    REQUIRE(editor.View().MoveTo(Position{3, 1}));

    CHECK(editor.View().SmartGoToStart());

    CHECK(editor.View().GetPosition() == Position{0, 1});
}

TEST_CASE("SmartGoToEnd_WhenRepeated_AlternatesBetweenTheLastCharacterAndTheEndOfTheLine")
{
    TestEditor editor("");
    LoadKeepingTrailingBlanks(editor, "abc   ");

    CHECK(editor.View().SmartGoToEnd());
    CHECK(editor.View().GetPosition() == Position{3, 0});
    CHECK(editor.View().SmartGoToEnd());
    CHECK(editor.View().GetPosition() == Position{6, 0});
    CHECK(editor.View().SmartGoToEnd());
    CHECK(editor.View().GetPosition() == Position{3, 0});
}

TEST_CASE("SmartGoToEnd_WhenTheLineEndsWithATab_CountsItsColumns")
{
    TestEditor editor("");
    LoadKeepingTrailingBlanks(editor, "ab\t");
    editor.FileSettings().SetTabSpacing(wideTabs);

    CHECK(editor.View().SmartGoToEnd());
    CHECK(editor.View().GetPosition() == Position{2, 0});
    CHECK(editor.View().SmartGoToEnd());
    CHECK(editor.View().GetPosition() == Position{4, 0});
}

TEST_CASE("SmartGoToEnd_WhenTheLineIsEmpty_ReturnsFalse")
{
    TestEditor editor("\r\nab");

    CHECK_FALSE(editor.View().SmartGoToEnd());
}

TEST_CASE("SmartGoToEnd_WhenSmartEndIsOff_MovesToTheEndOfTheLine")
{
    TestEditor editor("");
    LoadKeepingTrailingBlanks(editor, "abc   ");
    editor.Global().SetUseSmartEnd(false);

    CHECK(editor.View().SmartGoToEnd());

    CHECK(editor.View().GetPosition() == Position{6, 0});
}

TEST_CASE("SmartGoToEnd_WhenTheCursorIsBelowTheText_MovesToColumnZero")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOL(true);
    editor.Global().SetCursorBeyondEOF(true);
    REQUIRE(editor.View().MoveTo(Position{3, 1}));

    CHECK(editor.View().SmartGoToEnd());

    CHECK(editor.View().GetPosition() == Position{0, 1});
}

TEST_CASE("WordFromPoint_WhenThePointIsOnAWord_GivesItsColumns")
{
    TestEditor editor("select abc from");
    Square word;

    CHECK(editor.View().WordFromPoint(Position{8, 0}, word));

    CHECK(word.start == Position{7, 0});
    CHECK(word.end == Position{10, 0});
}

TEST_CASE("WordFromPoint_WhenTheLineHasATab_GivesScreenColumns")
{
    TestEditor editor("\tabc");
    editor.FileSettings().SetTabSpacing(wideTabs);
    Square word;

    CHECK(editor.View().WordFromPoint(Position{5, 0}, word));

    CHECK(word.start == Position{4, 0});
    CHECK(word.end == Position{7, 0});
}

TEST_CASE("WordFromPoint_WhenDelimitersAreGiven_UsesThemInsteadOfThoseOfTheText")
{
    TestEditor editor("a.b c");
    Square textWord;
    Square givenWord;

    CHECK(editor.View().WordFromPoint(Position{0, 0}, textWord));
    CHECK(editor.View().WordFromPoint(Position{0, 0}, givenWord, " "));

    CHECK(textWord.end == Position{1, 0});
    CHECK(givenWord.end == Position{3, 0});
}

TEST_CASE("WordFromPoint_WhenThePointIsAmongBlanks_ReturnsFalseAndClearsTheSquare")
{
    TestEditor editor("ab   cd");
    Square word{Position{1, 1}, Position{2, 2}};

    CHECK_FALSE(editor.View().WordFromPoint(Position{3, 0}, word));

    CHECK(word.start == Position{});
    CHECK(word.end == Position{});
}

TEST_CASE("WordFromPoint_WhenThePointIsPastTheEndOfTheLineOrBelowTheText_ReturnsFalse")
{
    TestEditor editor("abc");
    Square word;

    CHECK_FALSE(editor.View().WordFromPoint(Position{4, 0}, word));
    CHECK_FALSE(editor.View().WordFromPoint(Position{0, 1}, word));
}

TEST_CASE("WordOrSpaceFromPoint_WhenThePointIsAmongBlanks_GivesTheRunOfBlanks")
{
    TestEditor editor("ab   cd");
    Square run;

    CHECK(editor.View().WordOrSpaceFromPoint(Position{3, 0}, run));

    CHECK(run.start == Position{2, 0});
    CHECK(run.end == Position{5, 0});
}

TEST_CASE("WordOrSpaceFromPoint_WhenThePointIsOnDelimiters_GivesTheRunOfCharactersThatAreNotBlanks")
{
    TestEditor editor("a := b");
    Square run;

    CHECK(editor.View().WordOrSpaceFromPoint(Position{2, 0}, run));

    CHECK(run.start == Position{2, 0});
    CHECK(run.end == Position{4, 0});
}

TEST_CASE("WordOrSpaceFromPoint_WhenThePointIsOnAWord_GivesTheWord")
{
    TestEditor editor("ab   cd");
    Square word;

    CHECK(editor.View().WordOrSpaceFromPoint(Position{0, 0}, word));

    CHECK(word.start == Position{0, 0});
    CHECK(word.end == Position{2, 0});
}

TEST_CASE("WordOrSpaceFromPoint_WhenDelimitersAreGiven_UsesThemInsteadOfThoseOfTheText")
{
    TestEditor editor("a.b c");
    Square word;

    CHECK(editor.View().WordOrSpaceFromPoint(Position{1, 0}, word, " "));

    CHECK(word.start == Position{0, 0});
    CHECK(word.end == Position{3, 0});
}

TEST_CASE("WordOrSpaceFromPoint_WhenTheLineIsEmptyOrBelowTheText_ReturnsFalse")
{
    TestEditor editor("\r\nab");
    Square run;

    CHECK_FALSE(editor.View().WordOrSpaceFromPoint(Position{0, 0}, run));
    CHECK_FALSE(editor.View().WordOrSpaceFromPoint(Position{0, 2}, run));
}

TEST_CASE("GetBlockOrWordUnderCursor_WhenNothingIsSelected_GivesTheWordUnderTheCursor")
{
    TestEditor editor("select abc");
    REQUIRE(editor.View().MoveTo(Position{8, 0}));
    std::wstring text = L"old";
    Square square;

    CHECK(editor.View().GetBlockOrWordUnderCursor(text, square, true));

    CHECK(text == L"abc");
    CHECK(square.start == Position{7, 0});
    CHECK(square.end == Position{10, 0});
}

TEST_CASE("GetBlockOrWordUnderCursor_WhenTheSelectionIsReversed_GivesItInTextOrder")
{
    TestEditor editor("select abc");
    editor.View().SetSelection(Square{Position{4, 0}, Position{1, 0}});
    std::wstring text;
    Square square;

    CHECK(editor.View().GetBlockOrWordUnderCursor(text, square, true));

    CHECK(text == L"ele");
    CHECK(square.start == Position{1, 0});
    CHECK(square.end == Position{4, 0});
}

TEST_CASE("GetBlockOrWordUnderCursor_WhenTheSelectionSpansLines_GivesItUnlessOneLineIsAsked")
{
    TestEditor editor("ab\r\ncd");
    editor.View().SetSelection(Square{Position{1, 0}, Position{1, 1}});
    std::wstring oneLine = L"old";
    std::wstring anyLines;
    Square square;

    CHECK_FALSE(editor.View().GetBlockOrWordUnderCursor(oneLine, square, true));
    CHECK(editor.View().GetBlockOrWordUnderCursor(anyLines, square, false));

    CHECK(oneLine.empty());
    CHECK(anyLines == L"b\r\nc");
}

TEST_CASE("GetBlockOrWordUnderCursor_WhenTheCursorIsAmongBlanks_ReturnsFalseAndAnEmptyText")
{
    TestEditor editor("ab   cd");
    REQUIRE(editor.View().MoveTo(Position{3, 0}));
    std::wstring text = L"old";
    Square square;

    CHECK_FALSE(editor.View().GetBlockOrWordUnderCursor(text, square, true));

    CHECK(text.empty());
    CHECK(square.is_empty());
}
