#include "ValueTableFixture.h"

#include <doctest/doctest.h>

namespace {

using ValueTableFixture::SmallTable;

// Three rows fetched as "b", "a", "c" in column 0, numbered 0, 1, 2 in column 1.
class ThreeRows : public SmallTable {
public:
    ThreeRows() : SmallTable(2)
    {
        AppendRow({"b", "0"});
        AppendRow({"a", "1"});
        AppendRow({"c", "2"});
    }
};

} // namespace

TEST_CASE("Sort_WhenAscending_OrdersTheRowsByTheColumnAndRecordsTheSort")
{
    ThreeRows rows;

    CHECK(rows.Table().Sort(0, true));

    CHECK(rows.Column(0) == "a|b|c");
    CHECK(rows.Column(1) == "1|0|2");
    CHECK(rows.Table().IsSorted());
    CHECK(rows.Table().GetSortColumn() == 0);
    CHECK(rows.Table().GetSortAscending());
}

TEST_CASE("Sort_WhenDescending_OrdersTheRowsTheOtherWay")
{
    ThreeRows rows;

    CHECK(rows.Table().Sort(0, false));

    CHECK(rows.Column(0) == "c|b|a");
    CHECK_FALSE(rows.Table().GetSortAscending());
}

TEST_CASE("Sort_WhenValuesTie_KeepsFetchOrderInBothDirections")
{
    SmallTable small(2);
    small.AppendRow({"x", "0"});
    small.AppendRow({"y", "1"});
    small.AppendRow({"x", "2"});

    REQUIRE(small.Table().Sort(0, true));
    CHECK(small.Column(1) == "0|2|1");

    REQUIRE(small.Table().Sort(0, false));
    CHECK(small.Column(1) == "1|0|2");
}

TEST_CASE("Sort_WhenACellHasNoPayload_PutsItFirstInAscendingOrder")
{
    SmallTable small(1);
    small.AppendRow({"b"});
    small.Table().Append();
    small.AppendRow({"a"});

    REQUIRE(small.Table().Sort(0, true));

    CHECK(small.Column(0) == "|a|b");
}

TEST_CASE("Sort_WhenTheTableIsAlreadySorted_SortsFromFetchOrderAgain")
{
    ThreeRows rows;
    REQUIRE(rows.Table().Sort(0, true));

    REQUIRE(rows.Table().Sort(1, false));

    CHECK(rows.Column(1) == "2|1|0");
    CHECK(rows.Table().GetSortColumn() == 1);
}

TEST_CASE("Sort_WhenColumnIsOutsideTheTable_ReturnsFalseAndChangesNothing")
{
    ThreeRows rows;

    CHECK_FALSE(rows.Table().Sort(-1, true));
    CHECK_FALSE(rows.Table().Sort(2, true));

    CHECK(rows.Column(0) == "b|a|c");
    CHECK_FALSE(rows.Table().IsSorted());
}

TEST_CASE("Sort_WhenTableHasNoRow_ReturnsFalse")
{
    SmallTable small(1);

    CHECK_FALSE(small.Table().Sort(0, true));
    CHECK_FALSE(small.Table().IsSorted());
}

TEST_CASE("Append_WhenTableIsSorted_AddsTheRowAtTheEndOfTheDisplayOrder")
{
    ThreeRows rows;
    REQUIRE(rows.Table().Sort(0, false));

    rows.AppendRow({"z", "3"});

    CHECK(rows.Column(0) == "c|b|a|z");
    CHECK(rows.Table().IsSorted());
}

TEST_CASE("Insert_WhenTableIsSorted_InsertsAtTheDisplayedRowAndDropsTheSort")
{
    ThreeRows rows;
    REQUIRE(rows.Table().Sort(0, true));

    rows.Table().Insert(0);

    CHECK(rows.Column(0) == "b||a|c");
    CHECK_FALSE(rows.Table().IsSorted());
    CHECK(rows.Table().GetSortColumn() == -1);
}

TEST_CASE("Delete_WhenTableIsSorted_RemovesTheDisplayedRowAndKeepsTheSort")
{
    ThreeRows rows;
    REQUIRE(rows.Table().Sort(0, true));

    rows.Table().Delete(0);

    CHECK(rows.Column(0) == "b|c");
    CHECK(rows.Table().IsSorted());
    CHECK(rows.Table().GetSortColumn() == 0);
}

TEST_CASE("ClearSort_WhenTableIsSorted_RestoresFetchOrder")
{
    ThreeRows rows;
    REQUIRE(rows.Table().Sort(0, false));

    rows.Table().ClearSort();

    CHECK(rows.Column(0) == "b|a|c");
    CHECK_FALSE(rows.Table().IsSorted());
    CHECK(rows.Table().GetSortColumn() == -1);
    CHECK(rows.Table().GetSortAscending());
}

TEST_CASE("MarkSortStale_WhenTableIsSorted_KeepsTheOrderButWithdrawsTheColumn")
{
    ThreeRows rows;
    REQUIRE(rows.Table().Sort(0, false));

    rows.Table().MarkSortStale();

    CHECK(rows.Column(0) == "c|b|a");
    CHECK(rows.Table().IsSorted());
    CHECK(rows.Table().GetSortColumn() == -1);
    CHECK(rows.Table().GetSortAscending());
}

TEST_CASE("DeleteAll_WhenTableIsSorted_DropsTheSort")
{
    ThreeRows rows;
    REQUIRE(rows.Table().Sort(0, true));

    rows.Table().DeleteAll();

    CHECK_FALSE(rows.Table().IsSorted());
    CHECK(rows.Table().GetSortColumn() == -1);
}

TEST_CASE("ToPhysical_WhenTableIsNotSorted_ReturnsTheSameRow")
{
    const ThreeRows rows;

    CHECK(rows.Table().ToPhysical(1) == 1);
    CHECK(rows.Table().ToPhysical(7) == 7);
    CHECK(rows.Table().ToLogical(2) == 2);
    CHECK(rows.Table().ToLogical(-3) == -3);
}

TEST_CASE("ToPhysical_WhenTableIsSorted_TranslatesBetweenDisplayAndFetchOrder")
{
    ThreeRows rows;
    REQUIRE(rows.Table().Sort(0, true));

    CHECK(rows.Table().ToPhysical(0) == 1);
    CHECK(rows.Table().ToPhysical(2) == 2);
    CHECK(rows.Table().ToLogical(1) == 0);
    CHECK(rows.Table().ToLogical(0) == 1);
}

TEST_CASE("ToPhysical_WhenRowIsOutsideASortedTable_ReturnsTheRowOrMinusOne")
{
    ThreeRows rows;
    REQUIRE(rows.Table().Sort(0, true));

    CHECK(rows.Table().ToPhysical(-1) == -1);
    CHECK(rows.Table().ToPhysical(3) == 3);
    CHECK(rows.Table().ToLogical(-1) == -1);
    CHECK(rows.Table().ToLogical(3) == -1);
}

TEST_CASE("SetImageIndex_WhenTableIsSorted_KeysTheImageOnTheDisplayedRow")
{
    ThreeRows rows;
    REQUIRE(rows.Table().Sort(0, true));

    rows.Table().SetImageIndex(0, 5);
    rows.Table().ClearSort();

    CHECK(rows.Table().GetImageIndex(1) == 5);
    CHECK(rows.Table().GetImageIndex(0) == -1);
}
