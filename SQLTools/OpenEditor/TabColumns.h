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

#include <cstdint>
#include <string>
#include <string_view>

namespace OpenEditor {

// Where a column that falls inside a tab lands.
enum class TabSnap : std::uint8_t { Before, After };

// Whether a column past the end of the line counts the virtual spaces up to it.
enum class VirtualSpace : std::uint8_t { Stop, Extend };

// Whether only the leading blanks of a text are converted, or all of them.
enum class TabScope : std::uint8_t { Whole, Leading };

// Whether a slice is padded with spaces up to the width of its span.
enum class SliceFill : std::uint8_t { Exact, Padded };

// Whether blanks inserted to reach a column are all spaces, or tabs up to the last tab stop then spaces.
enum class PaddingFill : std::uint8_t { Spaces, Tabs };

// A range of display columns, end excluded.
struct ColumnSpan {
    int start = 0;
    int end = 0;
};

// Converts between character indexes and display columns of a line whose tabs stop every tabSpacing
// columns, and between tabs and spaces. The editor's lines and selections are measured this way.
class TabColumns {
public:
    // Throws std::invalid_argument below 1; the editor's settings keep the spacing between 1 and 32.
    explicit TabColumns(int tabSpacing);

    // Column of the character at index; an index past the end adds one column per missing character.
    [[nodiscard]] int ColumnOf(std::wstring_view line, int index) const;
    // Index of the character at column; a column inside a tab gives the index after the tab.
    [[nodiscard]] int IndexOf(std::wstring_view line, int column, VirtualSpace virtualSpace) const;
    // The column itself (0 if negative), or, inside a tab, the column where that tab starts or ends.
    [[nodiscard]] int SnapToTab(std::wstring_view line, int column, TabSnap snap) const;

    // startColumn is the display column of the first character of text. Both stop at a null character,
    // except that Leading copies everything after the first character it keeps as is.
    [[nodiscard]] std::wstring Tabify(std::wstring_view text, int startColumn, TabScope scope) const;
    [[nodiscard]] std::wstring Untabify(std::wstring_view text, int startColumn, TabScope scope) const;

    // The characters of line between the columns of span; padded, tabs are expanded first. A span that ends
    // before it starts gives an empty text.
    [[nodiscard]] std::wstring Slice(std::wstring_view line, ColumnSpan span, SliceFill fill) const;

    // The blanks that, inserted at column span.start, move what follows to column span.end. A span that ends
    // before it starts gives an empty text.
    [[nodiscard]] std::wstring Padding(ColumnSpan span, PaddingFill fill) const;

private:
    [[nodiscard]] int NextTabStop(int column) const;
    [[nodiscard]] int Advance(int column, wchar_t ch) const;

    int m_tabSpacing;
};

} // namespace OpenEditor
