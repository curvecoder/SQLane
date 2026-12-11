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

// The foreign keys without an index on their columns, added on 2026-12-07 (roadmap item 3). Without one, each
// delete or key update in the parent table locks the whole child table and scans it. The tool proposes the
// indexes in a script and never creates them.

#pragma once

#include "MetaDictionary/DictionarySession.h"
#include "ReportScope/ReportScope.h"

#include <cstdint>
#include <string>
#include <vector>

namespace SchemaTools {

struct UnindexedForeignKey {
    std::string owner;
    std::string table;
    std::string constraintName;
    // In the order of the key.
    std::vector<std::string> columns;
    std::string parentOwner;
    std::string parentTable;
    // From the optimizer statistics; negative when the table has none.
    std::int64_t childRows = -1;
    // The name proposed for the index: the constraint name and _IX, shortened to the longest name the server
    // accepts.
    std::string indexName;
};

// The enabled foreign keys of the user schemas that no index covers, largest child table first. An index
// covers a key when its leading columns are the columns of the key, in any order. A server error on a
// dictionary view propagates.
[[nodiscard]] std::vector<UnindexedForeignKey>
ReadUnindexedForeignKeys(OraMetaDict::DictionarySession& session, const ReportScope::Scope& scope = {});

} // namespace SchemaTools
