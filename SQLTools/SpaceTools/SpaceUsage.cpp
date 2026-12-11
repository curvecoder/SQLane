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

#include "SpaceTools/SpaceUsage.h"

#include "MetaDictionary/DictionarySession.h"
#include "OCI8/ServerVersion.h"
#include "ReportScope/ReportScope.h"
#include "ReportScope/ScopePreview.h"
#include "ReportScope/ScopeTarget.h"

#include <cstdint>
#include <string>

namespace SpaceTools {

namespace {

// Sizes are read as text: a tablespace passes the range of an int, which is all the cursor converts to.
std::string BytesColumn(const std::string& expression)
{
    return "TO_CHAR(" + expression + ", 'FM99999999999999999999')";
}

// The allocated and maximum size of the files of each tablespace. The maximum of an autoextensible file is
// MAXBYTES, which Oracle leaves below BYTES when the file was resized past it: the larger of the two is what
// the file may hold.
std::string FileSizes(const std::string& view)
{
    return "LEFT JOIN (SELECT tablespace_name, SUM(bytes) allocated, "
           "SUM(CASE WHEN autoextensible = 'YES' THEN GREATEST(bytes, maxbytes) ELSE bytes END) max_size "
           "FROM " +
           view + " GROUP BY tablespace_name) f ON f.tablespace_name = t.tablespace_name ";
}

std::string TablespaceColumns(const std::string& usedExpression)
{
    return "SELECT t.tablespace_name, t.contents, t.bigfile, " + BytesColumn("NVL(f.allocated, 0)") + ", " +
           BytesColumn(usedExpression) + ", " + BytesColumn("NVL(f.max_size, 0)") +
           " FROM dba_tablespaces t ";
}

std::string TablespaceQuery(const ReportScope::SqlCondition& scope)
{
    // A temporary tablespace counts as used the blocks its sort segments hold now, on every instance.
    // DBA_TEMP_FREE_SPACE is not used: on Autonomous Database it describes the shared TEMP apart from its
    // files, and its size less its free space read 340 GB used out of 12 GB allocated while no block was.
    return TablespaceColumns("NVL(f.allocated, 0) - NVL(s.free, 0)") + FileSizes("dba_data_files") +
           "LEFT JOIN (SELECT tablespace_name, SUM(bytes) free FROM dba_free_space "
           "GROUP BY tablespace_name) s ON s.tablespace_name = t.tablespace_name "
           "WHERE t.contents <> 'TEMPORARY' " +
           ReportScope::ConditionClause("AND", scope) + "UNION ALL " +
           TablespaceColumns("NVL(u.used_blocks, 0) * t.block_size") + FileSizes("dba_temp_files") +
           "LEFT JOIN (SELECT tablespace_name, SUM(used_blocks) used_blocks FROM gv$sort_segment "
           "GROUP BY tablespace_name) u ON u.tablespace_name = t.tablespace_name "
           "WHERE t.contents = 'TEMPORARY' " +
           ReportScope::ConditionClause("AND", scope) + "ORDER BY 1";
}

std::string SchemaQuery(OCI8::EServerVersion version, const ReportScope::SqlCondition& scope)
{
    // ORACLE_MAINTAINED came with 12c.
    const bool knowsMaintained = version >= OCI8::esvServer12X;
    return "SELECT s.owner, " + BytesColumn("SUM(s.bytes)") + ", COUNT(*), " +
           (knowsMaintained ? "MAX(CASE WHEN u.oracle_maintained = 'Y' THEN 1 ELSE 0 END) "
                              "FROM dba_segments s LEFT JOIN dba_users u ON u.username = s.owner "
                            : "0 FROM dba_segments s ") +
           ReportScope::ConditionClause("WHERE", scope) +
           "GROUP BY s.owner ORDER BY SUM(s.bytes) DESC, s.owner";
}

// A LOB segment or LOB index is named SYS_LOB... or SYS_IL...: the table and column it belongs to say more.
std::string LargestSegmentsQuery(const ReportScope::SqlCondition& scope)
{
    return "SELECT * FROM (SELECT s.owner, s.segment_name, s.partition_name, s.segment_type, "
           "s.tablespace_name, " +
           BytesColumn("s.bytes") +
           ", CASE WHEN l.table_name IS NOT NULL THEN l.table_name || '.' || l.column_name END "
           "FROM dba_segments s LEFT JOIN dba_lobs l ON l.owner = s.owner "
           "AND (l.segment_name = s.segment_name OR l.index_name = s.segment_name) " +
           ReportScope::ConditionClause("WHERE", scope) +
           "ORDER BY s.bytes DESC, s.owner, s.segment_name, s.partition_name) "
           "WHERE ROWNUM <= :limit";
}

std::uint64_t Bytes(const OraMetaDict::DictionaryQuery& query, int col)
{
    return std::stoull(query.ToString(col, "0"));
}

TablespaceContents Contents(const std::string& contents)
{
    if (contents == "UNDO") {
        return TablespaceContents::Undo;
    }
    return contents == "TEMPORARY" ? TablespaceContents::Temporary : TablespaceContents::Permanent;
}

// The totals of a tablespace stay those of the whole tablespace: only the tablespaces field applies to them.
void ReadTablespaces(OraMetaDict::DictionarySession& session, const ReportScope::Scope& scope,
                     SpaceUsage& usage)
{
    const ReportScope::SqlCondition where = ReportScope::ScopeCondition(
        ReportScope::TablespacesOf(scope), ReportScope::ScopeColumns{"", "", "t.tablespace_name", ""});
    OraMetaDict::DictionaryQuery query(session, TablespaceQuery(where));
    ReportScope::BindCondition(query, where);
    query.Execute();
    while (query.Fetch()) {
        usage.tablespaces.push_back(TablespaceSpace{query.ToString(0), Contents(query.ToString(1)),
                                                    query.ToString(2) == "YES", Bytes(query, 3),
                                                    Bytes(query, 4), Bytes(query, 5)});
    }
}

void ReadSchemas(OraMetaDict::DictionarySession& session, const ReportScope::SqlCondition& where,
                 SpaceUsage& usage)
{
    OraMetaDict::DictionaryQuery query(session, SchemaQuery(session.GetVersion(), where));
    ReportScope::BindCondition(query, where);
    query.Execute();
    while (query.Fetch()) {
        usage.schemas.push_back(
            SchemaSpace{query.ToString(0), Bytes(query, 1), query.ToInt(2), query.ToInt(3) != 0});
    }
}

void ReadLargestSegments(OraMetaDict::DictionarySession& session, int count,
                         const ReportScope::SqlCondition& where, SpaceUsage& usage)
{
    OraMetaDict::DictionaryQuery query(session, LargestSegmentsQuery(where));
    query.Bind("limit", count);
    ReportScope::BindCondition(query, where);
    query.Execute();
    while (query.Fetch()) {
        usage.largestSegments.push_back(SegmentSpace{query.ToString(0), query.ToString(1), query.ToString(2),
                                                     query.ToString(3), query.ToString(4), query.ToString(6),
                                                     Bytes(query, 5)});
    }
}

} // namespace

SpaceUsage ReadSpaceUsage(OraMetaDict::DictionarySession& session, int largestSegments,
                          const ReportScope::Scope& scope)
{
    const ReportScope::SqlCondition segments = ReportScope::ScopeCondition(
        scope,
        ReportScope::DefineTarget(ReportScope::ScopeTarget::AllSegments, session.GetVersion()).columns);
    SpaceUsage usage;
    ReadTablespaces(session, scope, usage);
    ReadSchemas(session, segments, usage);
    ReadLargestSegments(session, largestSegments, segments, usage);
    return usage;
}

} // namespace SpaceTools
