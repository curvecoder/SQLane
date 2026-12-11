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

ScopeColumns SegmentColumns()
{
    return ScopeColumns{"s.owner", "s.segment_name", "s.tablespace_name", "s.segment_type"};
}

// The partitions of a table are segments of the same name.
constexpr const char* SegmentLabel =
    "s.owner || '.' || s.segment_name || NVL2(s.partition_name, ':' || s.partition_name, '')";

// The segments the reclaimable space script measures: tables, and their indexes in the full mode.
TargetDefinition Segments(OCI8::EServerVersion version)
{
    return TargetDefinition{"dba_segments s",
                            "s.segment_type IN ('TABLE', 'INDEX') AND s.segment_name NOT LIKE 'BIN$%' AND " +
                                UserSchemas(version, "s.owner"),
                            SegmentColumns(),
                            SegmentLabel,
                            "s.segment_type",
                            {"TABLE", "INDEX"},
                            "segment",
                            "schema",
                            false};
}

// Every segment, those of the schemas Oracle maintains included: they take room on the disk too.
TargetDefinition AllSegments()
{
    return TargetDefinition{"dba_segments s",
                            "",
                            SegmentColumns(),
                            SegmentLabel,
                            "s.segment_type",
                            {"TABLE", "TABLE PARTITION", "TABLE SUBPARTITION", "INDEX", "INDEX PARTITION",
                             "INDEX SUBPARTITION", "LOBSEGMENT", "LOB PARTITION", "LOB SUBPARTITION",
                             "LOBINDEX", "NESTED TABLE", "CLUSTER"},
                            "segment",
                            "schema",
                            false};
}

// The health report applies the schemas to its checks of objects and accounts, and the tablespaces to the
// check of their usage: its preview lists both kinds of names.
TargetDefinition SchemasAndTablespaces(OCI8::EServerVersion version)
{
    return TargetDefinition{"(SELECT u.username owner, CAST(NULL AS VARCHAR2(128)) tablespace_name "
                            "FROM dba_users u WHERE " +
                                UserSchemas(version, "u.username") +
                                " UNION ALL SELECT NULL, t.tablespace_name FROM dba_tablespaces t) x",
                            "",
                            ScopeColumns{"x.owner", "", "x.tablespace_name", ""},
                            "NVL(x.owner, x.tablespace_name)",
                            "NVL2(x.owner, 'SCHEMA', 'TABLESPACE')",
                            {},
                            "name",
                            "",
                            true};
}

// The tables the foreign key script reads: those with an enabled foreign key.
TargetDefinition Tables(OCI8::EServerVersion version)
{
    return TargetDefinition{
        "dba_tables t",
        UserSchemas(version, "t.owner") +
            " AND t.table_name NOT LIKE 'BIN$%' AND EXISTS (SELECT 1 FROM dba_constraints c "
            "WHERE c.owner = t.owner AND c.table_name = t.table_name "
            "AND c.constraint_type = 'R' AND c.status = 'ENABLED')",
        ScopeColumns{"t.owner", "t.table_name", "", ""},
        "t.owner || '.' || t.table_name",
        "'TABLE'",
        {},
        "table",
        "schema",
        false};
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
                            "schema",
                            false};
}

TargetDefinition Tablespaces()
{
    return TargetDefinition{
        "dba_tablespaces t", "",           ScopeColumns{"", "", "t.tablespace_name", "t.contents"},
        "t.tablespace_name", "t.contents", {"PERMANENT", "TEMPORARY", "UNDO"},
        "tablespace",        "",           false};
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
                            "",
                            false};
}

TargetDefinition Sessions()
{
    return TargetDefinition{"v$session s",
                            "s.type = 'USER' AND s.sid <> SYS_CONTEXT('USERENV', 'SID')",
                            ScopeColumns{"s.username", "", "", "s.status"},
                            "s.username || ' (' || s.sid || ',' || s.serial# || ')'",
                            "s.status",
                            {"ACTIVE", "INACTIVE"},
                            "session",
                            "user",
                            false};
}

} // namespace

TargetDefinition DefineTarget(ScopeTarget target, OCI8::EServerVersion version)
{
    switch (target) {
    case ScopeTarget::AllSegments:
        return AllSegments();
    case ScopeTarget::SchemasAndTablespaces:
        return SchemasAndTablespaces(version);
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

namespace {

// A field of a target whose rows are of two kinds: the rows of the other kind, NULL in its column, pass.
void AddApart(SqlCondition& where, const SqlCondition& field, const std::string& column)
{
    if (field.text.empty()) {
        return;
    }
    where.text += (where.text.empty() ? "(" : " AND (") + column + " IS NULL OR " + field.text + ")";
    where.binds.insert(where.binds.end(), field.binds.begin(), field.binds.end());
}

SqlCondition FieldsApart(const TargetDefinition& target, const Scope& scope)
{
    SqlCondition where;
    AddApart(where, ScopeCondition(SchemasOf(scope), target.columns), target.columns.owner);
    AddApart(where, ScopeCondition(TablespacesOf(scope), target.columns), target.columns.tablespace);
    return where;
}

} // namespace

SqlCondition ScopeWhere(const TargetDefinition& target, const Scope& scope)
{
    SqlCondition where =
        target.fieldsApart ? FieldsApart(target, scope) : ScopeCondition(scope, target.columns);
    if (target.base.empty()) {
        return where;
    }
    where.text = where.text.empty() ? target.base : target.base + " AND " + where.text;
    return where;
}

} // namespace ReportScope
