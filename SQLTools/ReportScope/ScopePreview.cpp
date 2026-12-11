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

#include "ReportScope/ScopePreview.h"

#include "MetaDictionary/DictionarySession.h"
#include "ReportScope/ReportScope.h"
#include "ReportScope/ScopeTarget.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <string>
#include <vector>

namespace ReportScope {

namespace {

std::string WhereClause(const std::string& condition)
{
    return condition.empty() ? std::string() : " WHERE " + condition;
}

std::string Counted(int count, const std::string& noun)
{
    return std::to_string(count) + " " + noun + (count == 1 ? "" : "s");
}

// A pattern of the scope with the columns it is matched against on its own.
struct CountedPattern {
    const char* field = nullptr;
    const ScopePattern* pattern = nullptr;
    std::string ownerColumn;
    std::string nameColumn;
};

std::vector<CountedPattern> PatternsOf(const TargetDefinition& target, const Scope& scope)
{
    std::vector<CountedPattern> patterns;
    const auto add = [&patterns](const char* label, const std::vector<ScopePattern>& field,
                                 const std::string& ownerColumn, const std::string& nameColumn) {
        std::transform(field.begin(), field.end(), std::back_inserter(patterns),
                       [&](const ScopePattern& pattern) {
                           return CountedPattern{label, &pattern, ownerColumn, nameColumn};
                       });
    };
    add("Schemas", scope.schemas, "", target.columns.owner);
    add("Tablespaces", scope.tablespaces, "", target.columns.tablespace);
    add("Objects", scope.objects, target.columns.owner, target.columns.name);
    add("Excluded objects", scope.excludedObjects, target.columns.owner, target.columns.name);
    return patterns;
}

void ReadItems(OraMetaDict::DictionarySession& session, const TargetDefinition& target,
               const SqlCondition& where, int limit, ScopePreview& preview)
{
    // ROWNUM over an ordered subquery: FETCH FIRST came with 12c.
    OraMetaDict::DictionaryQuery query(
        session, "SELECT * FROM (SELECT " + target.label + ", " + target.typeLabel + " FROM " + target.from +
                     WhereClause(where.text) + " ORDER BY 1, 2) WHERE ROWNUM <= :pv_limit");
    BindCondition(query, where);
    query.Bind("pv_limit", limit);
    query.Execute();
    while (query.Fetch()) {
        preview.items.push_back(PreviewItem{query.ToString(0), query.ToString(1)});
    }
}

void ReadTotals(OraMetaDict::DictionarySession& session, const TargetDefinition& target,
                const SqlCondition& where, ScopePreview& preview)
{
    const std::string owners =
        target.ownerNoun.empty() ? "0" : "COUNT(DISTINCT " + target.columns.owner + ")";
    OraMetaDict::DictionaryQuery query(session, "SELECT COUNT(*), " + owners + " FROM " + target.from +
                                                    WhereClause(where.text));
    BindCondition(query, where);
    query.Execute();
    if (query.Fetch()) {
        preview.total = query.ToInt(0);
        preview.owners = query.ToInt(1);
    }
}

// One scan of the view for every pattern, each counted within what the report always reads.
void ReadCounts(OraMetaDict::DictionarySession& session, const TargetDefinition& target, const Scope& scope,
                ScopePreview& preview)
{
    const std::vector<CountedPattern> patterns = PatternsOf(target, scope);
    if (patterns.empty()) {
        return;
    }
    SqlCondition sums;
    for (std::size_t i = 0; i < patterns.size(); ++i) {
        const CountedPattern& each = patterns.at(i);
        const SqlCondition condition =
            PatternCondition(*each.pattern, each.ownerColumn, each.nameColumn, "pv" + std::to_string(i));
        sums.text +=
            (i == 0 ? "" : ", ") + std::string("SUM(CASE WHEN ") + condition.text + " THEN 1 ELSE 0 END)";
        sums.binds.insert(sums.binds.end(), condition.binds.begin(), condition.binds.end());
    }
    OraMetaDict::DictionaryQuery query(session, "SELECT " + sums.text + " FROM " + target.from +
                                                    WhereClause(target.base));
    BindCondition(query, sums);
    query.Execute();
    const bool fetched = query.Fetch();
    for (std::size_t i = 0; i < patterns.size(); ++i) {
        const int column = static_cast<int>(i);
        preview.counts.push_back(PatternCount{patterns.at(i).field, patterns.at(i).pattern->source,
                                              fetched ? query.ToInt(column) : 0});
    }
}

} // namespace

ScopePreview ReadScopePreview(OraMetaDict::DictionarySession& session, const TargetDefinition& target,
                              const Scope& scope, int limit)
{
    const SqlCondition where = ScopeWhere(target, scope);
    ScopePreview preview;
    ReadItems(session, target, where, limit, preview);
    ReadTotals(session, target, where, preview);
    ReadCounts(session, target, scope, preview);
    return preview;
}

std::string PreviewSummary(const ScopePreview& preview, const TargetDefinition& target)
{
    if (preview.total == 0) {
        return "No " + target.noun + " is kept.";
    }
    std::string summary = Counted(preview.total, target.noun);
    if (!target.ownerNoun.empty()) {
        summary += " in " + Counted(preview.owners, target.ownerNoun);
    }
    if (static_cast<int>(preview.items.size()) < preview.total) {
        summary += ", the first " + std::to_string(preview.items.size()) + " listed";
    }
    return summary + ".";
}

void BindCondition(OraMetaDict::DictionaryQuery& query, const SqlCondition& condition)
{
    for (const BindValue& bind : condition.binds) {
        query.Bind(bind.name, bind.value);
    }
}

} // namespace ReportScope
