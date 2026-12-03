// EditContext, OEContextBlocks.cpp: the block of the selection, copied, pasted and deleted in stream and in
// column mode, with what Undo and Redo bring back.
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

std::wstring BlockOf(TestEditor& editor, EBlockMode mode, Square square)
{
    editor.View().SetBlockMode(mode);
    editor.View().SetSelection(square);
    std::wstring block;
    editor.View().GetBlock(block);
    return block;
}

// A selection from `start` to `end` with the cursor at its end, as the mouse or Shift and the arrows leave
// it.
void Select(TestEditor& editor, EBlockMode mode, Position start, Position end)
{
    editor.View().SetBlockMode(mode);
    editor.View().SetSelection(Square{start, end});
    REQUIRE(editor.View().MoveTo(end, true));
}

} // namespace

TEST_CASE("GetBlock_WhenNothingIsSelected_LeavesTheStringAsItWas")
{
    TestEditor editor("abc");
    std::wstring block = L">";

    editor.View().GetBlock(block);

    CHECK(block == L">");
}

TEST_CASE("GetBlock_WhenTheStringHoldsText_AppendsTheBlockToIt")
{
    TestEditor editor("abc");
    editor.View().SetSelection(Square{Position{0, 0}, Position{2, 0}});
    std::wstring block = L">";

    editor.View().GetBlock(block);

    CHECK(block == L">ab");
}

TEST_CASE("GetBlock_WhenASquareIsGiven_TakesItInsteadOfTheSelection")
{
    TestEditor editor("abc\r\ndef");
    editor.View().SetSelection(Square{Position{0, 0}, Position{1, 0}});
    const Square square{Position{1, 1}, Position{3, 1}};
    std::wstring block;

    editor.View().GetBlock(block, &square);

    CHECK(block == L"ef");
}

TEST_CASE("GetBlock_WhenTheStreamSelectionIsReversed_GivesItInTextOrder")
{
    TestEditor editor("abc\r\ndef");

    const std::wstring block = BlockOf(editor, EBlockMode::Stream, Square{Position{2, 1}, Position{1, 0}});

    CHECK(block == L"bc\r\nde");
}

TEST_CASE("GetBlock_WhenAStreamBlockEndsPastTheEndOfItsLastLine_AddsALineBreak")
{
    TestEditor editor("abc\r\ndef");

    const std::wstring block = BlockOf(editor, EBlockMode::Stream, Square{Position{1, 0}, Position{5, 0}});

    CHECK(block == L"bc\r\n");
}

TEST_CASE("GetBlock_WhenAStreamBlockEndsBelowTheText_TakesTheMissingLinesAsEmptyLines")
{
    TestEditor editor("abc");

    const std::wstring block = BlockOf(editor, EBlockMode::Stream, Square{Position{1, 0}, Position{2, 2}});

    CHECK(block == L"bc\r\n\r\n\r\n");
}

TEST_CASE("GetBlock_WhenAStreamBlockEndsAtTheStartOfTheLineBelowTheText_AddsNoLineBreakAfterIt")
{
    TestEditor editor("abc");

    const std::wstring block = BlockOf(editor, EBlockMode::Stream, Square{Position{1, 0}, Position{0, 1}});

    CHECK(block == L"bc\r\n");
}

TEST_CASE("GetBlock_WhenAStreamBlockStartsAfterATab_KeepsTheTabsOfTheLinesItTakesWhole")
{
    TestEditor editor("\tab\r\n\tcd\r\n\tef");
    editor.FileSettings().SetTabSpacing(wideTabs);

    const std::wstring block = BlockOf(editor, EBlockMode::Stream, Square{Position{5, 0}, Position{5, 2}});

    CHECK(block == L"b\r\n\tcd\r\n\te");
}

TEST_CASE("GetBlock_WhenTheColumnsOfAColumnBlockAreReversed_TakesThemInOrder")
{
    TestEditor editor("abcd\r\nefgh");

    const std::wstring block = BlockOf(editor, EBlockMode::Column, Square{Position{3, 0}, Position{1, 1}});

    CHECK(block == L"bc\r\nfg");
}

TEST_CASE("GetBlock_WhenAColumnBlockCutsATab_TakesTheColumnsAsSpaces")
{
    TestEditor editor("a\tbc\r\nabcdefg");
    editor.FileSettings().SetTabSpacing(wideTabs);

    const std::wstring block = BlockOf(editor, EBlockMode::Column, Square{Position{2, 0}, Position{5, 1}});

    CHECK(block == L"  b\r\ncde");
}

