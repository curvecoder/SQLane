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

// The invalid objects of the user schemas, added on 2026-12-07 (roadmap item 3), and the script that compiles
// them. The roadmap named UTL_RECOMP, which only SYS may run: DBMS_UTILITY.COMPILE_SCHEMA also compiles in
// the order of the dependencies and is open to the owner of the schema and to a DBA.

#pragma once

#include "HealthCheck/HealthReportWriter.h"
#include "MetaDictionary/DictionarySession.h"
#include "ReportScope/ReportScope.h"
#include "SchemaTools/CompilationErrors.h"

#include <cstdint>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace SchemaTools {

struct InvalidObject {
    std::string owner;
    std::string type;
    std::string name;
    // The first error Oracle recorded for the object, and how many it recorded; none for an object
    // invalidated by a change in an object it depends on, which Oracle explains only when it compiles it
    // again.
    std::optional<CompilationError> firstError = std::nullopt;
    int errorCount = 0;
};

// The invalid objects of the user schemas, by owner, type and name, with their recorded errors. A server
// error on a dictionary view propagates.
[[nodiscard]] std::vector<InvalidObject> ReadInvalidObjects(OraMetaDict::DictionarySession& session,
                                                            const ReportScope::Scope& scope = {});

// How the script compiles: a whole schema compiles every invalid object of it, in the order of their
// dependencies, which is right only when the scope keeps whole schemas.
enum class RecompileUnit : std::uint8_t {
    Schema,
    Object,
};

// Object as soon as the scope keeps some objects of a schema only: by name, by exclusion or by type.
[[nodiscard]] RecompileUnit RecompileUnitFor(const ReportScope::Scope& scope);

// One DBMS_UTILITY.COMPILE_SCHEMA block per schema, after a comment listing its invalid objects, then the
// query that lists those still invalid. The tool runs none of them.
void WriteRecompileScript(std::ostream& out, const HealthCheck::ReportContext& context,
                          const std::vector<InvalidObject>& objects,
                          RecompileUnit unit = RecompileUnit::Schema);

} // namespace SchemaTools
