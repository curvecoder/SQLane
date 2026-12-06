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

#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace OraMetaDict {

/// The buffer after textLimit bytes for a text that overflowed it: 64 KB, then 512 KB, then none.
[[nodiscard]] inline std::optional<int> NextTextLimit(int textLimit)
{
    constexpr int mediumLimit = 64 * 1024;
    constexpr int largeLimit = 512 * 1024;
    if (textLimit < mediumLimit) {
        return mediumLimit;
    }
    if (textLimit < largeLimit) {
        return largeLimit;
    }
    return std::nullopt;
}

/// Reads again, one by one and with larger and larger buffers, the objects whose text overflowed a buffer of
/// textLimit bytes. read(name, limit) loads the objects named name and returns those that still overflow.
/// Throws std::runtime_error with the error text when 512 KB are not enough.
template <class Read>
void ReadOverflowedTexts(std::vector<std::string> overflowed, int textLimit, const char* error, Read read)
{
    while (!overflowed.empty()) {
        const std::optional<int> nextLimit = NextTextLimit(textLimit);
        if (!nextLimit) {
            throw std::runtime_error(error);
        }
        textLimit = *nextLimit;
        std::vector<std::string> stillOverflowed;
        for (const std::string& name : overflowed) {
            std::vector<std::string> again = read(name, textLimit);
            stillOverflowed.insert(stillOverflowed.end(), std::make_move_iterator(again.begin()),
                                   std::make_move_iterator(again.end()));
        }
        overflowed = std::move(stillOverflowed);
    }
}

} // namespace OraMetaDict
