#include "Containers/NVector.h"
#include "OpenGrid/CalcLines.h"
#include "OpenGrid/ValueTable.h"
#include "SqlValues/SqlArena.h"
#include "SqlValues/SqlFormat.h"
#include "SqlValues/SqlValue.h"
#include "ValueTableFixture.h"

#include <doctest/doctest.h>

#include <climits>
#include <cstddef>
#include <string>

namespace {

using OG2::ValueTable;
using SqlValues::FractionalPrecision;
using SqlValues::SqlValueKind;
using ValueTableFixture::Null;
using ValueTableFixture::Offset;
using ValueTableFixture::SmallTable;

// 2024-03-05 14:07:09.123456789.
SqlValues::SqlTimestamp SampleTimestamp()
{
    SqlValues::SqlTimestamp timestamp{};
    timestamp.year = 2024;
    timestamp.month = 3;
    timestamp.day = 5;
    timestamp.hour = 14;
    timestamp.minute = 7;
    timestamp.second = 9;
    timestamp.fsec = 123456789;
    return timestamp;
}

// A result set of two TIMESTAMP columns holding the same value, drawn lazily through "SSXFF".
class TwoTimestampColumns {
public:
    TwoTimestampColumns()
    {
        m_table.Format(2);
        m_table.Format().SetTimestampFormat("SSXFF");
        m_table.SetLazyRender(true);
    }

    ValueTable& Table() { return m_table; }

    void AppendSample()
    {
        const int row = m_table.Append();
        const SqlValues::SqlArena::CellOffset offset =
            SqlValues::SqlValue::StorePod(m_table.Arena(), SqlValueKind::Timestamp, SampleTimestamp());
        REQUIRE(offset != SqlValues::SqlArena::NullOffset);
        m_table.SetCell(row, 0, offset);
        m_table.SetCell(row, 1, offset);
    }

    [[nodiscard]] std::string Text(int col) const
    {
        std::string text;
        m_table.GetText(0, col, text);
        return text;
    }

private:
    ValueTable m_table;
};

// The four layout metrics read display text only, so one table of parked text serves them all:
//   row 0: "ab"        "x\ny\n"
//   row 1: "abcd\nef"  ""
//   row 2: "a"         "1\n2\n3"
class MeasuredTable : public SmallTable {
public:
    MeasuredTable() : SmallTable(2)
    {
        AppendRow({"ab", "x\ny\n"});
        AppendRow({"abcd\nef", ""});
        AppendRow({"a", "1\n2\n3"});
    }

    [[nodiscard]] std::string ColumnWidths(OG2::IndexSpan rows) const
    {
        Containers::nvector<std::size_t> widths("widths");
        Table().GetMaxColumnWidthByFirstLine(widths, rows);
        return Joined(widths);
    }

