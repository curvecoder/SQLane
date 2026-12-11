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

#include "OpenEditor/TabColumns.h"

#include <algorithm>
#include <cstddef>
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>

namespace OpenEditor {

namespace {

// Tabify and Untabify stop at a null character, as they did when they read C strings.
std::wstring_view UpToNull(std::wstring_view text)
{
    return text.substr(0, text.find(L'\0'));
}

} // namespace

TabColumns::TabColumns(int tabSpacing) : m_tabSpacing(tabSpacing)
{
    if (tabSpacing < 1) {
        throw std::invalid_argument("TabColumns: the tab spacing must be at least 1");
    }
}

int TabColumns::NextTabStop(int column) const
{
    return ((column / m_tabSpacing) + 1) * m_tabSpacing;
}

int TabColumns::Advance(int column, wchar_t ch) const
{
    return ch == L'\t' ? NextTabStop(column) : column + 1;
}

int TabColumns::ColumnOf(std::wstring_view line, int index) const
{
    if (index <= 0) {
        return 0;
    }
    const std::wstring_view counted = line.substr(0, static_cast<std::size_t>(index));
    const int column = std::accumulate(counted.begin(), counted.end(), 0,
                                       [this](int at, wchar_t ch) { return Advance(at, ch); });
    return column + index - static_cast<int>(counted.size());
}

int TabColumns::IndexOf(std::wstring_view line, int column, VirtualSpace virtualSpace) const
{
    int index = 0;
    int position = 0;
    for (const wchar_t ch : line) {
        if (position >= column) {
            break;
        }
        position = Advance(position, ch);
        ++index;
    }
    if (virtualSpace == VirtualSpace::Extend && position < column) {
        index += column - position;
    }
    return index;
}

int TabColumns::SnapToTab(std::wstring_view line, int column, TabSnap snap) const
{
    int position = 0;
    for (const wchar_t ch : line) {
        if (position >= column) {
            break;
        }
        // Only a tab can step over the column: any other character moves by one.
        const int next = Advance(position, ch);
        if (next > column) {
            return snap == TabSnap::After ? next : position;
        }
        position = next;
    }
    return std::max(column, 0);
}

std::wstring TabColumns::Tabify(std::wstring_view text, int startColumn, TabScope scope) const
{
    const std::wstring_view scanned = UpToNull(text);
    std::wstring result;
    std::size_t index = 0;
    while (index < scanned.size()) {
        if (scanned.at(index) != L' ') {
            if (scope == TabScope::Leading) {
                result.append(text.substr(index));
                break;
            }
            result += scanned.at(index++);
            continue;
        }
        const int column = startColumn + static_cast<int>(index);
        const auto toTabStop = static_cast<std::size_t>(NextTabStop(column) - column);
        const std::size_t spaces = std::min(scanned.find_first_not_of(L' ', index), scanned.size()) - index;
        // A run of spaces becomes a tab only when it reaches the next tab stop; a shorter run stays as it is.
        if (spaces >= toTabStop) {
            result += L'\t';
            index += toTabStop;
        } else {
            result += L' ';
            ++index;
        }
    }
    return result;
}

std::wstring TabColumns::Untabify(std::wstring_view text, int startColumn, TabScope scope) const
{
    const std::wstring_view scanned = UpToNull(text);
    std::wstring result;
    int column = startColumn;
    for (std::size_t index = 0; index < scanned.size(); ++index) {
        const wchar_t ch = scanned.at(index);
        if (ch == L'\t') {
            const int stop = NextTabStop(column);
            result.append(static_cast<std::size_t>(stop - column), L' ');
            column = stop;
        } else if (scope == TabScope::Leading) {
            result.append(text.substr(index));
            break;
        } else {
            result += ch;
            ++column;
        }
    }
    return result;
}

std::wstring TabColumns::Slice(std::wstring_view line, ColumnSpan span, SliceFill fill) const
{
    std::wstring expanded;
    std::wstring_view text = line;
    if (fill == SliceFill::Padded) {
        expanded = Untabify(line, 0, TabScope::Whole);
        text = expanded;
    }

    std::wstring result;
    if (span.start < ColumnOf(text, static_cast<int>(text.size()))) {
        const auto from = static_cast<std::size_t>(IndexOf(text, span.start, VirtualSpace::Stop));
        const auto to = static_cast<std::size_t>(IndexOf(text, span.end, VirtualSpace::Stop));
        result = text.substr(from, std::max(to, from) - from);
    }

    const int width = span.end - span.start;
    if (fill == SliceFill::Padded && static_cast<int>(result.size()) < width) {
        result.append(static_cast<std::size_t>(width) - result.size(), L' ');
    }
    return result;
}

std::wstring TabColumns::Padding(ColumnSpan span, PaddingFill fill) const
{
    if (span.end <= span.start) {
        return {};
    }
    int tabs = 0;
    int spacesFrom = span.start;
    if (fill == PaddingFill::Tabs) {
        tabs = (span.end / m_tabSpacing) - (span.start / m_tabSpacing);
        // Without a tab stop between the two columns, the spaces count from span.start, not from the start of
        // its tab cell: the editor inserted extra blanks there before.
        spacesFrom = std::max(span.start, (span.end / m_tabSpacing) * m_tabSpacing);
    }
    std::wstring result(static_cast<std::size_t>(tabs), L'\t');
    result.append(static_cast<std::size_t>(span.end - spacesFrom), L' ');
    return result;
}

} // namespace OpenEditor