TEST_CASE("GetBlock_WhenAColumnBlockGoesPastTheEndOfALine_FillsItWithSpaces")
{
    TestEditor editor("ab\r\nabcdefg");

    const std::wstring block = BlockOf(editor, EBlockMode::Column, Square{Position{1, 0}, Position{4, 1}});

    CHECK(block == L"b  \r\nbcd");
}

TEST_CASE("InsertBlock_WhenTheTextIsOneLine_InsertsItAtTheCursorAndPutsTheCursorAfterIt")
{
    TestEditor editor("xy");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().InsertBlock(L"ab", true);

    CHECK(editor.Line(0) == L"xaby");
    CHECK(editor.View().GetPosition() == Position{3, 0});
    CHECK(editor.View().IsSelectionEmpty());
}

TEST_CASE("InsertBlock_WhenTheSelectionIsNotHidden_SelectsTheInsertedText")
{
    TestEditor editor("xy");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().InsertBlock(L"ab", false);

    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{3, 0});
}

TEST_CASE("InsertBlock_WhenBlockKeepMarkingIsOn_KeepsTheInsertedTextSelected")
{
    TestEditor editor("xy");
    editor.Global().SetBlockKeepMarking(true);
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().InsertBlock(L"ab");

    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{3, 0});
}

TEST_CASE("InsertBlock_WhenBlockKeepMarkingIsOff_HidesTheSelection")
{
    TestEditor editor("xy");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().InsertBlock(L"ab");

    CHECK(editor.Line(0) == L"xaby");
    CHECK(editor.View().IsSelectionEmpty());
}

TEST_CASE("InsertBlock_WhenTheTextHasSeveralLines_SplitsTheLineAtTheCursor")
{
    TestEditor editor("xy");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().InsertBlock(L"ab\r\ncd\r\nef", false);

    CHECK(editor.View().GetLineCount() == 3);
    CHECK(editor.Line(0) == L"xab");
    CHECK(editor.Line(1) == L"cd");
    CHECK(editor.Line(2) == L"efy");
    CHECK(editor.View().GetPosition() == Position{2, 2});
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{2, 2});
}

TEST_CASE("InsertBlock_WhenTheTextEndsWithALineBreak_PutsTheCursorAtTheStartOfTheNextLine")
{
    TestEditor editor("xy");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().InsertBlock(L"ab\r\n", true);

    CHECK(editor.View().GetLineCount() == 2);
    CHECK(editor.Line(0) == L"xab");
    CHECK(editor.Line(1) == L"y");
    CHECK(editor.View().GetPosition() == Position{0, 1});
}

TEST_CASE("InsertBlock_WhenTheTextIsEmpty_InsertsNothingAndSelectsNothing")
{
    TestEditor editor("xy");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().InsertBlock(L"", false);

    CHECK(editor.Line(0) == L"xy");
    CHECK(editor.View().GetPosition() == Position{1, 0});
    CHECK(editor.View().IsSelectionEmpty());
}

TEST_CASE("InsertBlock_WhenTheLinesKeepTheirTabs_PutsTheCursorAtTheScreenColumnAfterTheText")
{
    TestEditor editor("xy");
    KeepTabs(editor, wideTabs);
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().InsertBlock(L"\ta", true);

    CHECK(editor.Line(0) == L"x\tay");
    CHECK(editor.View().GetPosition() == Position{5, 0});
}

TEST_CASE("InsertBlock_WhenTheLastLineOfTheTextStartsWithATab_PutsTheCursorAtItsScreenColumn")
{
    TestEditor editor("xy");
    KeepTabs(editor, wideTabs);
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().InsertBlock(L"a\r\n\tb", true);

    CHECK(editor.Line(0) == L"xa");
    CHECK(editor.Line(1) == L"\tby");
    CHECK(editor.View().GetPosition() == Position{5, 1});
}

TEST_CASE("InsertBlock_WhenTheCursorIsPastTheEndOfTheLine_FillsTheGapWithBlanks")
{
    TestEditor editor("ab");
    editor.Global().SetCursorBeyondEOL(true);
    REQUIRE(editor.View().MoveTo(Position{4, 0}));

    editor.View().InsertBlock(L"x", true);

    CHECK(editor.Line(0) == L"ab  x");
    CHECK(editor.View().GetPosition() == Position{5, 0});
}

