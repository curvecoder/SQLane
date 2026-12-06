#include "SQLWorksheet/ExplainPlanMarkdown.h"
#include "Text/MarkdownTableWriter.h"

#include <doctest/doctest.h>

#include <sstream>
#include <string>
#include <vector>

namespace {

std::vector<Text::MarkdownColumn> OperationAndCost()
{
    return {{"operation", Text::MarkdownAlignment::Left}, {"cost", Text::MarkdownAlignment::Right}};
}

// One step, its parent the step before it; the root, id 0, has none.
struct StepSpec {
    long long id = 0;
    int depth = 0;
    std::string operation;
    std::string cost;
};

ExplainPlanMarkdown::PlanStep Step(const StepSpec& spec)
{
    ExplainPlanMarkdown::PlanStep step;
    step.id = spec.id;
    step.depth = spec.depth;
    step.operation = spec.operation;
    step.details = {spec.cost};
    if (spec.id > 0) {
        step.parentId = spec.id - 1;
    }
    return step;
}

std::string Plan(const std::vector<ExplainPlanMarkdown::PlanStep>& steps)
{
    std::ostringstream out;
    ExplainPlanMarkdown::Write(out, OperationAndCost(), steps);
    return out.str();
}

std::string HeaderLines()
{
    return "| id | parent_id | operation | cost |\n| ---: | ---: | --- | ---: |\n";
}

} // namespace

TEST_CASE("IndentedOperation_WhenDepthIsZero_ReturnsTheOperation")
{
    CHECK(ExplainPlanMarkdown::IndentedOperation(0, "SELECT STATEMENT") == "SELECT STATEMENT");
}

TEST_CASE("IndentedOperation_WhenDepthIsTwo_PrefixesFourNonBreakingSpaces")
{
    CHECK(ExplainPlanMarkdown::IndentedOperation(2, "INDEX [unique scan]") ==
          "&nbsp;&nbsp;&nbsp;&nbsp;INDEX [unique scan]");
}

TEST_CASE("IndentedOperation_WhenDepthIsNegative_IndentsNothing")
{
    CHECK(ExplainPlanMarkdown::IndentedOperation(-1, "SORT") == "SORT");
}

TEST_CASE("IndentedOperation_WhenOperationHasPipe_EscapesIt")
{
    CHECK(ExplainPlanMarkdown::IndentedOperation(1, "A|B") == "&nbsp;&nbsp;A\\|B");
}

TEST_CASE("Write_WhenPlanIsEmpty_WritesTheHeaderOnly")
{
    CHECK(Plan({}) == HeaderLines());
}

TEST_CASE("Write_WhenPlanHasATree_WritesIdParentAndIndentedOperation")
{
    CHECK(Plan({Step({0, 0, "SELECT STATEMENT", "3"}), Step({1, 1, "TABLE ACCESS [full]", "3"})}) ==
          HeaderLines() + "| 0 |  | SELECT STATEMENT | 3 |\n" +
              "| 1 | 0 | &nbsp;&nbsp;TABLE ACCESS [full] | 3 |\n");
}

TEST_CASE("Write_WhenDetailNeedsEscaping_EscapesIt")
{
    CHECK(Plan({Step({0, 0, "FILTER", "\"A\"|1\n"})}) ==
          HeaderLines() + "| 0 |  | FILTER | \"A\"\\|1<br> |\n");
}

TEST_CASE("Write_WhenStepHasFewerDetailsThanColumns_PadsTheRow")
{
    ExplainPlanMarkdown::PlanStep step = Step({0, 0, "SELECT STATEMENT", ""});
    step.details.clear();
    CHECK(Plan({step}) == HeaderLines() + "| 0 |  | SELECT STATEMENT |  |\n");
}

TEST_CASE("Write_WhenColumnsAreEmpty_WritesIdAndParentOnly")
{
    std::ostringstream out;
    ExplainPlanMarkdown::Write(out, {}, {Step({0, 0, "SELECT STATEMENT", "1"})});
    CHECK(out.str() == "| id | parent_id |\n| ---: | ---: |\n| 0 |  |\n");
}