    [[nodiscard]] std::string RowWidths(OG2::IndexSpan columns) const
    {
        Containers::nvector<std::size_t> widths("widths");
        Table().GetMaxRowWidthByFirstLine(widths, columns);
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
};

} // namespace

TEST_CASE("GetText_WhenColumnHasAFractionalPrecision_WritesThatManyDigitsForABareFF")
{
    TwoTimestampColumns columns;
    columns.Table().SetColumnPrecision(1, FractionalPrecision(3));
    columns.AppendSample();

    CHECK(columns.Text(0) == "09.123456789");
    CHECK(columns.Text(1) == "09.123");
}

TEST_CASE("SetColumnPrecision_WhenColumnIsOutsideTheTable_ChangesNothing")
{
    TwoTimestampColumns columns;
    columns.Table().SetColumnPrecision(2, FractionalPrecision(3));
    columns.Table().SetColumnPrecision(-1, FractionalPrecision(3));
    columns.AppendSample();

    CHECK(columns.Text(0) == "09.123456789");
    CHECK(columns.Text(1) == "09.123456789");
}

TEST_CASE("Format_WhenANewResultSetStarts_ForgetsTheColumnPrecisions")
{
    TwoTimestampColumns columns;
    columns.Table().SetColumnPrecision(1, FractionalPrecision(0));
    columns.Table().Format(2);
    columns.AppendSample();

    CHECK(columns.Text(1) == "09.123456789");
}

TEST_CASE("ValueTable_WhenJustConstructed_IsEmptyUnsortedAndEager")
{
    const ValueTable table;

    CHECK(table.IsEmpty());
    CHECK(table.GetRowCount() == 0);
    CHECK(table.GetColumnCount() == 0);
    CHECK_FALSE(table.IsSorted());
    CHECK(table.GetSortColumn() == -1);
    CHECK(table.GetSortAscending());
    CHECK_FALSE(table.LazyRender());
    CHECK(table.NullPayload() == Null);
    CHECK_FALSE(table.Arena().IsReserved());
}

TEST_CASE("Format_WhenArenaIsNotReserved_ReservesTheDefaultRegion")
{
    ValueTable table;

    table.Format(3);

    CHECK(table.GetColumnCount() == 3);
    CHECK_FALSE(table.IsEmpty());
    CHECK(table.Arena().Reserved() == ValueTable::DefaultReserve());
}

TEST_CASE("Format_WhenColumnCountIsNegative_FormatsNoColumn")
{
    SmallTable small(2);

    small.Table().Format(-4);

    CHECK(small.Table().GetColumnCount() == 0);
    CHECK(small.Table().IsEmpty());
}

TEST_CASE("Format_WhenTableHoldsRows_DropsThemAndTheirPayloads")
{
    SmallTable small(1);
    small.AppendRow({"kept"});

    small.Table().Format(1);

    CHECK(small.Table().GetRowCount() == 0);
    CHECK(small.Table().Arena().Used() == SqlValues::SqlArena::Align);
}

TEST_CASE("DefaultReserve_WhenAskedOnThisPlatform_IsTwoGigabytesOnX64AndOtherwiseQuarterOfOne")
{
#ifdef _WIN64
    CHECK(ValueTable::DefaultReserve() == (std::size_t{2} << 30U));
#else
    CHECK(ValueTable::DefaultReserve() == (std::size_t{256} << 20U));
#endif
}

TEST_CASE("Reserve_WhenTheRegionIsAlreadyLargeEnough_KeepsItAndItsPayloads")
{
    SmallTable small(1);
    small.AppendRow({"kept"});

    CHECK(small.Table().Reserve(1024));

    CHECK(small.Table().Arena().Reserved() == SmallTable::Reservation);
    CHECK(small.TextAt(0, 0) == "kept");
}

TEST_CASE("Reserve_WhenMoreIsAsked_ReplacesTheRegion")
{
    SmallTable small(1);

    CHECK(small.Table().Reserve(std::size_t{128} << 10U));

    CHECK(small.Table().Arena().Reserved() == (std::size_t{128} << 10U));
}

TEST_CASE("Reserve_WhenMoreIsAskedOfATableHoldingPayloads_RefusesAndKeepsThem")
{
    SmallTable small(1);
    REQUIRE(small.Table().SetNullText("(null)"));
    small.AppendRow({"kept"});
    small.Table().Append();

    CHECK_FALSE(small.Table().Reserve(std::size_t{128} << 10U));

    CHECK(small.Table().Arena().Reserved() == SmallTable::Reservation);
    CHECK(small.TextAt(0, 0) == "kept");
    CHECK(small.Table().IsNullCell(1, 0));
    CHECK(small.Table().SetText(0, 0, "text"));
    CHECK(small.Table().SetNullText("-"));
}

TEST_CASE("Reserve_WhenTheArenaRefusesTheSize_ReturnsFalse")
{
    ValueTable table;

    CHECK_FALSE(table.Reserve(8));
    CHECK_FALSE(table.Arena().IsReserved());
}

TEST_CASE("Append_WhenNoNullMarkerIsSet_AddsARowOfCellsWithoutPayload")
{
    SmallTable small(2);

    CHECK(small.Table().Append() == 0);
    CHECK(small.Table().Append() == 1);

    CHECK(small.Table().GetRowCount() == 2);
    CHECK(small.Table().At(1, 1) == Null);
    CHECK(small.Table().IsNullCell(1, 1));
    CHECK(small.Table().GetImageIndex(1) == -1);
    CHECK(small.TextAt(1, 1).empty());
}

TEST_CASE("Append_WhenANullMarkerIsSet_PointsEveryNewCellAtTheSharedNullPayload")
{
    SmallTable small(2);
    REQUIRE(small.Table().SetNullText("(null)"));

    const int row = small.Table().Append();

    CHECK(small.Table().NullPayload() != Null);
    CHECK(small.Table().At(row, 0) == small.Table().NullPayload());
    CHECK(small.Table().At(row, 1) == small.Table().NullPayload());
    CHECK(small.Table().IsNullCell(row, 0));
    CHECK(small.TextAt(row, 1) == "(null)");
}

TEST_CASE("SetNullText_WhenCalledAgain_ChangesTheMarkerOfEveryNullCell")
{
    SmallTable small(1);
    REQUIRE(small.Table().SetNullText("(null)"));
    small.Table().Append();

    CHECK(small.Table().SetNullText("-"));

    CHECK(small.TextAt(0, 0) == "-");
}

TEST_CASE("SetNullText_WhenArenaIsNotReserved_ReturnsFalse")
{
    ValueTable table;

    CHECK_FALSE(table.SetNullText("(null)"));
    CHECK(table.NullPayload() == Null);
}

TEST_CASE("SetNullText_WhenMarkerIsLongerThanAPayloadCanHold_ReturnsFalse")
{
    SmallTable small(1);

    CHECK_FALSE(small.Table().SetNullText(std::string(SqlValues::SqlValueHeader::MaxLen + 1, 'n')));
}

TEST_CASE("SetNullText_WhenArenaIsExhausted_ReturnsFalseAndKeepsThePreviousMarker")
{
    SmallTable small(1);
    REQUIRE(small.Table().SetNullText("(null)"));
    small.Table().Append();

    CHECK_FALSE(small.Table().SetNullText(std::string(SqlValues::SqlValueHeader::MaxLen, 'n')));

    CHECK(small.TextAt(0, 0) == "(null)");
}

TEST_CASE("Insert_WhenRowIsInsideTheTable_InsertsARowOfNullCellsThere")
{
    SmallTable small(2);
    small.AppendRow({"a", "1"});
    small.AppendRow({"b", "2"});

    small.Table().Insert(1);

    CHECK(small.Column(0) == "a||b");
    CHECK(small.Table().At(1, 1) == Null);
    CHECK(small.Table().GetImageIndex(1) == -1);
}

TEST_CASE("Insert_WhenRowIsJustPastTheLast_AppendsIt")
{
    SmallTable small(1);
    small.AppendRow({"a"});

    small.Table().Insert(1);

    CHECK(small.Column(0) == "a|");
}

TEST_CASE("Insert_WhenRowIsOutsideTheTable_ChangesNothing")
{
    SmallTable small(1);
    small.AppendRow({"a"});

    small.Table().Insert(-1);
    small.Table().Insert(2);

    CHECK(small.Column(0) == "a");
}

TEST_CASE("Delete_WhenRowIsInsideTheTable_RemovesItAndItsImage")
{
    SmallTable small(1);
    small.AppendRow({"a"});
    small.AppendRow({"b"});
    small.AppendRow({"c"});
    small.Table().SetImageIndex(2, 7);

    small.Table().Delete(1);

    CHECK(small.Column(0) == "a|c");
    CHECK(small.Table().GetImageIndex(1) == 7);
}

TEST_CASE("Delete_WhenRowIsOutsideTheTable_ChangesNothing")
{
    SmallTable small(1);
    small.AppendRow({"a"});

    small.Table().Delete(-1);
    small.Table().Delete(1);

    CHECK(small.Column(0) == "a");
}

TEST_CASE("DeleteAll_WhenTableHoldsRows_DropsRowsPayloadsAndTheNullPayload")
{
    SmallTable small(1);
    REQUIRE(small.Table().SetNullText("(null)"));
    small.AppendRow({"a"});

    small.Table().DeleteAll();

    CHECK(small.Table().GetRowCount() == 0);
    CHECK(small.Table().GetColumnCount() == 1);
    CHECK(small.Table().NullPayload() == Null);
    CHECK(small.Table().Arena().Used() == SqlValues::SqlArena::Align);
}

TEST_CASE("Clear_WhenTableHoldsRows_KeepsTheColumnsAndTheReservation")
{
    SmallTable small(2);
    small.AppendRow({"a", "b"});

    small.Table().Clear();

    CHECK(small.Table().GetRowCount() == 0);
    CHECK(small.Table().GetColumnCount() == 2);
    CHECK(small.Table().Arena().IsReserved());
}

TEST_CASE("ReserveMore_WhenRowsAreAsked_GrowsTheCapacityButNotTheRowCount")
{
    SmallTable small(3);
    const std::size_t before = small.Table().BytesAllocated();

    small.Table().ReserveMore(10);

    CHECK(small.Table().GetRowCount() == 0);
    CHECK(small.Table().BytesAllocated() ==
          before + (std::size_t{10} * 3 * sizeof(Offset)) + (10 * sizeof(int)));
}

TEST_CASE("ReserveMore_WhenTableHasNoColumn_ReservesTheImageIndexesOnly")
{
    SmallTable small(0);
    const std::size_t before = small.Table().BytesAllocated();

    small.Table().ReserveMore(10);

    CHECK(small.Table().BytesAllocated() == before + (10 * sizeof(int)));
}

TEST_CASE("ReserveMore_WhenCapacityIsAlreadyThere_ChangesNothing")
{
    SmallTable small(2);
    small.Table().ReserveMore(10);
    const std::size_t before = small.Table().BytesAllocated();

    small.Table().ReserveMore(0);
    small.Table().ReserveMore(-3);
    small.Table().Append();
    small.Table().ReserveMore(5);

    CHECK(small.Table().BytesAllocated() == before);
}

TEST_CASE("BytesAllocated_WhenRowsAreHeld_AddsTheCommittedArenaToWhatTheVectorsHold")
{
    SmallTable small(2);
    small.Table().ReserveMore(4);

    CHECK(small.Table().BytesAllocated() ==
          small.Table().Arena().Committed() + (std::size_t{4} * 2 * sizeof(Offset)) + (4 * sizeof(int)));
}

TEST_CASE("At_WhenCellIsOutsideTheTable_ReturnsNullOffset")
{
    SmallTable small(2);
    small.AppendRow({"a", "b"});

    CHECK(small.Table().At(0, 0) != Null);
    CHECK(small.Table().At(-1, 0) == Null);
    CHECK(small.Table().At(1, 0) == Null);
    CHECK(small.Table().At(0, -1) == Null);
    CHECK(small.Table().At(0, 2) == Null);
}

TEST_CASE("SetCell_WhenCellIsOutsideTheTable_ChangesNothing")
{
    SmallTable small(1);
    small.AppendRow({"a"});
    const Offset stray = small.Store("stray");

    small.Table().SetCell(1, 0, stray);
    small.Table().SetCell(0, 1, stray);

    CHECK(small.Column(0) == "a");
}

TEST_CASE("GetValue_WhenCellHoldsAPayload_ReadsItsKindAndTruncation")
{
    SmallTable small(2);
    const int row = small.Table().Append();
    small.Table().SetCell(row, 0, small.Store("abc"));
    small.Table().SetCell(
        row, 1, SqlValues::SqlValue::StoreText(small.Table().Arena(), "abc", 3, SqlValues::evfTruncated));

    CHECK(small.Table().GetValue(row, 0).Kind() == SqlValueKind::Text);
    CHECK_FALSE(small.Table().IsNullCell(row, 0));
    CHECK_FALSE(small.Table().IsTruncatedCell(row, 0));
    CHECK(small.Table().IsTruncatedCell(row, 1));
}

TEST_CASE("IsNullCell_WhenTextIsEmpty_ReturnsFalse")
{
    SmallTable small(1);
    small.AppendRow({""});

    CHECK_FALSE(small.Table().IsNullCell(0, 0));
}

TEST_CASE("GetText_WhenNothingIsParkedAndRenderingIsEager_ReturnsEmptyText")
{
    SmallTable small(1);
    const int row = small.Table().Append();
    small.Table().SetCell(row, 0, small.Store("abc"));

    CHECK(small.TextAt(row, 0).empty());
}

TEST_CASE("GetText_WhenNothingIsParkedAndRenderingIsLazy_RendersThroughTheFormat")
{
    SmallTable small(1);
    small.Table().SetLazyRender(true);
    const int row = small.Table().Append();
    small.Table().SetCell(row, 0, small.Store("abc"));

    CHECK(small.Table().LazyRender());
    CHECK(small.TextAt(row, 0) == "abc");
}

TEST_CASE("GetText_WhenCellIsOutsideTheTable_ClearsTheOutput")
{
    SmallTable small(1);
    small.Table().SetLazyRender(true);
    std::string text = "stale";

    small.Table().GetText(0, 0, text);

    CHECK(text.empty());
}

TEST_CASE("SetText_WhenCellHasNoPayload_ReturnsFalse")
{
    SmallTable small(1);
    small.Table().Append();

    CHECK_FALSE(small.Table().SetText(0, 0, "abc"));
}

TEST_CASE("SetText_WhenCellIsTheSharedNull_ReturnsFalseAndKeepsTheMarker")
{
    SmallTable small(1);
    REQUIRE(small.Table().SetNullText("(null)"));
    small.Table().Append();

    CHECK_FALSE(small.Table().SetText(0, 0, "abc"));
    CHECK(small.TextAt(0, 0) == "(null)");
}

TEST_CASE("SetText_WhenTextIsAlreadyParked_ReturnsTrueAndKeepsTheFirstText")
{
    SmallTable small(1);
    small.AppendRow({"first"});

    CHECK(small.Table().SetText(0, 0, "second"));
    CHECK(small.TextAt(0, 0) == "first");
}

TEST_CASE("SetText_WhenTextIsNullptr_ParksEmptyText")
{
    SmallTable small(1);
    small.Table().SetLazyRender(true);
    const int row = small.Table().Append();
    small.Table().SetCell(row, 0, small.Store("abc"));

    CHECK(small.Table().SetText(row, 0, nullptr, 3));
    CHECK(small.TextAt(row, 0).empty());
}

TEST_CASE("SetText_WhenArenaIsExhausted_ReturnsFalseAndLeavesTheValueReadable")
{
    SmallTable small(1);
    const int row = small.Table().Append();
    small.Table().SetCell(row, 0, small.Store("abc"));

    CHECK_FALSE(small.Table().SetText(row, 0, std::string(SqlValues::SqlValueHeader::MaxLen, 't')));
    CHECK(small.Table().GetValue(row, 0).Kind() == SqlValueKind::Text);
}

TEST_CASE("OverwriteText_WhenCellSharesItsPayload_GivesTheCellAPayloadOfItsOwn")
{
    SmallTable small(2);
    const int row = small.Table().Append();
    const Offset shared = small.Store("old");
    small.Table().SetCell(row, 0, shared);
    small.Table().SetCell(row, 1, shared);
    REQUIRE(small.Table().SetText(row, 0, "old"));

    CHECK(small.Table().OverwriteText(row, 1, "new"));

    CHECK(small.Table().At(row, 1) != shared);
    CHECK(small.TextAt(row, 0) == "old");
    CHECK(small.TextAt(row, 1) == "new");
}

TEST_CASE("OverwriteText_WhenCellIsNull_LeavesTheSharedMarkerAlone")
{
    SmallTable small(2);
    REQUIRE(small.Table().SetNullText("(null)"));
    small.Table().Append();

    CHECK(small.Table().OverwriteText(0, 0, "new"));

    CHECK(small.TextAt(0, 0) == "new");
    CHECK(small.TextAt(0, 1) == "(null)");
}

TEST_CASE("OverwriteText_WhenTextIsNullptr_WritesEmptyText")
{
    SmallTable small(1);
    small.AppendRow({"old"});

    CHECK(small.Table().OverwriteText(0, 0, nullptr, 3));

    CHECK(small.TextAt(0, 0).empty());
    CHECK_FALSE(small.Table().IsNullCell(0, 0));
}

TEST_CASE("OverwriteText_WhenCellIsOutsideTheTable_ReturnsFalse")
{
    SmallTable small(1);

    CHECK_FALSE(small.Table().OverwriteText(0, 0, "new"));
}

TEST_CASE("OverwriteText_WhenArenaIsExhausted_ReturnsFalseAndKeepsTheOldValue")
{
    SmallTable small(1);
    small.AppendRow({"old"});

    CHECK_FALSE(small.Table().OverwriteText(0, 0, std::string(SqlValues::SqlValueHeader::MaxLen, 'n')));

    CHECK(small.TextAt(0, 0) == "old");
}

TEST_CASE("OverwriteText_WhenOnlyTheValueFits_WritesTheValueWithoutDisplayText")
{
    SmallTable small(1);
    small.AppendRow({"old"});
    small.Table().SetLazyRender(true);
    const std::size_t room = small.Table().Arena().Reserved() - small.Table().Arena().Used();
    const std::string text(room - 16, 'v');

    CHECK(small.Table().OverwriteText(0, 0, text));

    CHECK(small.Table().GetValue(0, 0).Header()->textOffset == Null);
    CHECK(small.TextAt(0, 0) == text);
}

TEST_CASE("GetImageIndex_WhenRowIsOutsideTheTable_ReturnsMinusOne")
{
    SmallTable small(1);
    small.Table().Append();
    small.Table().SetImageIndex(0, 3);

    small.Table().SetImageIndex(-1, 4);
    small.Table().SetImageIndex(1, 4);

    CHECK(small.Table().GetImageIndex(0) == 3);
    CHECK(small.Table().GetImageIndex(-1) == -1);
    CHECK(small.Table().GetImageIndex(1) == -1);
}

TEST_CASE("Format_WhenAskedForTheFormatContext_ReturnsTheSameOneReadOnlyOrNot")
{
    SmallTable small(1);
    const ValueTable& readOnly = small.Table();

    CHECK(&readOnly.Format() == &small.Table().Format());
}

TEST_CASE("GetMaxColumnWidthByFirstLine_WhenRowsAreGiven_MeasuresTheirFirstLines")
{
    const MeasuredTable measured;

    CHECK(measured.ColumnWidths({0, INT_MAX}) == "4;1;");
    CHECK(measured.ColumnWidths({-5, 0}) == "2;1;");
    CHECK(measured.ColumnWidths({2, 2}) == "1;1;");
    CHECK(measured.ColumnWidths({3, 1}) == "0;0;");
}

TEST_CASE("GetMaxRowWidthByFirstLine_WhenColumnsAreGiven_MeasuresTheWholeCell")
{
    const MeasuredTable measured;

    CHECK(measured.RowWidths({0, INT_MAX}) == "4;7;5;");
    CHECK(measured.RowWidths({-1, 0}) == "2;7;1;");
    CHECK(measured.RowWidths({1, 1}) == "4;0;5;");
}

TEST_CASE("GetMaxRowWidthByFirstLine_WhenTableHasNoColumn_ReturnsAZeroPerRow")
{
    SmallTable small(0);
    small.Table().Append();
    Containers::nvector<std::size_t> widths("widths");

    small.Table().GetMaxRowWidthByFirstLine(widths, {0, INT_MAX});

    REQUIRE(widths.size() == 1);
    CHECK(widths.at(0) == 0);
}

TEST_CASE("GetMaxLinesInColumn_WhenCellsSpanSeveralLines_ReturnsTheMostUpToTheLimit")
{
    const MeasuredTable measured;

    CHECK(measured.Table().GetMaxLinesInColumn(0, {10}) == 2);
    CHECK(measured.Table().GetMaxLinesInColumn(1, {10}) == 3);
    CHECK(measured.Table().GetMaxLinesInColumn(1, {2}) == 2);
    CHECK(measured.Table().GetMaxLinesInColumn(1, {1}) == 1);
    CHECK(measured.Table().GetMaxLinesInColumn(-1, {10}) == 1);
    CHECK(measured.Table().GetMaxLinesInColumn(2, {10}) == 1);
}

TEST_CASE("GetMaxLinesInRow_WhenCellsSpanSeveralLines_ReturnsTheMostUpToTheLimit")
{
    const MeasuredTable measured;

    CHECK(measured.Table().GetMaxLinesInRow(0, {10}) == 2);
    CHECK(measured.Table().GetMaxLinesInRow(1, {10}) == 2);
    CHECK(measured.Table().GetMaxLinesInRow(2, {10}) == 3);
    CHECK(measured.Table().GetMaxLinesInRow(2, {2}) == 2);
    CHECK(measured.Table().GetMaxLinesInRow(-1, {10}) == 1);
    CHECK(measured.Table().GetMaxLinesInRow(3, {10}) == 1);
}
