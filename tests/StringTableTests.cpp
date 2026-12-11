#include "Containers/NVector.h"
#include "OpenGrid/CalcLines.h"
#include "OpenGrid/StringTable.h"

#include <doctest/doctest.h>

#include <climits>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

// A formatted table holding `rows`, one string per column.
class FilledTable {
public:
    FilledTable(int columns, const std::vector<std::vector<std::string>>& rows)
    {
        m_table.Format(columns);
        for (const std::vector<std::string>& texts : rows) {
            const int row = m_table.Append();
            int col = 0;
            for (const std::string& text : texts) {
                m_table.SetString(row, col, text);
                ++col;
            }
        }
    }

    StringTable& Table() { return m_table; }
    [[nodiscard]] const StringTable& Table() const { return m_table; }

    // Every row of `col`, joined by '|'.
    [[nodiscard]] std::string Column(int col) const
    {
        std::string joined;
        for (int row = 0; row < m_table.GetRowCount(); ++row) {
            joined += (0 == row ? "" : "|") + m_table.GetString(row, col);
        }
        return joined;
    }

    [[nodiscard]] std::string ColumnWidths(OG2::IndexSpan rows) const
    {
        Containers::nvector<std::size_t> widths("widths");
        m_table.GetMaxColumnWidthByFirstLine(widths, rows);
        return Joined(widths);
    }

    [[nodiscard]] std::string RowWidths(OG2::IndexSpan columns) const
    {
        Containers::nvector<std::size_t> widths("widths");
        m_table.GetMaxRowWidthByFirstLine(widths, columns);
        return Joined(widths);
    }

private:
    static std::string Joined(const Containers::nvector<std::size_t>& widths)
    {
        std::string joined;
        for (const std::size_t width : widths) {
            joined += std::to_string(width) + ";";
        }
        return joined;
    }

    StringTable m_table;
};

// The table the ValueTable layout metrics are measured on, so the two tables can be compared:
//   row 0: "ab"        "x\ny\n"
//   row 1: "abcd\nef"  ""
//   row 2: "a"         "1\n2\n3"
FilledTable MeasuredTable()
{
    return FilledTable(2, {{"ab", "x\ny\n"}, {"abcd\nef", ""}, {"a", "1\n2\n3"}});
}

} // namespace

TEST_CASE("calc_lines_WhenLimitIsOneOrLess_ReturnsOne")
{
    CHECK(calc_lines("a\nb\nc", 1) == 1);
    CHECK(calc_lines("a\nb\nc", 0) == 1);
    CHECK(calc_lines("a\nb\nc", -3) == 1);
}

TEST_CASE("calc_lines_WhenTextHasNewlines_CountsOneLineMoreThanNewlinesUpToTheLimit")
{
    CHECK(calc_lines("", 10) == 1);
    CHECK(calc_lines("abc", 10) == 1);
    CHECK(calc_lines("a\nb", 10) == 2);
    CHECK(calc_lines("a\nb\nc", 10) == 3);
    CHECK(calc_lines("1\n2\n3\n4", 3) == 3);
}

TEST_CASE("calc_lines_WhenTextEndsWithANewlineOrACarriageReturn_DoesNotOpenALineForIt")
{
    CHECK(calc_lines("a\n", 10) == 1);
    CHECK(calc_lines("a\r\n", 10) == 1);
    CHECK(calc_lines("a\nb\n", 10) == 2);
    CHECK(calc_lines("a\nb\n\r", 10) == 2);
    CHECK(calc_lines("a\r", 10) == 1);
}

TEST_CASE("calc_lines_WhenACarriageReturnEndsTheTextWithoutFollowingANewline_KeepsTheLastLine")
{
    CHECK(calc_lines("a\nb\r", 10) == 2);
    CHECK(calc_lines("a\nb\r\r", 10) == 2);
}

TEST_CASE("StringTable_WhenJustConstructed_IsEmpty")
{
    const StringTable table;

    CHECK(table.IsEmpty());
    CHECK(table.GetRowCount() == 0);
    CHECK(table.GetColumnCount() == 0);
}

