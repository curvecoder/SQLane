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

#include "HealthCheck/InvalidObjectsCheck.h"

#include "HealthCheck/Finding.h"
#include "HealthCheck/Thresholds.h"
#include "MetaDictionary/DictionarySession.h"
#include "OCI8/ServerVersion.h"
#include "ReportScope/ReportScope.h"
#include "ReportScope/ScopePreview.h"

#include <string>

namespace HealthCheck {

namespace {

std::string InvalidObjectsQuery(OCI8::EServerVersion version, const ReportScope::SqlCondition& scope)
{
    std::string sql =
        "SELECT o.owner, o.object_type, COUNT(*) FROM dba_objects o WHERE o.status = 'INVALID' ";
    if (version >= OCI8::esvServer12X) {
        sql += "AND o.owner NOT IN (SELECT u.username FROM dba_users u WHERE u.oracle_maintained = 'Y') ";
    }
    return sql + ReportScope::ConditionClause("AND", scope) +
           "GROUP BY o.owner, o.object_type ORDER BY o.owner, o.object_type";
}

// The invalid objects of one schema, as the rows of the query give them type by type.
struct SchemaTally {
    std::string owner;
    int total = 0;
    std::string types;

    void Add(const std::string& type, int count)
    {
        total += count;
        types += (types.empty() ? "" : ", ") + std::to_string(count) + " " + type;
    }

    void Report(CheckResult& result) const
    {
        const ObjectRef schema{"SCHEMA", owner, ""};
        result.findings.push_back(
            Finding{Severity::Warning, "Invalid objects", std::to_string(total) + " invalid: " + types,
                    schema, "EXEC DBMS_UTILITY.COMPILE_SCHEMA(schema => '{owner}', compile_all => FALSE);"});
        result.measures.push_back(Measure{"invalid_objects", schema, std::to_string(total), "objects"});
    }
};

} // namespace

void InvalidObjectsCheck::Run(OraMetaDict::DictionarySession& session, const Thresholds& /*thresholds*/,
                              CheckResult& result) const
{
    const ReportScope::SqlCondition scope = ReportScope::ScopeCondition(
        ReportScope::SchemasOf(m_scope), ReportScope::ScopeColumns{"o.owner", "", "", ""});
    OraMetaDict::DictionaryQuery query(session, InvalidObjectsQuery(session.GetVersion(), scope));
    ReportScope::BindCondition(query, scope);
    query.Execute();
    SchemaTally tally;
    while (query.Fetch()) {
        const std::string owner = query.ToString(0);
        if (owner != tally.owner) {
            if (!tally.owner.empty()) {
                tally.Report(result);
            }
            tally = SchemaTally{owner, 0, ""};
        }
        tally.Add(query.ToString(1), query.ToInt(2));
    }
    if (!tally.owner.empty()) {
        tally.Report(result);
    }
}

} // namespace HealthCheck
