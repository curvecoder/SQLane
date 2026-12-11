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

// What a scope keeps, read for the preview of the scope dialog, added on 2026-12-11.

#pragma once

#include "MetaDictionary/DictionarySession.h"
#include "ReportScope/ReportScope.h"
#include "ReportScope/ScopeTarget.h"

#include <string>
#include <vector>

namespace ReportScope {

struct PreviewItem {
    std::string name;
    std::string type;
};

/// What a pattern matches on its own, within what the report always reads: 0 points at a typing error.
struct PatternCount {
    std::string field;
    std::string pattern;
    int count = 0;
};

struct ScopePreview {
    /// The first rows the scope keeps, in the order of their names.
    std::vector<PreviewItem> items;
    int total = 0;
    int owners = 0;
    std::vector<PatternCount> counts;
};

/// The rows of every query the preview runs; its bind variables are the scope's and pv_limit.
[[nodiscard]] ScopePreview ReadScopePreview(OraMetaDict::DictionarySession& session,
                                            const TargetDefinition& target, const Scope& scope, int limit);

/// The preview in a line: "15 segments in 3 schemas", with "the first 200 listed" when the list is cut.
[[nodiscard]] std::string PreviewSummary(const ScopePreview& preview, const TargetDefinition& target);

/// Binds the values of a condition to a query.
void BindCondition(OraMetaDict::DictionaryQuery& query, const SqlCondition& condition);

} // namespace ReportScope
