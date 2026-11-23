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

#include <string>
#include <string_view>

// The layout-metric vocabulary StringTable and ValueTable share, so the two answer the grid's four
// layout questions with the same numbers. Header-only, with no state and no MFC.

namespace OG2 {

// An inclusive range of rows or of columns for the layout metrics. Either bound may lie outside
// the table: it is clamped, and callers pass INT_MAX as `last` for "the lot".
struct IndexSpan {
    int first = 0;
    int last = 0;
};

// The most display lines a cell is counted for; 1 or less short-circuits to 1 (calc_lines).
struct LineLimit {
    int lines = 1;
};

} // namespace OG2

// How many display lines a cell's text occupies, capped at lim. A line break ending the text, written
// "\n", "\r\n" or "\n\r", does not open a line of its own (22.09.2007 bug fix, compatibility issue with
// MSVS 2007). A '\r' alone after the last line's text is part of that line and removes nothing.
inline int calc_lines(const std::string& str, int lim)
{
    if (lim <= 1) {
        return 1;
    }

    int nlines = 1;
    for (const char c : str) {
        if ('\n' != c) {
            continue;
        }
        ++nlines;
        if (nlines == lim) {
            return nlines; // capped: whatever follows, the ending rule below no longer applies
        }
    }

    if (1 == nlines) {
        return nlines;
    }

    // Past one line the text holds a '\n', so it has at least one character.
    const std::string_view text(str);
    if ('\n' == text.back() || (text.size() >= 2 && "\n\r" == text.substr(text.size() - 2))) {
        --nlines;
    }
    return nlines;
}
