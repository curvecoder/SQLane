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

#include "OpenEditor/LineSorter.h"

#include "OpenEditor/TabColumns.h"

#include <algorithm>
#include <cstddef>
#include <cwctype>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace OpenEditor {

namespace {

std::wint_t Folded(wchar_t ch, CaseSensitivity sensitivity)
{
    if (sensitivity == CaseSensitivity::Insensitive) {
        return std::towlower(static_cast<std::wint_t>(ch));
    }
    return static_cast<std::wint_t>(ch);
}

// Compares the characters the two keys have in common as wcsncmp and _wcsnicmp did: a null character ends the
// comparison. _wcsnicmp lowers with the locale that SQLane sets at startup, as std::towlower does.
int CompareCommonPart(std::wstring_view lhs, std::wstring_view rhs, CaseSensitivity sensitivity)
{
    const std::wstring_view common = lhs.substr(0, rhs.size());
    const auto sameLetter = [sensitivity](wchar_t left, wchar_t right) {
        return left != L'\0' && Folded(left, sensitivity) == Folded(right, sensitivity);
    };
    const auto stop = std::mismatch(common.begin(), common.end(), rhs.begin(), sameLetter);
    if (stop.first == common.end()) {
        return 0;
    }
    const std::wint_t left = Folded(*stop.first, sensitivity);
    const std::wint_t right = Folded(*stop.second, sensitivity);
    if (left == right) {
        return 0;
    }
    return left < right ? -1 : 1;
}

bool AscendingBefore(const KeyedLine& first, const KeyedLine& second, CaseSensitivity sensitivity)
{
    const int order = CompareCommonPart(first.key, second.key, sensitivity);
    if (order != 0) {
        return order < 0;
    }
    if (first.key.size() != second.key.size()) {
        return first.key.size() < second.key.size();
    }
    return first.line < second.line;
}

SortKey Checked(SortKey key)
{
    if (key.startColumn < 1 || key.length < 0) {
        throw std::invalid_argument(
            "LineSorter: the key starts at column 1 or later and has no negative length.");
    }
    return key;
}

} // namespace

LineSorter::LineSorter(SortKey key, SortDirection direction, CaseSensitivity sensitivity, TabColumns tabs)
    : m_key(Checked(key)), m_direction(direction), m_sensitivity(sensitivity), m_tabs(tabs)
{
}

std::wstring LineSorter::KeyOf(std::wstring_view line) const
{
    if (line.find(L'\t') == std::wstring_view::npos) {
        return KeyColumns(line);
    }
    return KeyColumns(m_tabs.Untabify(line, 0, TabScope::Whole));
}

bool LineSorter::Precedes(const KeyedLine& lhs, const KeyedLine& rhs) const
{
    // Descending swaps the lines rather than negating the result: a negation would place a line before
    // itself, which std::sort does not allow.
    return m_direction == SortDirection::Ascending ? AscendingBefore(lhs, rhs, m_sensitivity)
                                                   : AscendingBefore(rhs, lhs, m_sensitivity);
}

std::vector<int> LineSorter::Order(const std::vector<std::wstring>& keys) const
{
    std::vector<KeyedLine> lines;
    lines.reserve(keys.size());
    std::transform(keys.begin(), keys.end(), std::back_inserter(lines),
                   [index = 0](const std::wstring& key) mutable { return KeyedLine{key, index++}; });
    std::sort(lines.begin(), lines.end(),
              [this](const KeyedLine& lhs, const KeyedLine& rhs) { return Precedes(lhs, rhs); });

    std::vector<int> order;
    order.reserve(lines.size());
    std::transform(lines.begin(), lines.end(), std::back_inserter(order),
                   [](const KeyedLine& sorted) { return sorted.line; });
    return order;
}

std::wstring LineSorter::KeyColumns(std::wstring_view expanded) const
{
    const auto start = static_cast<std::size_t>(m_key.startColumn - 1);
    if (start >= expanded.size()) {
        return {};
    }
    const std::size_t length =
        m_key.length == 0 ? std::wstring_view::npos : static_cast<std::size_t>(m_key.length);
    return std::wstring(expanded.substr(start, length));
}

} // namespace OpenEditor
