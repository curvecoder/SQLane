/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2020 Aleksey Kochetov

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

#include "App/IconStyle.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <string_view>

namespace {

// Not std::tolower: the names are ASCII and must not follow the locale of the process.
char AsciiLower(char c)
{
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

bool EqualsIgnoringAsciiCase(std::string_view left, std::string_view right)
{
    return std::equal(left.begin(), left.end(), right.begin(), right.end(),
                      [](char a, char b) { return AsciiLower(a) == AsciiLower(b); });
}

} // namespace

std::string_view IconStyleName(IconStyle style)
{
    // In the order of the enumeration, like kIconStyles.
    static constexpr std::array<std::string_view, kIconStyles.size()> names{"Colour", "Colour (strong)",
                                                                            "Monochrome"};
    return names.at(static_cast<std::size_t>(style));
}

IconStyle ParseIconStyle(std::string_view name)
{
    const auto isNamed = [name](IconStyle style) {
        return EqualsIgnoringAsciiCase(name, IconStyleName(style));
    };
    // By position: the iterator of std::array is a pointer on some standard libraries and a class on others,
    // and the checks on a variable declared with auto disagree between them.
    const auto position = static_cast<std::size_t>(
        std::distance(kIconStyles.begin(), std::find_if(kIconStyles.begin(), kIconStyles.end(), isNamed)));
    return position < kIconStyles.size() ? kIconStyles.at(position) : IconStyle::Colour;
}

unsigned IconBitmapId(const IconBitmapIds& ids, IconStyle style)
{
    const std::array<unsigned, kIconStyles.size()> byStyle{ids.colour, ids.colourStrong, ids.monochrome};
    return byStyle.at(static_cast<std::size_t>(style));
}