TEST_CASE("Format_WhenTableHoldsRows_SetsTheColumnsAndDropsTheRows")
{
    FilledTable filled(1, {{"a"}, {"b"}});

    filled.Table().Format(3);

    CHECK(filled.Table().GetColumnCount() == 3);
    CHECK(filled.Table().GetRowCount() == 0);
    CHECK_FALSE(filled.Table().IsEmpty());
}

TEST_CASE("Append_WhenTableIsFormatted_AddsARowOfEmptyStringsWithoutImage")
{
    StringTable table;
    table.Format(2);

    CHECK(table.Append() == 0);
    CHECK(table.Append() == 1);

    CHECK(table.GetRowCount() == 2);
    CHECK(table.GetString(1, 1).empty());
    CHECK(table.GetImageIndex(1) == -1);
}

TEST_CASE("SetString_WhenCellIsInsideTheTable_ReadsBackTheText")
{
    FilledTable filled(2, {{"a", "b"}});

    filled.Table().SetString(0, 1, "changed");
    filled.Table().GetString(0, 0) += "+";

    CHECK(filled.Table().GetString(0, 1) == "changed");
    CHECK(filled.Table().GetString(0, 0) == "a+");
}

TEST_CASE("GetString_WhenCellIsOutsideTheTable_ThrowsOutOfRange")
{
    const FilledTable filled(2, {{"a", "b"}});

    CHECK_THROWS_AS(static_cast<void>(filled.Table().GetString(1, 0)), std::out_of_range);
    CHECK_THROWS_AS(static_cast<void>(filled.Table().GetString(0, 2)), std::out_of_range);
    CHECK_THROWS_AS(static_cast<void>(filled.Table().GetString(-1, 0)), std::out_of_range);
}

TEST_CASE("Insert_WhenRowIsInsideTheTableOrJustPastIt_InsertsARowOfEmptyStrings")
{
    FilledTable filled(2, {{"a", "1"}, {"b", "2"}});

    filled.Table().Insert(1);
    filled.Table().Insert(3);

    CHECK(filled.Column(0) == "a||b|");
    CHECK(filled.Table().GetString(3, 1).empty());
    CHECK(filled.Table().GetImageIndex(1) == -1);
}

TEST_CASE("Insert_WhenRowIsOutsideTheTable_ChangesNothing")
{
    FilledTable filled(1, {{"a"}, {"b"}});

    filled.Table().Insert(-1);
    filled.Table().Insert(3);

    CHECK(filled.Column(0) == "a|b");
}

TEST_CASE("Delete_WhenRowIsInsideTheTable_RemovesIt")
{
    FilledTable filled(1, {{"a"}, {"b"}, {"c"}});
    filled.Table().SetImageIndex(2, 7);

    filled.Table().Delete(1);

    CHECK(filled.Column(0) == "a|c");
    CHECK(filled.Table().GetImageIndex(1) == 7);
}

TEST_CASE("Delete_WhenRowIsOutsideTheTable_ChangesNothing")
{
    FilledTable filled(1, {{"a"}});

    filled.Table().Delete(-1);
    filled.Table().Delete(1);

    CHECK(filled.Column(0) == "a");
}

TEST_CASE("DeleteAll_WhenTableHoldsRows_DropsThemAndKeepsTheColumns")
{
    FilledTable filled(2, {{"a", "b"}});

    filled.Table().DeleteAll();

    CHECK(filled.Table().GetRowCount() == 0);
    CHECK(filled.Table().GetColumnCount() == 2);
}

TEST_CASE("Clear_WhenTableHoldsRows_DropsThemAndKeepsTheColumns")
{
    FilledTable filled(2, {{"a", "b"}});

    filled.Table().Clear();

    CHECK(filled.Table().GetRowCount() == 0);
    CHECK(filled.Table().GetColumnCount() == 2);
}

TEST_CASE("ReserveMore_WhenRowsAreAsked_AddsNoRow")
{
    FilledTable filled(1, {{"a"}});

    StringTable::ReserveMore(10);

    CHECK(filled.Table().GetRowCount() == 1);
}