TEST_CASE("InsertBlock_ThenUndo_RestoresTheTextAndTheCursor")
{
    TestEditor editor("xy");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));
    editor.View().InsertBlock(L"ab\r\ncd", true);

    editor.View().Undo();

    CHECK(editor.View().GetLineCount() == 1);
    CHECK(editor.Line(0) == L"xy");
    CHECK(editor.View().GetPosition() == Position{1, 0});
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("InsertBlock_ThenUndo_BringsBackTheSelectionOfBeforeThePaste")
{
    TestEditor editor("xy");
    Select(editor, EBlockMode::Stream, Position{0, 0}, Position{1, 0});
    editor.View().InsertBlock(L"ab", true);

    editor.View().Undo();

    CHECK(editor.Line(0) == L"xy");
    CHECK(SelectionOf(editor).start == Position{0, 0});
    CHECK(SelectionOf(editor).end == Position{1, 0});
}

TEST_CASE("InsertBlock_WhenTheSelectionIsNotPutInUndo_UndoLeavesNoSelection")
{
    TestEditor editor("xy");
    Select(editor, EBlockMode::Stream, Position{0, 0}, Position{1, 0});
    editor.View().InsertBlock(L"ab", true, false);

    editor.View().Undo();

    CHECK(editor.Line(0) == L"xy");
    CHECK(editor.View().IsSelectionEmpty());
}

TEST_CASE("InsertBlock_ThenUndoAndRedo_SelectsTheInsertedText")
{
    TestEditor editor("xy");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));
    editor.View().InsertBlock(L"ab", true);
    editor.View().Undo();

    editor.View().Redo();

    CHECK(editor.Line(0) == L"xaby");
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{3, 0});
    CHECK(editor.View().GetPosition() == Position{3, 0});
}

TEST_CASE("InsertBlock_WhenAColumnSelectionHasNoWidth_InsertsTheLineOnEachOfItsLines")
{
    TestEditor editor("ab\r\ncd\r\nef");
    Select(editor, EBlockMode::Column, Position{1, 0}, Position{1, 2});

    editor.View().InsertBlock(L"xy", true);

    CHECK(editor.Line(0) == L"axyb");
    CHECK(editor.Line(1) == L"cxyd");
    CHECK(editor.Line(2) == L"exyf");
    CHECK(editor.View().GetPosition() == Position{3, 2});
    CHECK(SelectionOf(editor).start == Position{3, 0});
    CHECK(SelectionOf(editor).end == Position{3, 2});
}

TEST_CASE("InsertBlock_WhenAColumnSelectionHasNoWidthAndTheLinesHaveTabs_ReplacesTheTabsItCrossesBySpaces")
{
    TestEditor editor("a\tb\r\na\tc");
    KeepTabs(editor, wideTabs);
    Select(editor, EBlockMode::Column, Position{2, 0}, Position{2, 1});

    editor.View().InsertBlock(L"x", true);

    CHECK(editor.Line(0) == L"a x  b");
    CHECK(editor.Line(1) == L"a x  c");
    CHECK(editor.View().GetPosition() == Position{2, 1});
}

TEST_CASE("InsertBlock_WhenTheColumnTextHasSeveralLines_InsertsThemAsARectangleAsWideAsTheWidestLine")
{
    TestEditor editor("ab\r\ncd\r\nef");
    editor.View().SetBlockMode(EBlockMode::Column);
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().InsertBlock(L"x\r\nyyy", false);

    CHECK(editor.Line(0) == L"ax  b");
    CHECK(editor.Line(1) == L"cyyyd");
    CHECK(editor.Line(2) == L"ef");
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{4, 1});
    CHECK(editor.View().GetPosition() == Position{4, 1});
}

TEST_CASE("InsertBlock_WhenColBlockCursorToStartAfterPasteIsOff_LeavesTheCursorWhereThePasteStarted")
{
    TestEditor editor("ab\r\ncd\r\nef");
    editor.Global().SetColBlockCursorToStartAfterPaste(false);
    editor.View().SetBlockMode(EBlockMode::Column);
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().InsertBlock(L"x\r\nyyy", false);

    CHECK(editor.Line(1) == L"cyyyd");
    CHECK(editor.View().GetPosition() == Position{1, 0});
}

TEST_CASE("InsertBlock_WhenTheColumnTextHasTabs_InsertsThemAsSpaces")
{
    TestEditor editor("abc");
    KeepTabs(editor, wideTabs);
    editor.View().SetBlockMode(EBlockMode::Column);

    editor.View().InsertBlock(L"\tx", false);

    CHECK(editor.Line(0) == L"    xabc");
    CHECK(SelectionOf(editor).end == Position{5, 0});
}

TEST_CASE("InsertBlock_WhenTheCursorIsAtTheEndOfAColumnSelection_PastesAtItsStart")
{
    TestEditor editor("abc\r\ndef");
    Select(editor, EBlockMode::Column, Position{0, 0}, Position{2, 1});

    editor.View().InsertBlock(L"x", false);

    CHECK(editor.Line(0) == L"xabc");
    CHECK(editor.Line(1) == L"def");
    CHECK(SelectionOf(editor).start == Position{0, 0});
    CHECK(SelectionOf(editor).end == Position{1, 0});
    CHECK(editor.View().GetPosition() == Position{1, 0});
}

