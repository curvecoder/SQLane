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

#include "OpenEditor/DelimitersMap.h"

#include <algorithm>
#include <string_view>

namespace OpenEditor {

DelimitersMap::DelimitersMap(std::wstring_view delimiters)
{
    Set(delimiters);
}

void DelimitersMap::Set(std::wstring_view delimiters)
{
    m_latin1.reset();
    m_others.clear();
    for (const wchar_t ch : delimiters) {
        Add(static_cast<unsigned int>(ch));
    }
    for (const wchar_t blank : std::wstring_view(L" \t\n\r")) {
        Add(static_cast<unsigned int>(blank));
    }
}

void DelimitersMap::Add(unsigned int ch)
{
    if (ch < m_latin1.size()) {
        m_latin1.set(ch);
    } else {
        const auto position = std::lower_bound(m_others.begin(), m_others.end(), ch);
        if (position == m_others.end() || *position != ch) {
            m_others.insert(position, ch);
        }
    }
}

bool DelimitersMap::operator[](unsigned int ch) const
{
    return ch < m_latin1.size() ? m_latin1.test(ch)
                                : std::binary_search(m_others.begin(), m_others.end(), ch);
}

} // namespace OpenEditor
