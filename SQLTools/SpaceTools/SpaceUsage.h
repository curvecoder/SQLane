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

// Where the space of a database goes, added on 2026-12-07 (roadmap item 3, space usage): by tablespace, by
// schema and by largest segment. Read from the dictionary only, so the figures are those of the last extent
// allocations, not of the rows inside the segments; the reclaimable space tool measures those.

#pragma once

#include "MetaDictionary/DictionarySession.h"
#include "ReportScope/ReportScope.h"

#include <cstdint>
#include <string>
#include <vector>

namespace SpaceTools {

enum class TablespaceContents : std::uint8_t { Permanent, Undo, Temporary };

struct TablespaceSpace {
    std::string name;
    TablespaceContents contents = TablespaceContents::Permanent;
    bool bigfile = false;
    // The size of the data or temp files.
    std::uint64_t allocatedBytes = 0;
    // Allocated and not free: for undo, expired extents count as used though Oracle reuses them, and for a
    // permanent tablespace, the recycle bin counts as free.
    std::uint64_t usedBytes = 0;
    // The size the files may reach, autoextend included.
    std::uint64_t maxBytes = 0;
};

struct SchemaSpace {
    std::string owner;
    std::uint64_t bytes = 0;
    int segments = 0;
    // A schema Oracle creates and maintains (SYS, AUDSYS...), known from 12c; always false before.
    bool oracleMaintained = false;
};

struct SegmentSpace {
    std::string owner;
    std::string name;
    // The partition or subpartition, empty for a segment that is not one.
    std::string partition;
    std::string type;
    std::string tablespace;
    // "TABLE.COLUMN" for a LOB segment or LOB index, whose own name (SYS_LOB...) says nothing; empty
    // otherwise.
    std::string lobColumn;
    std::uint64_t bytes = 0;
};

struct SpaceUsage {
    std::vector<TablespaceSpace> tablespaces;
    // Largest first.
    std::vector<SchemaSpace> schemas;
    // Largest first, at most the count asked for.
    std::vector<SegmentSpace> largestSegments;
};

inline constexpr int DefaultLargestSegments = 20;

// Reads the three views of the space usage. A server error, such as a missing grant on a DBA view,
// propagates: the report is not written from part of them.
[[nodiscard]] SpaceUsage ReadSpaceUsage(OraMetaDict::DictionarySession& session, int largestSegments,
                                        const ReportScope::Scope& scope = {});

} // namespace SpaceTools