TEST_CASE("InsertBlock_WhenAColumnPasteGoesBelowTheText_AddsTheMissingLines")
{
    TestEditor editor("ab");
    editor.View().SetBlockMode(EBlockMode::Column);
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().InsertBlock(L"x\r\ny", false);

    CHECK(editor.View().GetLineCount() == 2);
    CHECK(editor.Line(0) == L"axb");
    CHECK(editor.Line(1) == L" y");
}

TEST_CASE("InsertBlock_WhenAColumnPasteIsEmpty_LeavesTheTextTheCursorAndNoSelection")
{
    TestEditor editor("ab\r\ncd");
    editor.View().SetBlockMode(EBlockMode::Column);
    REQUIRE(editor.View().MoveTo(Position{1, 1}));

    editor.View().InsertBlock(L"", false);

    CHECK(editor.Line(0) == L"ab");
    CHECK(editor.Line(1) == L"cd");
    CHECK(editor.View().GetPosition().line == 1);
    CHECK(editor.View().GetPosition().column == 1);
    CHECK(editor.View().IsSelectionEmpty());
}

TEST_CASE("DeleteBlock_WhenTheStreamSelectionIsOnOneLine_DeletesItAndPutsTheCursorAtItsStart")
{
    TestEditor editor("abcd");
    Select(editor, EBlockMode::Stream, Position{1, 0}, Position{3, 0});

    editor.View().DeleteBlock();

    CHECK(editor.Line(0) == L"ad");
    CHECK(editor.View().GetPosition() == Position{1, 0});
    CHECK(editor.View().IsSelectionEmpty());
}

TEST_CASE("DeleteBlock_WhenTheStreamSelectionSpansSeveralLines_JoinsItsFirstAndLastLines")
{
    TestEditor editor("abc\r\ndef\r\nghi\r\njkl");
    Select(editor, EBlockMode::Stream, Position{1, 0}, Position{2, 2});

    editor.View().DeleteBlock();

    CHECK(editor.View().GetLineCount() == 2);
    CHECK(editor.Line(0) == L"ai");
    CHECK(editor.Line(1) == L"jkl");
    CHECK(editor.View().GetPosition() == Position{1, 0});
}

TEST_CASE("DeleteBlock_WhenTheStreamSelectionIsReversed_DeletesTheSameText")
{
    TestEditor editor("abc\r\ndef\r\nghi");
    Select(editor, EBlockMode::Stream, Position{2, 2}, Position{1, 0});

    editor.View().DeleteBlock();

    CHECK(editor.View().GetLineCount() == 1);
    CHECK(editor.Line(0) == L"ai");
    CHECK(editor.View().GetPosition() == Position{1, 0});
}

TEST_CASE("DeleteBlock_WhenTheStreamSelectionStartsPastTheEndOfItsLine_PadsTheLineBeforeJoiningTheNext")
{
    TestEditor editor("ab\r\ncdef");
    editor.Global().SetCursorBeyondEOL(true);
    Select(editor, EBlockMode::Stream, Position{4, 0}, Position{2, 1});

    editor.View().DeleteBlock();

    CHECK(editor.View().GetLineCount() == 1);
    CHECK(editor.Line(0) == L"ab  ef");
    CHECK(editor.View().GetPosition() == Position{4, 0});
}

TEST_CASE("DeleteBlock_WhenTheStreamSelectionEndsBelowTheText_DeletesUpToTheEnd")
{
    TestEditor editor("abc\r\ndef");
    editor.View().SetSelection(Square{Position{1, 0}, Position{2, 2}});

    editor.View().DeleteBlock();

    CHECK(editor.View().GetLineCount() == 1);
    CHECK(editor.Line(0) == L"a");
    CHECK(editor.View().GetPosition() == Position{1, 0});
}