TEST_CASE("SetImageIndex_WhenRowIsInsideTheTable_ReadsBackTheImage")
{
    FilledTable filled(1, {{"a"}, {"b"}});

    filled.Table().SetImageIndex(1, 4);

    CHECK(filled.Table().GetImageIndex(0) == -1);
    CHECK(filled.Table().GetImageIndex(1) == 4);
}

TEST_CASE("GetImageIndex_WhenRowIsOutsideTheTable_ThrowsOutOfRange")
{
    FilledTable filled(1, {{"a"}});

    CHECK_THROWS_AS(static_cast<void>(filled.Table().GetImageIndex(1)), std::out_of_range);
    CHECK_THROWS_AS(filled.Table().SetImageIndex(-1, 3), std::out_of_range);
}

TEST_CASE("GetMaxColumnWidthByFirstLine_WhenRowsAreGiven_MeasuresTheirFirstLinesAsValueTableDoes")
{
    const FilledTable measured = MeasuredTable();

    CHECK(measured.ColumnWidths({0, INT_MAX}) == "4;1;");
    CHECK(measured.ColumnWidths({-5, 0}) == "2;1;");
    CHECK(measured.ColumnWidths({2, 2}) == "1;1;");
    CHECK(measured.ColumnWidths({3, 1}) == "0;0;");
}

TEST_CASE("GetMaxRowWidthByFirstLine_WhenColumnsAreGiven_MeasuresTheWholeCellAsValueTableDoes")
{
    const FilledTable measured = MeasuredTable();

    CHECK(measured.RowWidths({0, INT_MAX}) == "4;7;5;");
    CHECK(measured.RowWidths({-1, 0}) == "2;7;1;");
    CHECK(measured.RowWidths({1, 1}) == "4;0;5;");
}

TEST_CASE("GetMaxRowWidthByFirstLine_WhenTableHasNoColumn_ReturnsAZeroPerRow")
{
    StringTable table;
    table.Format(0);
    table.Append();
    Containers::nvector<std::size_t> widths("widths");

    table.GetMaxRowWidthByFirstLine(widths, {0, INT_MAX});

    REQUIRE(widths.size() == 1);
    CHECK(widths.at(0) == 0);
}

TEST_CASE("GetMaxLinesInColumn_WhenCellsSpanSeveralLines_ReturnsTheMostUpToTheLimit")
{
    const FilledTable measured = MeasuredTable();

    CHECK(measured.Table().GetMaxLinesInColumn(0, {10}) == 2);
    CHECK(measured.Table().GetMaxLinesInColumn(1, {10}) == 3);
    CHECK(measured.Table().GetMaxLinesInColumn(1, {2}) == 2);
    CHECK(measured.Table().GetMaxLinesInColumn(1, {1}) == 1);
}

TEST_CASE("GetMaxLinesInRow_WhenCellsSpanSeveralLines_ReturnsTheMostUpToTheLimit")
{
    const FilledTable measured = MeasuredTable();

    CHECK(measured.Table().GetMaxLinesInRow(0, {10}) == 2);
    CHECK(measured.Table().GetMaxLinesInRow(1, {10}) == 2);
    CHECK(measured.Table().GetMaxLinesInRow(2, {10}) == 3);
    CHECK(measured.Table().GetMaxLinesInRow(2, {2}) == 2);
}

TEST_CASE("GetMaxLinesInColumn_WhenColumnIsOutsideTheTable_ThrowsOutOfRangeUnlessThereIsNoRow")
{
    const FilledTable measured = MeasuredTable();
    StringTable empty;
    empty.Format(1);

    CHECK_THROWS_AS(static_cast<void>(measured.Table().GetMaxLinesInColumn(2, {10})), std::out_of_range);
    CHECK_THROWS_AS(static_cast<void>(measured.Table().GetMaxLinesInRow(3, {10})), std::out_of_range);
    CHECK(empty.GetMaxLinesInColumn(5, {10}) == 1);
}
