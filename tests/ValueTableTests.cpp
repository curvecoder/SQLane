#include "Common/SqlArena.h"
#include "Common/SqlFormat.h"
#include "Common/SqlValue.h"
#include "OpenGrid/ValueTable.h"

#include <doctest/doctest.h>

#include <string>

namespace {

using Common::FractionalPrecision;
using Common::SqlValueKind;
using OG2::ValueTable;

// 2024-03-05 14:07:09.123456789.
Common::SqlTimestamp SampleTimestamp()
{
    Common::SqlTimestamp timestamp{};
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
        const Common::SqlArena::CellOffset offset =
            Common::SqlValue::StorePod(m_table.Arena(), SqlValueKind::Timestamp, SampleTimestamp());
        REQUIRE(offset != Common::SqlArena::NullOffset);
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
