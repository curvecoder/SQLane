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

#include "HealthCheck/AccountStatusCheck.h"

#include "HealthCheck/Finding.h"
#include "HealthCheck/Thresholds.h"
#include "MetaDictionary/DictionarySession.h"
#include "OCI8/ServerVersion.h"
#include "ReportScope/ReportScope.h"
#include "ReportScope/ScopePreview.h"

#include <string>

namespace HealthCheck {

namespace {

// The days left before expiry, rounded down: an account that expires tomorrow afternoon has 1 day left.
std::string AccountQuery(OCI8::EServerVersion version, const ReportScope::SqlCondition& scope)
{
    std::string sql = "SELECT u.username, u.account_status, TO_CHAR(u.expiry_date, 'YYYY-MM-DD'), "
                      "CASE WHEN u.expiry_date IS NULL THEN NULL ELSE FLOOR(u.expiry_date - SYSDATE) END "
                      "FROM dba_users u "
                      "WHERE (u.account_status <> 'OPEN' OR u.expiry_date < SYSDATE + :days) ";
    if (version >= OCI8::esvServer12X) {
        sql += "AND u.oracle_maintained = 'N' ";
    }
    return sql + ReportScope::ConditionClause("AND", scope) + "ORDER BY u.username";
}

bool Contains(const std::string& text, const char* part)
{
    return text.find(part) != std::string::npos;
}

Finding AccountFinding(const std::string& status, const std::string& expiry, int daysLeft, bool hasExpiry)
{
    if (Contains(status, "EXPIRED") || (hasExpiry && daysLeft < 0)) {
        std::string detail = expiry.empty() ? "Expired" : "Expired on " + expiry;
        if (status != "EXPIRED" && status != "OPEN") {
            detail += ", status " + status;
        }
        return Finding{Severity::Warning, "Password expired", detail, {}, ""};
    }
    if (Contains(status, "LOCKED")) {
        return Finding{Severity::Information, "Account locked", "Status " + status, {}, ""};
    }
    if (status != "OPEN") {
        return Finding{Severity::Information, "Account status", "Status " + status, {}, ""};
    }
    return Finding{Severity::Warning,
                   "Password expires soon",
                   "Expires on " + expiry + ", in " + std::to_string(daysLeft) +
                       (daysLeft == 1 ? " day" : " days"),
                   {},
                   ""};
}

} // namespace

void AccountStatusCheck::Run(OraMetaDict::DictionarySession& session, const Thresholds& thresholds,
                             CheckResult& result) const
{
    const ReportScope::SqlCondition scope = ReportScope::ScopeCondition(
        ReportScope::SchemasOf(m_scope), ReportScope::ScopeColumns{"u.username", "", "", ""});
    OraMetaDict::DictionaryQuery query(session, AccountQuery(session.GetVersion(), scope));
    query.Bind(":days", thresholds.passwordExpiryWarningDays);
    ReportScope::BindCondition(query, scope);
    query.Execute();
    while (query.Fetch()) {
        const bool hasExpiry = !query.IsNull(3);
        Finding finding = AccountFinding(query.ToString(1), query.ToString(2), query.ToInt(3), hasExpiry);
        finding.object = ObjectRef{"USER", query.ToString(0), ""};
        result.findings.push_back(finding);
    }
}

} // namespace HealthCheck
