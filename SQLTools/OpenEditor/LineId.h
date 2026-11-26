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

#include <climits>

namespace OpenEditor {

// The number Storage stamps on a line when it creates it, so that the line can be found again once lines
// above it were inserted or deleted and its index moved. A default one matches no line.
class LineId {
public:
    LineId() = default;
    explicit LineId(unsigned int id) : m_id(id) {}

    [[nodiscard]] unsigned int GetId() const { return m_id; }
    [[nodiscard]] bool Valid() const { return m_id != NONE; }
    [[nodiscard]] bool operator==(const LineId& other) const { return m_id == other.m_id; }
    [[nodiscard]] bool operator!=(const LineId& other) const { return m_id != other.m_id; }

private:
    static constexpr unsigned int NONE = UINT_MAX;

    unsigned int m_id = NONE;
};

} // namespace OpenEditor
