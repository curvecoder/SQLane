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

#include "OCI8/ServerVersion.h"
#include "Text/Substitutor.h"

#include <array>
#include <cstddef>

namespace OraMetaDict {

/// A placeholder of a dictionary query that depends on the server release: the column on the releases after
/// lastWithout, the fallback up to it (NULL, a constant, or an empty text for a clause the older servers do
/// not take).
struct VersionedColumn {
    const char* placeholder{nullptr};
    OCI8::EServerVersion lastWithout{OCI8::esvServer73X};
    const char* column{nullptr};
    const char* fallback{nullptr};
};

template <std::size_t Count>
void AddVersionedColumns(Text::Substitutor& subst, OCI8::EServerVersion version,
                         const std::array<VersionedColumn, Count>& columns)
{
    for (const VersionedColumn& column : columns) {
        subst.AddPair(column.placeholder, version > column.lastWithout ? column.column : column.fallback);
    }
}

} // namespace OraMetaDict
