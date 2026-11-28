// EditContext, OEContext_4.cpp: the conversions between the character indexes of a line and its screen
// columns, a tab taking the columns up to the next tab stop.
#include "OpenEditor/BlockMode.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"
#include "TestEditor.h"

#include <doctest/doctest.h>

#include <string>

namespace {

constexpr int wideTabs = 4;

std::wstring BlockOf(TestEditor& editor, OpenEditor::EBlockMode mode, OpenEditor::Square square)
{
    editor.View().SetBlockMode(mode);
    editor.View().SetSelection(square);
    std::wstring block;
    editor.View().GetBlock(block);
    return block;
}

} // namespace

TEST_CASE("InxToPos_WhenTheLineStartsWithATab_CountsTheTabUpToTheNextStop")
{
    TestEditor editor("\tab");
    editor.FileSettings().SetTabSpacing(wideTabs);

    CHECK(editor.View().InxToPos(0, 0) == 0);
    CHECK(editor.View().InxToPos(0, 1) == 4);
    CHECK(editor.View().InxToPos(0, 3) == 6);
}

TEST_CASE("InxToPos_WhenTheIndexIsPastTheEndOfTheLine_CountsOneColumnPerIndex")
{
    TestEditor editor("\tab");
    editor.FileSettings().SetTabSpacing(wideTabs);

    CHECK(editor.View().InxToPos(0, 5) == 8);
}

TEST_CASE("InxToPos_WhenTheLineIsPastTheEnd_ReturnsTheIndex")
{
    TestEditor editor("\tab");
    editor.FileSettings().SetTabSpacing(wideTabs);

    CHECK(editor.View().InxToPos(3, 5) == 5);
}

TEST_CASE("PosToInx_WhenTheColumnIsInsideATab_ReturnsTheIndexAfterTheTab")
{
    TestEditor editor("a\tb");
    editor.FileSettings().SetTabSpacing(wideTabs);

    CHECK(editor.View().PosToInx(0, 1) == 1);
    CHECK(editor.View().PosToInx(0, 2) == 2);
    CHECK(editor.View().PosToInx(0, 3) == 2);
    CHECK(editor.View().PosToInx(0, 4) == 2);
}

TEST_CASE("PosToInx_WhenTheColumnIsPastTheEndOfTheLine_StopsAtTheEndUnlessVirtualSpaceIsAsked")
{
    TestEditor editor("a\tb");
    editor.FileSettings().SetTabSpacing(wideTabs);

    CHECK(editor.View().PosToInx(0, 9) == 3);
    CHECK(editor.View().PosToInx(0, 9, true) == 7);
}

TEST_CASE("PosToInx_WhenTheLineIsPastTheEnd_ReturnsTheColumn")
{
    TestEditor editor("a\tb");

    CHECK(editor.View().PosToInx(1, 9) == 9);
}

TEST_CASE("AdjustPosition_WhenTheColumnIsInsideATab_MovesBackToTheStartOfTheTab")
{
    TestEditor editor("a\tb");
    editor.FileSettings().SetTabSpacing(wideTabs);
    OpenEditor::Position position{3, 0};

    editor.View().AdjustPosition(position);

    CHECK(position == OpenEditor::Position{1, 0});
}

TEST_CASE("AdjustPosition_WhenForced_KeepsAColumnInsideATab")
{
    TestEditor editor("a\tb");
    editor.FileSettings().SetTabSpacing(wideTabs);
    OpenEditor::Position position{3, 0};

    editor.View().AdjustPosition(position, true);

    CHECK(position == OpenEditor::Position{3, 0});
}

TEST_CASE("AdjustPosition_WhenTheLineIsPastTheEnd_KeepsTheColumn")
{
    TestEditor editor("a\tb");
    editor.FileSettings().SetTabSpacing(wideTabs);
    editor.Global().SetCursorBeyondEOF(true);
    editor.Global().SetCursorBeyondEOL(true);
    OpenEditor::Position position{3, 4};

    editor.View().AdjustPosition(position);

    CHECK(position == OpenEditor::Position{3, 4});
}

TEST_CASE("GoToRight_WhenTheCursorIsBeforeATab_JumpsToTheNextTabStop")
{
    TestEditor editor("a\tb");
    editor.FileSettings().SetTabSpacing(wideTabs);
    REQUIRE(editor.View().MoveTo(OpenEditor::Position{1, 0}));

    CHECK(editor.View().GoToRight());

    CHECK(editor.View().GetPosition() == OpenEditor::Position{4, 0});
}

TEST_CASE("GetBlock_WhenAColumnBlockCutsATab_TakesTheColumnsAsSpaces")
{
    TestEditor editor("a\tbc\r\nabcdefg");
    editor.FileSettings().SetTabSpacing(wideTabs);

    const std::wstring block =
        BlockOf(editor, OpenEditor::EBlockMode::Column,
                OpenEditor::Square{OpenEditor::Position{2, 0}, OpenEditor::Position{5, 1}});

    CHECK(block == L"  b\r\ncde");
}

TEST_CASE("GetBlock_WhenAColumnBlockGoesPastTheEndOfALine_FillsItWithSpaces")
{
    TestEditor editor("ab\r\nabcdefg");

    const std::wstring block =
        BlockOf(editor, OpenEditor::EBlockMode::Column,
                OpenEditor::Square{OpenEditor::Position{1, 0}, OpenEditor::Position{4, 1}});

    CHECK(block == L"b  \r\nbcd");
}

TEST_CASE("GetBlock_WhenAStreamBlockStartsAfterATab_KeepsTheTabsOfTheLinesItTakesWhole")
{
    TestEditor editor("\tab\r\n\tcd\r\n\tef");
    editor.FileSettings().SetTabSpacing(wideTabs);

    const std::wstring block =
        BlockOf(editor, OpenEditor::EBlockMode::Stream,
                OpenEditor::Square{OpenEditor::Position{5, 0}, OpenEditor::Position{5, 2}});

    CHECK(block == L"b\r\n\tcd\r\n\te");
}
