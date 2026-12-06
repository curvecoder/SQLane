#include "Text/MarkdownTableWriter.h"

#include <doctest/doctest.h>

#include <sstream>
#include <string>
#include <vector>

namespace {

std::vector<Text::MarkdownColumn> NameAndCount()
{
    return {{"NAME", Text::MarkdownAlignment::Left}, {"COUNT", Text::MarkdownAlignment::Right}};
}

// The whole table a writer over `columns` produces for `rows`, header included.
std::string Table(const std::vector<Text::MarkdownColumn>& columns,
                  const std::vector<std::vector<std::string>>& rows)
{
    std::ostringstream out;
    Text::MarkdownTableWriter writer(out, columns);
    writer.WriteHeader();
    for (const auto& row : rows) {
        writer.WriteRow(row);
    }
    return out.str();
}

std::string MarkdownRow(const std::vector<std::string>& markdownCells)
{
    std::ostringstream out;
    Text::MarkdownTableWriter writer(out, NameAndCount());
    writer.WriteMarkdownRow(markdownCells);
    return out.str();
}

} // namespace

TEST_CASE("EscapeMarkdownCell_WhenTextHasNoSpecialCharacter_ReturnsItUnchanged")
{
    CHECK(Text::EscapeMarkdownCell("SCOTT *emp* _x_ <b>") == "SCOTT *emp* _x_ <b>");
}

TEST_CASE("EscapeMarkdownCell_WhenTextHasPipe_EscapesItWithBackslash")
{
    CHECK(Text::EscapeMarkdownCell("a|b||c") == "a\\|b\\|\\|c");
}

TEST_CASE("EscapeMarkdownCell_WhenTextHasBackslash_DoublesIt")
{
    CHECK(Text::EscapeMarkdownCell("C:\\temp\\") == "C:\\\\temp\\\\");
}

TEST_CASE("EscapeMarkdownCell_WhenBackslashPrecedesPipe_KeepsThePipeInsideTheCell")
{
    CHECK(Text::EscapeMarkdownCell("x\\|y") == "x\\\\\\|y");
}

TEST_CASE("EscapeMarkdownCell_WhenTextHasLineBreaks_ReplacesEachWithBr")
{
    CHECK(Text::EscapeMarkdownCell("a\r\nb\nc\rd") == "a<br>b<br>c<br>d");
}

TEST_CASE("EscapeMarkdownCell_WhenTextEndsWithCrLf_WritesOneBr")
{
    CHECK(Text::EscapeMarkdownCell("line\r\n") == "line<br>");
}

TEST_CASE("EscapeMarkdownCell_WhenTextIsEmpty_ReturnsEmpty")
{
    CHECK(Text::EscapeMarkdownCell("").empty());
}

TEST_CASE("EscapeMarkdownCell_WhenTextIsUtf8_KeepsItsBytes")
{
    CHECK(Text::EscapeMarkdownCell("\xC3\xA9t\xC3\xA9 | \xE2\x82\xAC") ==
          "\xC3\xA9t\xC3\xA9 \\| \xE2\x82\xAC");
}

TEST_CASE("WriteHeader_WhenColumnsAreLeftAndRight_WritesHeaderAndAlignedDelimiterRows")
{
    CHECK(Table(NameAndCount(), {}) == "| NAME | COUNT |\n| --- | ---: |\n");
}

TEST_CASE("WriteHeader_WhenTableHasNoColumn_WritesNothing")
{
    CHECK(Table({}, {{"ignored"}}).empty());
}

TEST_CASE("WriteHeader_WhenHeaderHasPipe_EscapesIt")
{
    CHECK(Table({{"A|B", Text::MarkdownAlignment::Left}}, {}) == "| A\\|B |\n| --- |\n");
}

TEST_CASE("WriteRow_WhenRowMatchesColumns_WritesOneLinePerRow")
{
    CHECK(Table(NameAndCount(), {{"KING", "1"}, {"BLAKE", "2"}}) ==
          "| NAME | COUNT |\n| --- | ---: |\n| KING | 1 |\n| BLAKE | 2 |\n");
}

TEST_CASE("WriteRow_WhenCellIsEmpty_WritesAnEmptyCell")
{
    CHECK(Table(NameAndCount(), {{"", "3"}}) == "| NAME | COUNT |\n| --- | ---: |\n|  | 3 |\n");
}

TEST_CASE("WriteRow_WhenCellsNeedEscaping_EscapesThem")
{
    CHECK(Table(NameAndCount(), {{"a|b\nc", "4"}}) ==
          "| NAME | COUNT |\n| --- | ---: |\n| a\\|b<br>c | 4 |\n");
}

TEST_CASE("WriteRow_WhenRowIsShort_PadsWithEmptyCells")
{
    CHECK(Table(NameAndCount(), {{"KING"}}) == "| NAME | COUNT |\n| --- | ---: |\n| KING |  |\n");
}

TEST_CASE("WriteRow_WhenRowIsLong_DropsTheExtraCells")
{
    CHECK(Table(NameAndCount(), {{"KING", "1", "extra"}}) ==
          "| NAME | COUNT |\n| --- | ---: |\n| KING | 1 |\n");
}

TEST_CASE("WriteMarkdownRow_WhenCellIsMarkdown_WritesItUnescaped")
{
    CHECK(MarkdownRow({"&nbsp;&nbsp;SORT", "a\\|b"}) == "| &nbsp;&nbsp;SORT | a\\|b |\n");
}

TEST_CASE("WriteMarkdownRow_WhenTableHasNoColumn_WritesNothing")
{
    std::ostringstream out;
    Text::MarkdownTableWriter writer(out, {});
    writer.WriteMarkdownRow({"cell"});
    CHECK(out.str().empty());
}
