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

#include "ReportScope/ScopeTarget.h"

#include "HealthCheck/UserSchemaFilter.h"
#include "OCI8/ServerVersion.h"
#include "ReportScope/ReportScope.h"

#include <string>

namespace ReportScope {

namespace {

// The condition the reports already apply to leave out the schemas Oracle maintains, without its trailing
// space.
std::string UserSchemas(OCI8::EServerVersion version, const std::string& ownerColumn)
{
    std::string condition = HealthCheck::UserSchemaCondition(version, ownerColumn);
    condition.erase(condition.find_last_not_of(' ') + 1);
    return condition;
}

TargetDefinition Segments(OCI8::EServerVersion version)
{
    return TargetDefinition{
        "dba_segments s",
        UserSchemas(version, "s.owner"),
        ScopeColumns{"s.owner", "s.segment_name", "s.tablespace_name", "s.segment_type"},
        // The partitions of a table are segments of the same name.
        "s.owner || '.' || s.segment_name || NVL2(s.partition_name, ':' || s.partition_name, '')",
        "s.segment_type",
        {"TABLE", "TABLE PARTITION", "TABLE SUBPARTITION", "INDEX", "INDEX PARTITION", "INDEX SUBPARTITION",
         "LOBSEGMENT", "LOB PARTITION", "LOB SUBPARTITION", "LOBINDEX", "NESTED TABLE", "CLUSTER"},
        "segment",
        "schema"};
}

TargetDefinition Tables(OCI8::EServerVersion version)
{
    return TargetDefinition{"dba_tables t",
                            UserSchemas(version, "t.owner") + " AND t.table_name NOT LIKE 'BIN$%'",
                            ScopeColumns{"t.owner", "t.table_name", "t.tablespace_name", ""},
                            "t.owner || '.' || t.table_name",
                            "'TABLE'",
                            {},
                            "table",
                            "schema"};
}

TargetDefinition InvalidObjects(OCI8::EServerVersion version)
{
    return TargetDefinition{"dba_objects o",
                            "o.status = 'INVALID' AND o.object_name NOT LIKE 'BIN$%' AND " +
                                UserSchemas(version, "o.owner"),
                            ScopeColumns{"o.owner", "o.object_name", "", "o.object_type"},
                            "o.owner || '.' || o.object_name",
                            "o.object_type",
                            {"VIEW", "PACKAGE", "PACKAGE BODY", "PROCEDURE", "FUNCTION", "TRIGGER", "TYPE",
                             "TYPE BODY", "SYNONYM", "MATERIALIZED VIEW", "JAVA CLASS"},
                            "invalid object",
                            "schema"};
}

TargetDefinition Tablespaces()
{
    return TargetDefinition{"dba_tablespaces t",
                            "",
                            ScopeColumns{"", "", "t.tablespace_name", "t.contents"},
                            "t.tablespace_name",
                            "t.contents",
                            {"PERMANENT", "TEMPORARY", "UNDO"},
                            "tablespace",
                            ""};
}

TargetDefinition Accounts(OCI8::EServerVersion version)
{
    return TargetDefinition{"dba_users u",
                            UserSchemas(version, "u.username"),
                            ScopeColumns{"u.username", "", "", ""},
                            "u.username",
                            "u.account_status",
                            {},
                            "account",
                            ""};
}

TargetDefinition Sessions()
{
    return TargetDefinition{"v$session s",
                            "s.type = 'USER'",
                            ScopeColumns{"s.username", "", "", ""},
                            "s.username || ' (' || s.sid || ',' || s.serial# || ')'",
                            "s.status",
                            {},
                            "session",
                            "user"};
}

} // namespace

TargetDefinition DefineTarget(ScopeTarget target, OCI8::EServerVersion version)
{
    switch (target) {
    case ScopeTarget::Segments:
        return Segments(version);
    case ScopeTarget::Tables:
        return Tables(version);
    case ScopeTarget::InvalidObjects:
        return InvalidObjects(version);
    case ScopeTarget::Tablespaces:
        return Tablespaces();
    case ScopeTarget::Accounts:
        return Accounts(version);
    case ScopeTarget::Sessions:
        return Sessions();
    }
    return Sessions();
}

SqlCondition ScopeWhere(const TargetDefinition& target, const Scope& scope)
{
    SqlCondition where = ScopeCondition(scope, target.columns);
    if (target.base.empty()) {
        return where;
    }
    where.text = where.text.empty() ? target.base : target.base + " AND " + where.text;
    return where;
}

} // namespace ReportScope
