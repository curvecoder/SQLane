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

// 22.09.2007 bug fix, compatibility issue with MSVS 2007
// 2017-11-28 implemented range selection

// No precompiled header here, deliberately: this file is compiled both with and without one.

#include "StringTable.h"

#include "CalcLines.h"
#include "Containers/NVector.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <numeric>
#include <string>

void StringTable::Format(int ncols)
{
    m_columnCount = ncols;
    m_table.clear();
}

int StringTable::Append()
{
    m_table.emplace_back(m_columnCount);
    return GetRowCount() - 1;
}

void StringTable::Insert(int row)
{
    if (row < 0 || row > GetRowCount()) {
        return;
    }

    m_table.insert(std::next(m_table.begin(), row), StringRow(m_columnCount));
}

void StringTable::Delete(int row)
{
    if (row >= 0 && row < GetRowCount()) {
        m_table.erase(std::next(m_table.begin(), row));
    }
}

void StringTable::GetMaxColumnWidthByFirstLine(Containers::nvector<std::size_t>& result,
                                               OG2::IndexSpan rows) const
{
    result.assign(static_cast<std::size_t>(m_columnCount), 0);

    // Clamping both bounds to the table selects the rows the original walk over every row tested.
    const int last = std::min(rows.last, GetRowCount() - 1);
    for (int row = std::max(rows.first, 0); row <= last; ++row) {
        const StringRow& cells = Row(row);
        for (int col = 0; col < m_columnCount; ++col) {
            const std::string& text = cells.GetString(col);
            std::size_t& widest = result.at(static_cast<std::size_t>(col));
            widest = std::max(widest, std::min(text.size(), text.find_first_of("\n\r")));
        }
    }
}

// Despite the shared ByFirstLine name this measures the whole cell and never truncates at a newline,
// as ValueTable's does: unifying the two would re-width form exports.
void StringTable::GetMaxRowWidthByFirstLine(Containers::nvector<std::size_t>& result,
                                            OG2::IndexSpan columns) const
{
    result.assign(m_table.size(), 0);

    const int last = std::min(columns.last, m_columnCount - 1);
    for (int col = std::max(columns.first, 0); col <= last; ++col) {
        std::size_t row = 0;
        for (const StringRow& cells : m_table) {
            std::size_t& widest = result.at(row++);
            widest = std::max(widest, cells.GetString(col).size());
        }
    }
}

int StringTable::GetMaxLinesInColumn(int col, OG2::LineLimit limit) const
{
    return std::accumulate(m_table.begin(), m_table.end(), 1,
                           [col, limit](int nlines, const StringRow& cells) {
                               return std::max(nlines, calc_lines(cells.GetString(col), limit.lines));
                           });
}

int StringTable::GetMaxLinesInRow(int row, OG2::LineLimit limit) const
{
    const StringRow& cells = Row(row);
    int nlines = 1;
    for (int col = 0; col < m_columnCount; ++col) {
        nlines = std::max(nlines, calc_lines(cells.GetString(col), limit.lines));
    }
    return nlines;
}
