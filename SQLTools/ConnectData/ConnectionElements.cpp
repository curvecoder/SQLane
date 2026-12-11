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

#include "ConnectData/ConnectionElements.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace ConnectProfiles {

std::vector<std::optional<std::size_t>> AssignElements(ListSizes sizes, const SameSignature& sameSignature)
{
    std::vector<std::optional<std::size_t>> assigned(sizes.profiles);
    std::vector<bool> taken(sizes.elements, false);
    for (std::size_t profile = 0; profile < sizes.profiles; ++profile) {
        for (std::size_t element = 0; element < sizes.elements; ++element) {
            if (!taken.at(element) && sameSignature(profile, element)) {
                assigned.at(profile) = element;
                taken.at(element) = true;
                break;
            }
        }
    }
    return assigned;
}

} // namespace ConnectProfiles
