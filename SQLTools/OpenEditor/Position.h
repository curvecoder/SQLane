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

namespace OpenEditor {

// A place in the text. The column comes first: callers write {column, line}.
struct Position {
    int column = 0;
    int line = 0;

    [[nodiscard]] bool operator==(Position other) const
    {
        return column == other.column && line == other.line;
    }
    [[nodiscard]] bool operator!=(Position other) const { return !(*this == other); }

    // Text order: by line, then by column.
    [[nodiscard]] bool operator<(Position other) const
    {
        return line < other.line || (line == other.line && column < other.column);
    }
};

} // namespace OpenEditor