TEST_CASE("DeleteBlock_WhenTheSelectionStartsAtTheEndOfTheLastLine_OnlyClearsTheSelectionAndMovesToItsStart")
{
    TestEditor editor("abc");
    editor.View().SetSelection(Square{Position{3, 0}, Position{2, 1}});

    editor.View().DeleteBlock();

    CHECK(editor.Line(0) == L"abc");
    CHECK(editor.View().IsSelectionEmpty());
    CHECK(editor.View().GetPosition() == Position{3, 0});
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("DeleteBlock_WhenNothingIsSelected_LeavesTheTextAndTheCursor")
{
    TestEditor editor("abc");
    REQUIRE(editor.View().MoveTo(Position{1, 0}));

    editor.View().DeleteBlock();

    CHECK(editor.Line(0) == L"abc");
    CHECK(editor.View().GetPosition() == Position{1, 0});
    CHECK_FALSE(editor.View().CanUndo());
}

TEST_CASE("DeleteBlock_WhenTheSelectionIsNotPutInUndo_UndoRestoresTheTextWithoutTheSelection")
{
    TestEditor editor("abcd");
    Select(editor, EBlockMode::Stream, Position{1, 0}, Position{3, 0});
    editor.View().DeleteBlock(false);

    editor.View().Undo();

    CHECK(editor.Line(0) == L"abcd");
    CHECK(editor.View().IsSelectionEmpty());
    CHECK(editor.View().GetPosition() == Position{3, 0});
}

TEST_CASE("DeleteBlock_WhenAColumnBlockIsDeleted_RemovesItsColumnsFromEachLineAndKeepsANoWidthSelection")
{
    TestEditor editor("abcd\r\nefgh");
    Select(editor, EBlockMode::Column, Position{1, 0}, Position{3, 1});

    editor.View().DeleteBlock();

    CHECK(editor.Line(0) == L"ad");
    CHECK(editor.Line(1) == L"eh");
    CHECK(editor.View().GetPosition() == Position{1, 1});
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{1, 1});
}

TEST_CASE("DeleteBlock_WhenColBlockEditModeIsOff_ClearsTheColumnSelection")
{
    TestEditor editor("abcd\r\nefgh");
    editor.Global().SetColBlockEditMode(false);
    Select(editor, EBlockMode::Column, Position{1, 0}, Position{3, 1});

    editor.View().DeleteBlock();

    CHECK(editor.Line(0) == L"ad");
    CHECK(editor.View().IsSelectionEmpty());
}

TEST_CASE("DeleteBlock_WhenColBlockDeleteSpaceAfterMoveIsOff_LeavesBlanksInPlaceOfTheColumns")
{
    TestEditor editor("abcd\r\nefgh");
    editor.Global().SetColBlockDeleteSpaceAfterMove(false);
    Select(editor, EBlockMode::Column, Position{1, 0}, Position{3, 1});

    editor.View().DeleteBlock();

    CHECK(editor.Line(0) == L"a  d");
    CHECK(editor.Line(1) == L"e  h");
}

TEST_CASE("DeleteBlock_WhenAColumnBlockCutsATab_ReplacesTheTabBySpacesFirst")
{
    TestEditor editor("a\tbc\r\nabcdefg");
    KeepTabs(editor, wideTabs);
    Select(editor, EBlockMode::Column, Position{2, 0}, Position{5, 1});

    editor.View().DeleteBlock();

    CHECK(editor.Line(0) == L"a c");
    CHECK(editor.Line(1) == L"abfg");
}

TEST_CASE("DeleteBlock_WhenAColumnBlockGoesBelowTheText_StopsAtTheLastLine")
{
    TestEditor editor("abcd");
    editor.View().SetBlockMode(EBlockMode::Column);
    editor.View().SetSelection(Square{Position{1, 0}, Position{3, 2}});

    editor.View().DeleteBlock();

    CHECK(editor.View().GetLineCount() == 1);
    CHECK(editor.Line(0) == L"ad");
}

TEST_CASE("DeleteBlock_WhenAColumnSelectionStartsBelowTheTextInColBlockEditMode_KeepsTheSelection")
{
    TestEditor editor("abc");
    editor.View().SetBlockMode(EBlockMode::Column);
    editor.View().SetSelection(Square{Position{1, 1}, Position{2, 2}});

    editor.View().DeleteBlock();

    CHECK(editor.Line(0) == L"abc");
    CHECK(SelectionOf(editor).start == Position{1, 1});
    CHECK(SelectionOf(editor).end == Position{2, 2});
}

TEST_CASE("DeleteBlock_ThenUndo_RestoresTheColumnsAndTheColumnSelection")
{
    TestEditor editor("abcd\r\nefgh");
    Select(editor, EBlockMode::Column, Position{1, 0}, Position{3, 1});
    editor.View().DeleteBlock();

    editor.View().Undo();

    CHECK(editor.Line(0) == L"abcd");
    CHECK(editor.Line(1) == L"efgh");
    CHECK(editor.View().GetBlockMode() == EBlockMode::Column);
    CHECK(SelectionOf(editor).start == Position{1, 0});
    CHECK(SelectionOf(editor).end == Position{3, 1});
}
