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

#include "HealthCheck/UnusableIndexesCheck.h"

#include "HealthCheck/Finding.h"
#include "HealthCheck/Thresholds.h"
#include "MetaDictionary/DictionarySession.h"
#include "OCI8/ServerVersion.h"
#include "ReportScope/ReportScope.h"
#include "ReportScope/ScopePreview.h"

#include <string>

namespace HealthCheck {

namespace {

// The schemas Oracle maintains are left out where the server marks them (12c and later): an unusable
// partition of one of their indexes is Oracle's to handle, and a REBUILD proposed on SYS would be a bad
// script (the first live run reported SYS.COMMIT_SCN_LOG$_IDX on Free 23ai).
std::string UnusableQuery(OCI8::EServerVersion version, const ReportScope::SqlCondition& scope)
{
    std::string sql = "SELECT u.owner, u.index_name, u.partition_name, u.subpartition_name FROM ("
                      "SELECT i.owner, i.index_name, CAST(NULL AS VARCHAR2(128)) partition_name, "
                      "CAST(NULL AS VARCHAR2(128)) subpartition_name "
                      "FROM dba_indexes i WHERE i.status = 'UNUSABLE' "
                      "UNION ALL "
                      "SELECT p.index_owner, p.index_name, p.partition_name, CAST(NULL AS VARCHAR2(128)) "
                      "FROM dba_ind_partitions p WHERE p.status = 'UNUSABLE' "
                      "UNION ALL "
                      "SELECT s.index_owner, s.index_name, s.partition_name, s.subpartition_name "
                      "FROM dba_ind_subpartitions s WHERE s.status = 'UNUSABLE') u ";
    const bool knowsMaintained = version >= OCI8::esvServer12X;
    if (knowsMaintained) {
        sql += "WHERE u.owner NOT IN (SELECT d.username FROM dba_users d WHERE d.oracle_maintained = 'Y') ";
    }
    return sql + ReportScope::ConditionClause(knowsMaintained ? "AND" : "WHERE", scope) +
           "ORDER BY 1, 2, 3, 4";
}

// A quoted Oracle identifier: a double quote inside the name is doubled.
std::string Quoted(const std::string& name)
{
    std::string quoted = "\"";
    for (const char character : name) {
        quoted += character;
        if (character == '"') {
            quoted += '"';
        }
    }
    return quoted + "\"";
}

} // namespace

void UnusableIndexesCheck::Run(OraMetaDict::DictionarySession& session, const Thresholds& /*thresholds*/,
                               CheckResult& result) const
{
    const ReportScope::SqlCondition scope = ReportScope::ScopeCondition(
        ReportScope::SchemasOf(m_scope), ReportScope::ScopeColumns{"u.owner", "", "", ""});
    OraMetaDict::DictionaryQuery query(session, UnusableQuery(session.GetVersion(), scope));
    ReportScope::BindCondition(query, scope);
    query.Execute();
    int count = 0;
    while (query.Fetch()) {
        ++count;
        const ObjectRef index{"INDEX", query.ToString(0), query.ToString(1)};
        const std::string partition = query.ToString(2);
        const std::string subpartition = query.ToString(3);
        const std::string rebuild = "ALTER INDEX \"{owner}\"." + Quoted(index.name) + " REBUILD";

        Finding finding{Severity::Warning, "Unusable index", "", index, ""};
        if (!subpartition.empty()) {
            finding.detail = "Subpartition " + subpartition + " unusable";
            finding.script = rebuild + " SUBPARTITION " + Quoted(subpartition) + ";";
        } else if (!partition.empty()) {
            finding.detail = "Partition " + partition + " unusable";
            finding.script = rebuild + " PARTITION " + Quoted(partition) + ";";
        } else {
            finding.detail = "Unusable: queries skip it and DML on a unique index fails";
            finding.script = rebuild + ";";
        }
        result.findings.push_back(finding);
    }
    result.measures.push_back(Measure{"unusable_indexes", ObjectRef{}, std::to_string(count), "indexes"});
}

} // namespace HealthCheck
