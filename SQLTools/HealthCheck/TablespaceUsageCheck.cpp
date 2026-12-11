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

#include "HealthCheck/TablespaceUsageCheck.h"

#include "HealthCheck/Finding.h"
#include "HealthCheck/Thresholds.h"
#include "MetaDictionary/DictionarySession.h"
#include "ReportScope/ReportScope.h"
#include "ReportScope/ScopePreview.h"
#include "Text/ByteSizeFormatter.h"

#include <cstdint>
#include <string>

namespace HealthCheck {

namespace {

// Bytes are read as text: a tablespace passes the range of an int, which is all the cursor converts to.
std::string UsageQuery(const ReportScope::SqlCondition& scope)
{
    return "SELECT m.tablespace_name, ROUND(m.used_percent * 10), "
           "TO_CHAR(m.used_space * t.block_size, 'FM99999999999999999999'), "
           "TO_CHAR(m.tablespace_size * t.block_size, 'FM99999999999999999999') "
           "FROM dba_tablespace_usage_metrics m "
           "JOIN dba_tablespaces t ON t.tablespace_name = m.tablespace_name "
           "WHERE t.contents = 'PERMANENT' " +
           ReportScope::ConditionClause("AND", scope) + "ORDER BY m.tablespace_name";
}

constexpr int TenthsPerUnit = 10;

} // namespace

void TablespaceUsageCheck::Run(OraMetaDict::DictionarySession& session, const Thresholds& thresholds,
                               CheckResult& result) const
{
    const ReportScope::SqlCondition scope = ReportScope::ScopeCondition(
        ReportScope::TablespacesOf(m_scope), ReportScope::ScopeColumns{"", "", "m.tablespace_name", ""});
    OraMetaDict::DictionaryQuery query(session, UsageQuery(scope));
    ReportScope::BindCondition(query, scope);
    query.Execute();
    while (query.Fetch()) {
        const ObjectRef tablespace{"TABLESPACE", "", query.ToString(0)};
        const int usedTenths = query.ToInt(1);
        const std::string usedBytes = query.ToString(2);
        const std::string maxBytes = query.ToString(3);
        const std::string usedPercent =
            Text::FormatTenths(static_cast<std::uint64_t>(usedTenths < 0 ? 0 : usedTenths));

        result.measures.push_back(Measure{"used_percent", tablespace, usedPercent, "%"});
        result.measures.push_back(Measure{"used_bytes", tablespace, usedBytes, "bytes"});
        result.measures.push_back(Measure{"max_bytes", tablespace, maxBytes, "bytes"});

        Severity severity = Severity::Information;
        if (usedTenths >= thresholds.tablespaceCriticalPercent * TenthsPerUnit) {
            severity = Severity::Critical;
        } else if (usedTenths >= thresholds.tablespaceWarningPercent * TenthsPerUnit) {
            severity = Severity::Warning;
        } else {
            continue;
        }
        result.findings.push_back(Finding{severity, "Tablespace nearly full",
                                          usedPercent + " % of the maximum size used (" +
                                              Text::FormatByteSize(std::stoull(usedBytes)) + " of " +
                                              Text::FormatByteSize(std::stoull(maxBytes)) + ")",
                                          tablespace, ""});
    }
}

} // namespace HealthCheck
