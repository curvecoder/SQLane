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

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <string>

namespace HealthCheck {

namespace {

// Bytes are read as text: a tablespace passes the range of an int, which is all the cursor converts to.
constexpr const char* UsageQuery = "SELECT m.tablespace_name, ROUND(m.used_percent * 10), "
                                   "TO_CHAR(m.used_space * t.block_size, 'FM99999999999999999999'), "
                                   "TO_CHAR(m.tablespace_size * t.block_size, 'FM99999999999999999999') "
                                   "FROM dba_tablespace_usage_metrics m "
                                   "JOIN dba_tablespaces t ON t.tablespace_name = m.tablespace_name "
                                   "WHERE t.contents = 'PERMANENT' "
                                   "ORDER BY m.tablespace_name";

constexpr int TenthsPerUnit = 10;

// A count of tenths written with one decimal: 873 is "87.3".
std::string Tenths(std::uint64_t tenths)
{
    return std::to_string(tenths / TenthsPerUnit) + "." + std::to_string(tenths % TenthsPerUnit);
}

// A size with one decimal in the largest binary unit it reaches, from KB to TB.
std::string ByteSize(std::uint64_t bytes)
{
    struct Unit {
        std::uint64_t bytes;
        const char* name;
    };
    constexpr std::uint64_t Kilo = 1024;
    constexpr std::array<Unit, 4> Units{
        {{Kilo * Kilo * Kilo * Kilo, "TB"}, {Kilo * Kilo * Kilo, "GB"}, {Kilo * Kilo, "MB"}, {Kilo, "KB"}}};
    // The search stops before KB, which find_if then returns: below one KB the size is still written in KB,
    // as a tablespace is never that small.
    const Unit& unit = *std::find_if(Units.begin(), std::prev(Units.end()),
                                     [bytes](const Unit& candidate) { return bytes >= candidate.bytes; });
    return Tenths((bytes * TenthsPerUnit + unit.bytes / 2) / unit.bytes) + " " + unit.name;
}

} // namespace

void TablespaceUsageCheck::Run(OraMetaDict::DictionarySession& session, const Thresholds& thresholds,
                               CheckResult& result) const
{
    OraMetaDict::DictionaryQuery query(session, UsageQuery);
    query.Execute();
    while (query.Fetch()) {
        const ObjectRef tablespace{"TABLESPACE", "", query.ToString(0)};
        const int usedTenths = query.ToInt(1);
        const std::string usedBytes = query.ToString(2);
        const std::string maxBytes = query.ToString(3);
        const std::string usedPercent = Tenths(static_cast<std::uint64_t>(usedTenths < 0 ? 0 : usedTenths));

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
                                              ByteSize(std::stoull(usedBytes)) + " of " +
                                              ByteSize(std::stoull(maxBytes)) + ")",
                                          tablespace, ""});
    }
}

} // namespace HealthCheck
