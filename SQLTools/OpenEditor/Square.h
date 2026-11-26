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

#include "OpenEditor/Position.h"

#include <utility>

namespace OpenEditor {

// A selection or a block, from start to end. The ends keep the order the user made them in: start can be
// after end until normalize() puts them in text order.
struct Square {
    Position start;
    Position end;

    void clear() { *this = Square{}; }
    [[nodiscard]] bool is_empty() const { return start == end; }

    // Puts start before end. Returns true when it was not strictly before, equal ends included.
    bool normalize()
    {
        if (start < end) {
            return false;
        }
        std::swap(start, end);
        return true;
    }

    void swap() { std::swap(start, end); }

    // For a column block, whose two ends are opposite corners: the smaller column goes to the start, each end
    // keeping its line.
    void normalize_columns()
    {
        if (end.column <= start.column) {
            std::swap(start.column, end.column);
        }
    }

    [[nodiscard]] bool line_in_rect(int line) const { return start.line <= line && line <= end.line; }
    [[nodiscard]] bool column_in_rect(int column) const
    {
        return start.column <= column && column <= end.column;
    }

    // Whether the two rectangles share at least one cell, their bounds included. Both must be normalized,
    // lines and columns.
    [[nodiscard]] bool intersects(const Square& other) const
    {
        return (line_in_rect(other.start.line) || other.line_in_rect(start.line)) &&
               (column_in_rect(other.start.column) || other.column_in_rect(start.column));
    }

    [[nodiscard]] bool operator!=(const Square& other) const
    {
        return start != other.start || end != other.end;
    }
};

} // namespace OpenEditor
