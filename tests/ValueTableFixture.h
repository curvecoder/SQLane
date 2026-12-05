#pragma once

#include "OpenGrid/ValueTable.h"
#include "SqlValues/SqlArena.h"
#include "SqlValues/SqlValue.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace ValueTableFixture {

using Offset = OG2::ValueTable::CellOffset;
inline constexpr Offset Null = SqlValues::SqlArena::NullOffset;

// A formatted table over a small arena. Format() alone would reserve the default region, 2 GB of
// address space on x64, which a test filling a few cells has no use for.
class SmallTable {
public:
    static constexpr std::size_t Reservation = std::size_t{64} << 10U;

    explicit SmallTable(int columns)
    {
        REQUIRE(m_table.Reserve(Reservation));
        m_table.Format(columns);
    }

    OG2::ValueTable& Table() { return m_table; }
    [[nodiscard]] const OG2::ValueTable& Table() const { return m_table; }

    // A Text payload holding `text`, with no display text parked on it.
    Offset Store(std::string_view text)
    {
        return SqlValues::SqlValue::StoreText(m_table.Arena(), text.data(), text.size());
    }

    // Appends a row of Text cells whose display text is parked, as the eager fetch path leaves them.
    int AppendRow(const std::vector<std::string>& texts)
    {
        const int row = m_table.Append();
        int col = 0;
        for (const std::string& text : texts) {
            m_table.SetCell(row, col, Store(text));
            m_table.SetText(row, col, text);
            ++col;
        }
        return row;
    }

    [[nodiscard]] std::string TextAt(int row, int col) const
    {
        std::string text;
        m_table.GetText(row, col, text);
        return text;
    }

    // The display text of every row of `col`, in display order, joined by '|'.
    [[nodiscard]] std::string Column(int col) const
    {
        std::string joined;
        for (int row = 0; row < m_table.GetRowCount(); ++row) {
            joined += (0 == row ? "" : "|") + TextAt(row, col);
        }
        return joined;
    }

private:
    OG2::ValueTable m_table;
};

} // namespace ValueTableFixture
