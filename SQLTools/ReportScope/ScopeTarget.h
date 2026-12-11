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

// What a report reads, as the scope dialog and the report share it, added on 2026-12-11: the dictionary view,
// the condition the report always applies, and the columns the fields of the scope filter. The preview runs
// the same condition as the report, so that it shows what the report will take.

#pragma once

#include "OCI8/ServerVersion.h"
#include "ReportScope/ReportScope.h"

#include <string>
#include <vector>

namespace ReportScope {

/// The rows an administration report reads.
enum class ScopeTarget {
    Segments,
    AllSegments,
    SchemasAndTablespaces,
    Tables,
    InvalidObjects,
    Tablespaces,
    Accounts,
    Sessions,
};

struct TargetDefinition {
    /// The view and its alias, for the FROM clause.
    std::string from;
    /// What the report always applies, without the scope; empty when it reads every row.
    std::string base;
    ScopeColumns columns;
    /// The name of a row in the preview, and its type.
    std::string label;
    std::string typeLabel;
    /// The types the scope may keep; empty when the report has no type to choose.
    std::vector<std::string> types;
    /// A row, and the owners, as the preview counts them: "segment", "schema".
    std::string noun;
    std::string ownerNoun;
    /// Rows of two kinds, schemas and tablespaces, each with the other column NULL: each field then applies
    /// to the rows of its own kind only.
    bool fieldsApart = false;
};

[[nodiscard]] TargetDefinition DefineTarget(ScopeTarget target, OCI8::EServerVersion version);

/// The condition of the report and of the scope together, to follow WHERE; empty when there is none.
[[nodiscard]] SqlCondition ScopeWhere(const TargetDefinition& target, const Scope& scope);

} // namespace ReportScope
