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

// The tablespaces of a database and the script that changes them, added on 2026-12-08 (roadmap item 3,
// tablespaces). As chosen by the user, the tool asks nothing: it reads the tablespaces and their files and
// writes every statement as a comment, with the names and sizes of the database filled in, for the user to
// edit and uncomment.

#pragma once

#include "HealthCheck/HealthReportWriter.h"
#include "MetaDictionary/DictionarySession.h"
#include "ReportScope/ReportScope.h"
#include "SpaceTools/SpaceUsage.h"

#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

namespace SpaceTools {

// Sizes in megabytes, rounded up: the statements are written in megabytes.
struct TablespaceFile {
    std::string name;
    std::uint64_t megabytes = 0;
    bool autoextend = false;
    std::uint64_t nextMegabytes = 0;
    std::uint64_t maxMegabytes = 0;
};

struct TablespaceLayout {
    std::string name;
    TablespaceContents contents = TablespaceContents::Permanent;
    bool bigfile = false;
    // By name.
    std::vector<TablespaceFile> files;
};

struct TablespaceSetup {
    // By name.
    std::vector<TablespaceLayout> tablespaces;
    // DB_CREATE_FILE_DEST: set, Oracle names the new files itself (Oracle-managed files).
    std::string managedFileDestination;
};

// The tablespaces of the container of the connection, with their data and temp files. A server error on a
// dictionary view propagates.
[[nodiscard]] TablespaceSetup ReadTablespaceSetup(OraMetaDict::DictionarySession& session,
                                                  const ReportScope::Scope& scope = {});

// For each tablespace, its files, then the statements that add a file, resize one and set its autoextend;
// then the statements that create a tablespace of each kind. Every statement is a comment.
void WriteTablespaceScript(std::ostream& out, const HealthCheck::ReportContext& context,
                           const TablespaceSetup& setup);

} // namespace SpaceTools
