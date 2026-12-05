#include "OpenGrid/ValueTable.h"
#include "SqlValues/SqlArena.h"
#include "SqlValues/SqlValue.h"
#include "ValueTableFixture.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <string>
#include <vector>

namespace {

using OG2::ValueTable;
using SqlValues::SqlArena;
using SqlValues::SqlValue;
using ValueTableFixture::Null;
using ValueTableFixture::Offset;
using ValueTableFixture::SmallTable;

constexpr std::size_t OneMegabyte = std::size_t{1} << 20U;

// A table and the scratch arena a fetch worker would hand its payloads over from.
class FetchedColumn : public SmallTable {
public:
    FetchedColumn() : SmallTable(1)
    {
        REQUIRE(Table().Reserve(OneMegabyte));
        REQUIRE(m_scratch.Reserve(OneMegabyte));
    }

    [[nodiscard]] const SqlArena& Scratch() const { return m_scratch; }

    Offset StoreInScratch(const std::string& text, unsigned flags = SqlValues::evfNone)
    {
        return SqlValue::StoreText(m_scratch, text.data(), text.size(), flags);
    }

    // The payloads of `distinct` different values, stored in scratch.
    std::vector<Offset> DistinctValues(unsigned distinct)
    {
        std::vector<Offset> values;
        values.reserve(distinct);
        for (unsigned value = 0; value < distinct; ++value) {
            values.push_back(StoreInScratch(std::to_string(value)));
        }
        return values;
    }

    // Adopts `cells` cells into column 0, cycling through `values`.
    void AdoptCycling(const std::vector<Offset>& values, unsigned cells)
    {
        for (unsigned cell = 0; cell < cells; ++cell) {
            Table().AdoptCell(0, m_scratch, values.at(cell % values.size()));
        }
    }

    // Stores `text` in the table's arena and interns it into `col`, as the fetch loop does.
    Offset StoreAndIntern(int col, const std::string& text)
    {
        const std::size_t mark = Table().Arena().Mark();
        return Table().InternCell(col, {Store(text), mark});
    }

    [[nodiscard]] std::string SampleOf(int col) const
    {
        const ValueTable::ColumnSampleCount sample = Table().ColumnSample(col);
        return std::to_string(sample.rows) + "/" + std::to_string(sample.distinct);
    }

private:
    SqlArena m_scratch;
};

} // namespace

TEST_CASE("InternCell_WhenAValueRepeats_ReturnsTheFirstPayloadAndGivesTheRepeatBack")
{
    FetchedColumn column;
    const Offset first = column.StoreAndIntern(0, "repeat");
    const std::size_t used = column.Table().Arena().Used();

    const Offset second = column.StoreAndIntern(0, "repeat");

    CHECK(second == first);
    CHECK(column.Table().Arena().Used() == used);
    CHECK(column.Table().Dict().Entries() == 1);
    CHECK(column.SampleOf(0) == "2/1");
    CHECK_FALSE(column.Table().ColumnSampleDecided(0));
    CHECK(column.Table().ColumnInternable(0));
}

TEST_CASE("InternCell_WhenStoredIsNullOffset_PassesItThroughUnsampled")
{
    FetchedColumn column;

    CHECK(column.Table().InternCell(0, {Null, column.Table().Arena().Mark()}) == Null);

    CHECK(column.SampleOf(0) == "0/0");
}

TEST_CASE("InternCell_WhenColumnIsNegative_KeepsThePayloadUninterned")
{
    FetchedColumn column;
    const Offset first = column.StoreAndIntern(-1, "repeat");

    const Offset second = column.StoreAndIntern(-1, "repeat");

    CHECK(second != first);
    CHECK(column.Table().Dict().Entries() == 0);
}

