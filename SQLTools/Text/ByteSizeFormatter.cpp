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

#include "Text/ByteSizeFormatter.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <string>

namespace Text {

namespace {

constexpr std::uint64_t TenthsPerUnit = 10;

} // namespace

std::string FormatTenths(std::uint64_t tenths)
{
    return std::to_string(tenths / TenthsPerUnit) + "." + std::to_string(tenths % TenthsPerUnit);
}

std::string FormatByteSize(std::uint64_t bytes)
{
    struct Unit {
        std::uint64_t bytes;
        const char* name;
    };
    constexpr std::uint64_t Kilo = 1024;
    constexpr std::array<Unit, 4> Units{
        {{Kilo * Kilo * Kilo * Kilo, "TB"}, {Kilo * Kilo * Kilo, "GB"}, {Kilo * Kilo, "MB"}, {Kilo, "KB"}}};
    // The search stops before KB, which find_if then returns: below one KB the size is still written in KB,
    // as no tablespace or segment is that small.
    const Unit& unit = *std::find_if(Units.begin(), std::prev(Units.end()),
                                     [bytes](const Unit& candidate) { return bytes >= candidate.bytes; });
    return FormatTenths(((bytes * TenthsPerUnit) + (unit.bytes / 2)) / unit.bytes) + " " + unit.name;
}

} // namespace Text
