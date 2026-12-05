/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2004 Aleksey Kochetov

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#pragma once

#include "CalcLines.h"
#include "Containers/NVector.h"

#include <cstddef>
#include <string>

// One row of a StringTable: a string per column, and the row's image index (-1 for none).
class StringRow {
public:
    StringRow() = default;
    explicit StringRow(int ncols) : m_row("StringRow::m_row", static_cast<std::size_t>(ncols)) {}

    void Resize(int ncols) { m_row.resize(static_cast<std::size_t>(ncols)); }

    // A column outside the row throws std::out_of_range, naming the vector.
    [[nodiscard]] const std::string& GetString(int col) const
    {
        return m_row.at(static_cast<std::size_t>(col));
    }
    std::string& GetString(int col) { return m_row.at(static_cast<std::size_t>(col)); }
    void SetString(int col, const std::string& str) { m_row.at(static_cast<std::size_t>(col)) = str; }

    [[nodiscard]] int GetImageIndex() const { return m_imageIndex; }
    void SetImageIndex(int image) { m_imageIndex = image; }

private:
    Containers::nvector<std::string> m_row{"StringRow::m_row"};
    int m_imageIndex = -1;
};

// The grid's text storage: rows of strings, kept in a deque so appending never moves a row.
class StringTable {
public:
    void Clear() { m_table.clear(); }

    // Column count is fixed for the life of a result set; every row is dropped.
    void Format(int ncols);

    // A deque has nothing to reserve. Kept because the grid sources forward the same call to
    // ValueTable, which does reserve.
    static void ReserveMore([[maybe_unused]] int nrows) {}

    int Append(); // returns the new row's index

    // Inert for a row outside 0 to GetRowCount(), as ValueTable::Insert is.
    void Insert(int row);

    // Inert for a row outside the table.
    void Delete(int row);
    void DeleteAll() { m_table.clear(); }

    [[nodiscard]] bool IsEmpty() const { return 0 == m_columnCount && 0 == GetRowCount(); }
    [[nodiscard]] int GetRowCount() const { return static_cast<int>(m_table.size()); }
    [[nodiscard]] int GetColumnCount() const { return m_columnCount; }

    // A cell outside the table throws std::out_of_range, naming the vector.
    [[nodiscard]] const std::string& GetString(int row, int col) const { return Row(row).GetString(col); }
    std::string& GetString(int row, int col) { return Row(row).GetString(col); }
    void SetString(int row, int col, const std::string& str) { Row(row).SetString(col, str); }

    [[nodiscard]] int GetImageIndex(int row) const { return Row(row).GetImageIndex(); }
    void SetImageIndex(int row, int image) { Row(row).SetImageIndex(image); }

    // Layout metrics, the same four questions ValueTable answers and with the same numbers.
    void GetMaxColumnWidthByFirstLine(Containers::nvector<std::size_t>& result, OG2::IndexSpan rows) const;
    void GetMaxRowWidthByFirstLine(Containers::nvector<std::size_t>& result, OG2::IndexSpan columns) const;

    // Unlike ValueTable's, these throw std::out_of_range for a column or row outside the table.
    [[nodiscard]] int GetMaxLinesInColumn(int col, OG2::LineLimit limit) const;
    [[nodiscard]] int GetMaxLinesInRow(int row, OG2::LineLimit limit) const;

private:
    [[nodiscard]] const StringRow& Row(int row) const { return m_table.at(static_cast<std::size_t>(row)); }
    StringRow& Row(int row) { return m_table.at(static_cast<std::size_t>(row)); }

    Containers::ndeque<StringRow> m_table{"StringTable::m_table"};
    int m_columnCount = 0;
};
