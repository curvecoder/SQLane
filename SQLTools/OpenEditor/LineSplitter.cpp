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

#include "OpenEditor/LineSplitter.h"

#include <cstddef>
#include <optional>
#include <string_view>

namespace OpenEditor {

LineSplitter::LineSplitter(std::wstring_view text) : m_text(text) {}

std::optional<SplitLine> LineSplitter::Next()
{
    if (m_position >= m_text.size()) {
        return std::nullopt;
    }
    const std::wstring_view rest = m_text.substr(m_position);
    const std::size_t lineEnd = rest.find_first_of(L"\r\n");
    if (lineEnd == std::wstring_view::npos) {
        m_position = m_text.size();
        return SplitLine{rest, false};
    }
    const std::size_t breakLength = rest.compare(lineEnd, 2, L"\r\n") == 0 ? 2 : 1;
    m_position += lineEnd + breakLength;
    return SplitLine{rest.substr(0, lineEnd), true};
}

} // namespace OpenEditor
