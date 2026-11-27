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

#include <string>
#include <string_view>

namespace OpenEditor {

// Indents a code fragment (a template, a {code} paste, formatted SQL) for insertion at the cursor: its
// lines after the first start at the indent of the cursor's line, or at the cursor if that is further left
// or if the line is empty.
class CodeFragmentAligner {
public:
    // currentLine is the text of the cursor's line, empty past the last line.
    CodeFragmentAligner(std::wstring_view currentLine, int cursorColumn, TabColumns tabs);

    // The column the lines after the first start at.
    [[nodiscard]] int Indent() const;
    // The fragment with its line breaks turned into "\n" and its lines after the first indented; its empty
    // lines stay empty, and a line break that ends it is dropped.
    [[nodiscard]] std::wstring Align(std::wstring_view fragment) const;

private:
    int m_indent;
};

} // namespace OpenEditor
