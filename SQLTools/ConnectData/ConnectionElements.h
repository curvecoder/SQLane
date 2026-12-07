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

#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

namespace ConnectProfiles {

// Whether profile `profile` and element `element` designate the same connection
// (ConnectEntry::IsSignatureEql).
using SameSignature = std::function<bool(std::size_t profile, std::size_t element)>;

// How many profiles are in memory and how many <Connection> elements are in the file.
struct ListSizes {
    std::size_t profiles = 0;
    std::size_t elements = 0;
};

// The <Connection> element of connections.xml each profile is written to, in profile order, or nothing when
// it gets a new element. The profiles are read in the order of the elements, so the n-th profile of a
// signature is the n-th element of that signature: two profiles of the same signature, kept by the original
// SQLTools, each keep their own element instead of both being written to the first.
[[nodiscard]] std::vector<std::optional<std::size_t>> AssignElements(ListSizes sizes,
                                                                     const SameSignature& sameSignature);

} // namespace ConnectProfiles
