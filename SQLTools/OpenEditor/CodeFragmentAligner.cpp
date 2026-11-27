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

#include "OpenEditor/CodeFragmentAligner.h"

#include "OpenEditor/LineSplitter.h"
#include "OpenEditor/TabColumns.h"

#include <algorithm>
#include <cstddef>
#include <cwctype>
#include <iterator>
#include <string>
#include <string_view>

namespace OpenEditor {

namespace {

int FirstNonBlank(std::wstring_view line)
{
    return static_cast<int>(
        std::distance(line.begin(), std::find_if_not(line.begin(), line.end(), [](wchar_t ch) {
                          return std::iswspace(static_cast<std::wint_t>(ch)) != 0;
                      })));
}

} // namespace

CodeFragmentAligner::CodeFragmentAligner(std::wstring_view currentLine, int cursorColumn, TabColumns tabs)
    : m_indent(currentLine.empty()
                   ? cursorColumn
                   : (std::min)(tabs.ColumnOf(currentLine, FirstNonBlank(currentLine)), cursorColumn))
{
}

int CodeFragmentAligner::Indent() const
{
    return m_indent;
}

std::wstring CodeFragmentAligner::Align(std::wstring_view fragment) const
{
    const auto indent = static_cast<std::size_t>((std::max)(m_indent, 0));
    LineSplitter splitter(fragment);
    std::wstring aligned;

    if (const auto first = splitter.Next()) {
        aligned = first->text;
    }
    // Every line after the first follows a line break; only the last one can be unbroken, and it is not
    // empty.
    while (const auto next = splitter.Next()) {
        aligned += L'\n';
        if (!next->text.empty()) {
            aligned.append(indent, L' ');
            aligned += next->text;
        }
    }
    return aligned;
}

} // namespace OpenEditor
