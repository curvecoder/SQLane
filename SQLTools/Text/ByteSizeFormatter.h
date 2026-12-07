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

// Sizes as the administration reports write them, taken out of the tablespace usage check on 2026-12-07 when
// the space usage report came to need the same.

#pragma once

#include <cstdint>
#include <string>

namespace Text {

// A count of tenths written with one decimal: 873 is "87.3".
[[nodiscard]] std::string FormatTenths(std::uint64_t tenths);

// A size with one decimal in the largest binary unit it reaches, from KB to TB: 937459712 is "894.0 MB".
[[nodiscard]] std::string FormatByteSize(std::uint64_t bytes);

} // namespace Text
