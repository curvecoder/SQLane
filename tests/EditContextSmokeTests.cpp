// The editor assembled as COEDocument assembles it (settings, storage, language support, a view), built from
// the legacy sources of the sqltools_editor library: a check that the foundation holds before EditContext
// goes strict, file by file.
#include "ExceptionHandlingStandIn.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/Position.h"
#include "TestEditor.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

TEST_CASE("SetText_WhenTextHasThreeLines_ShowsEachLineToTheView")
{
    TestEditor editor("select *\r\nfrom dual\r\nwhere 1 = 1");

    CHECK(editor.View().GetLineCount() == 3);
    CHECK(editor.Line(0) == L"select *");
    CHECK(editor.Line(1) == L"from dual");
    CHECK(editor.Line(2) == L"where 1 = 1");
}

TEST_CASE("GoToDown_WhenCursorIsOnTheFirstLine_MovesToTheSameColumnOfTheNextLine")
{
    TestEditor editor("select *\r\nfrom dual");
    REQUIRE(editor.View().MoveTo(OpenEditor::Position{3, 0}));

    CHECK(editor.View().GoToDown());

    CHECK(editor.View().GetPosition() == OpenEditor::Position{3, 1});
}

TEST_CASE("GoToEnd_WhenCursorIsAtTheStartOfALine_MovesAfterItsLastCharacter")
{
    TestEditor editor("select *\r\nfrom dual");

    CHECK(editor.View().GoToEnd());

    CHECK(editor.View().GetPosition() == OpenEditor::Position{8, 0});
}

TEST_CASE("Sort_WhenNothingIsSelected_SortsEveryLineAndReportsThroughTheView")
{
    TestEditor editor("charlie\r\nalpha\r\nbravo");
    OpenEditor::SortCtx order;
    order.mKeyStartColumn = 1;

    editor.View().Sort(order);

    CHECK(editor.Line(0) == L"alpha");
    CHECK(editor.Line(1) == L"bravo");
    CHECK(editor.Line(2) == L"charlie");
    CHECK(editor.View().Statuses() ==
          std::vector<std::string>{"Sorting...", "Moving...", "3 line(s) sorted."});
    CHECK(compat::HandledExceptionCount() == 0);
}

TEST_CASE("FindMatch_WhenTheBracketIsClosed_ReportsTheMatchWithoutBeeping")
{
    TestEditor editor("select (1) from dual");
    REQUIRE(editor.View().MoveTo(OpenEditor::Position{7, 0}));

    editor.View().FindMatch();

    CHECK(editor.View().BeepCount() == 0);
    CHECK(editor.View().Statuses() == std::vector<std::string>{"Match found."});
    CHECK(editor.View().GetPosition() == OpenEditor::Position{9, 0}); // on the closing bracket
}

TEST_CASE("FindMatch_WhenTheBracketIsClosedByAnotherKind_BeepsAndReportsABrokenMatch")
{
    TestEditor editor("select (1] from dual");
    REQUIRE(editor.View().MoveTo(OpenEditor::Position{7, 0}));

    editor.View().FindMatch();

    CHECK(editor.View().BeepCount() == 1);
    CHECK(editor.View().Statuses() == std::vector<std::string>{"Match brocken."});
}

TEST_CASE("FindMatch_WhenTheBackgroundParseHasFinished_GoesFromBeginToItsEnd")
{
    TestEditor editor("begin\r\n  null;\r\nend;");
    REQUIRE(editor.WaitForParse());

    editor.View().FindMatch();

    CHECK(editor.View().Statuses() == std::vector<std::string>{"Match found."});
    CHECK(editor.View().GetPosition() ==
          OpenEditor::Position{3, 2}); // on the semicolon that closes the block
}