TEST_CASE("AdoptCell_WhenAValueRepeats_CopiesItOnceAndReturnsThatCopy")
{
    FetchedColumn column;
    const Offset stored = column.StoreInScratch("repeat");

    const Offset first = column.Table().AdoptCell(0, column.Scratch(), stored);
    const Offset second = column.Table().AdoptCell(0, column.Scratch(), stored);

    CHECK(first != Null);
    CHECK(second == first);
    CHECK(SqlValue(column.Table().Arena().At(first)).Kind() == SqlValues::SqlValueKind::Text);
    CHECK(column.SampleOf(0) == "2/1");
}

TEST_CASE("AdoptCell_WhenOnlyTheTruncationDiffers_KeepsTwoPayloads")
{
    FetchedColumn column;
    const Offset complete = column.Table().AdoptCell(0, column.Scratch(), column.StoreInScratch("abc"));

    const Offset cut =
        column.Table().AdoptCell(0, column.Scratch(), column.StoreInScratch("abc", SqlValues::evfTruncated));

    CHECK(cut != complete);
    CHECK(SqlValue(column.Table().Arena().At(cut)).IsTruncated());
    CHECK_FALSE(SqlValue(column.Table().Arena().At(complete)).IsTruncated());
}

TEST_CASE("AdoptCell_WhenStoredIsNullOffset_PassesItThrough")
{
    FetchedColumn column;

    CHECK(column.Table().AdoptCell(0, column.Scratch(), Null) == Null);
    CHECK(column.SampleOf(0) == "0/0");
}

TEST_CASE("AdoptCell_WhenOffsetIsPastTheScratchPayloads_ReturnsNullOffset")
{
    FetchedColumn column;

    CHECK(column.Table().AdoptCell(0, column.Scratch(), 4096) == Null);
}

TEST_CASE("AdoptCell_WhenColumnIsNegative_CopiesThePayloadWithItsFlags")
{
    FetchedColumn column;
    const Offset stored = column.StoreInScratch("abc", SqlValues::evfTruncated);

    const Offset first = column.Table().AdoptCell(-1, column.Scratch(), stored);
    const Offset second = column.Table().AdoptCell(-1, column.Scratch(), stored);

    CHECK(second != first);
    CHECK(SqlValue(column.Table().Arena().At(first)).IsTruncated());
    CHECK(column.Table().Dict().Entries() == 0);
}

TEST_CASE("AdoptCell_WhenTheSampleRepeatsEnough_DecidesToKeepInterning")
{
    FetchedColumn column;

    column.AdoptCycling(column.DistinctValues(9999), ValueTable::InternSampleRows);

    CHECK(column.Table().ColumnSampleDecided(0));
    CHECK(column.Table().ColumnInternable(0));
    CHECK(column.SampleOf(0) == "100000/9999");
}

TEST_CASE("AdoptCell_WhenTenPercentOfTheSampleIsDistinct_DecidesToStopInterning")
{
    FetchedColumn column;

    column.AdoptCycling(column.DistinctValues(10000), ValueTable::InternSampleRows + 1);

    CHECK(column.Table().ColumnSampleDecided(0));
    CHECK_FALSE(column.Table().ColumnInternable(0));
    CHECK(column.SampleOf(0) == "100000/10000");
}

TEST_CASE("ColumnSample_WhenColumnWasNeverFetched_ReportsNothingDecided")
{
    FetchedColumn column;

    CHECK(column.SampleOf(-1) == "0/0");
    CHECK(column.SampleOf(3) == "0/0");
    CHECK_FALSE(column.Table().ColumnSampleDecided(-1));
    CHECK_FALSE(column.Table().ColumnSampleDecided(3));
    CHECK_FALSE(column.Table().ColumnInternable(-1));
    CHECK_FALSE(column.Table().ColumnInternable(3));
}

TEST_CASE("Clear_WhenValuesWereInterned_DropsTheDictionaryAndTheSamples")
{
    FetchedColumn column;
    column.StoreAndIntern(0, "value");

    column.Table().Clear();

    CHECK(column.Table().Dict().Entries() == 0);
    CHECK(column.SampleOf(0) == "0/0");
}
