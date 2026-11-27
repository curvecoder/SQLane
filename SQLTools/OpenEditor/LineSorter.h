/*
    Copyright (C) 2002 Aleksey Kochetov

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

#include "OpenEditor/TabColumns.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace OpenEditor {

enum class SortDirection : std::uint8_t { Ascending, Descending };

enum class CaseSensitivity : std::uint8_t { Sensitive, Insensitive };

// The columns of a line that a sort compares: from startColumn (1 for the first column), length columns,
// or up to the end of the line when length is 0.
struct SortKey {
    int startColumn = 1;
    int length = 0;
};

// The key of a line and its place among the sorted lines, which orders lines of equal keys.
struct KeyedLine {
    std::wstring_view key;
    int line = 0;
};

// Sorts the lines of the editor's Sort command by a key taken from their columns.
class LineSorter {
public:
    // Throws std::invalid_argument for a key that starts before column 1 or has a negative length; the Sort
    // dialog keeps them in range.
    LineSorter(SortKey key, SortDirection direction, CaseSensitivity sensitivity, TabColumns tabs);

    // The key columns of line, its tabs expanded; empty if the expanded line ends before the key starts. With
    // tabs, a null character ends the line.
    [[nodiscard]] std::wstring KeyOf(std::wstring_view line) const;
    // Whether lhs comes before rhs: by key, a key before the longer keys it starts, then by line (a null
    // character ends the comparison of two keys). A strict weak ordering, as std::sort requires.
    [[nodiscard]] bool Precedes(const KeyedLine& lhs, const KeyedLine& rhs) const;
    // The indexes of keys, in the order of their lines once sorted.
    [[nodiscard]] std::vector<int> Order(const std::vector<std::wstring>& keys) const;

private:
    [[nodiscard]] std::wstring KeyColumns(std::wstring_view expanded) const;

    SortKey m_key;
    SortDirection m_direction;
    CaseSensitivity m_sensitivity;
    TabColumns m_tabs;
};

} // namespace OpenEditor
