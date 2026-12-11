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

#include "SpaceTools/ReclaimableSpace.h"

#include "HealthCheck/Finding.h"
#include "HealthCheck/UserSchemaFilter.h"
#include "MetaDictionary/DictionarySession.h"
#include "OCI8/ServerVersion.h"
#include "ReportScope/ReportScope.h"
#include "ReportScope/ScopePreview.h"
#include "ReportScope/ScopeTarget.h"

#include <algorithm>
#include <cstdint>
#include <string>

namespace SpaceTools {

namespace {

using HealthCheck::CheckMode;

constexpr std::uint64_t Megabyte = ReclaimLimits::Megabyte;
constexpr std::uint64_t Percent = 100;

// Sizes are read as text: a segment passes the range of an int, which is all the cursor converts to.
std::string BytesColumn(const std::string& expression)
{
    return "TO_CHAR(" + expression + ", 'FM99999999999999999999')";
}

// The bytes DBMS_SPACE finds in use below the high water mark: the full blocks, and each bucket of partly
// free blocks at the middle of its range (FS1 is 0 to 25 % free). A segment it cannot measure (another
// schema without the privilege, manual segment space management) gives NULL, which the caller counts as not
// measured: one such segment must not cost the whole script.
constexpr const char* UsedBytesFunction =
    "WITH FUNCTION used_bytes(p_owner VARCHAR2, p_name VARCHAR2, p_type VARCHAR2) RETURN NUMBER IS "
    "ub NUMBER; ubb NUMBER; f1 NUMBER; f1b NUMBER; f2 NUMBER; f2b NUMBER; f3 NUMBER; f3b NUMBER; "
    "f4 NUMBER; f4b NUMBER; fb NUMBER; fbb NUMBER; "
    "BEGIN "
    "DBMS_SPACE.SPACE_USAGE(segment_owner => p_owner, segment_name => p_name, segment_type => p_type, "
    "unformatted_blocks => ub, unformatted_bytes => ubb, fs1_blocks => f1, fs1_bytes => f1b, "
    "fs2_blocks => f2, fs2_bytes => f2b, fs3_blocks => f3, fs3_bytes => f3b, fs4_blocks => f4, "
    "fs4_bytes => f4b, full_blocks => fb, full_bytes => fbb); "
    "RETURN fbb + f1b * 0.875 + f2b * 0.625 + f3b * 0.375 + f4b * 0.125; "
    "EXCEPTION WHEN OTHERS THEN RETURN NULL; "
    "END; ";

// The rows of a table and their PCTFREE, from the optimizer statistics; NULL for a table never analysed.
constexpr const char* EstimatedUsedBytes =
    "CEIL(tb.num_rows * tb.avg_row_len * 100 / (100 - NVL(tb.pct_free, 10)))";

std::string SegmentQuery(OCI8::EServerVersion version, CheckMode mode, const ReportScope::SqlCondition& scope)
{
    const bool full = mode == CheckMode::Full;
    return std::string(full ? UsedBytesFunction : "") + "SELECT s.owner, s.segment_name, s.segment_type, " +
           "s.tablespace_name, " + BytesColumn("s.bytes") + ", " +
           BytesColumn(full ? "CEIL(used_bytes(s.owner, s.segment_name, s.segment_type))"
                            : EstimatedUsedBytes) +
           ", ts.segment_space_management, tb.row_movement, tb.compression, "
           "(SELECT COUNT(*) FROM dba_tab_columns c WHERE c.owner = s.owner AND c.table_name = "
           "s.segment_name "
           "AND c.data_type IN ('LONG', 'LONG RAW')), "
           "(SELECT COUNT(*) FROM dba_indexes i WHERE i.table_owner = s.owner AND i.table_name = "
           "s.segment_name "
           "AND (i.index_type LIKE 'FUNCTION-BASED%' OR i.index_type = 'DOMAIN' OR i.join_index = 'YES')) "
           "FROM dba_segments s JOIN dba_tablespaces ts ON ts.tablespace_name = s.tablespace_name "
           "LEFT JOIN dba_tables tb ON tb.owner = s.owner AND tb.table_name = s.segment_name "
           "AND s.segment_type = 'TABLE' "
           "WHERE s.segment_type IN (" +
           (full ? "'TABLE', 'INDEX'" : "'TABLE'") +
           ") AND s.bytes >= TO_NUMBER(:min_bytes) AND s.segment_name NOT LIKE 'BIN$%' AND " +
           HealthCheck::UserSchemaCondition(version, "s.owner") + ReportScope::ConditionClause("AND", scope) +
           "ORDER BY s.bytes DESC, s.owner, s.segment_name";
}

// The end of the last extent of each permanent data file. An empty file has none, hence the outer join.
std::string FileQuery(const ReportScope::SqlCondition& scope)
{
    return "SELECT f.file_name, f.tablespace_name, " + BytesColumn("f.bytes") + ", " +
           BytesColumn("NVL(MAX(e.block_id + e.blocks), 0) * t.block_size") +
           " FROM dba_data_files f JOIN dba_tablespaces t ON t.tablespace_name = f.tablespace_name "
           "LEFT JOIN dba_extents e ON e.file_id = f.file_id "
           "WHERE t.contents = 'PERMANENT' " +
           ReportScope::ConditionClause("AND", scope) +
           "GROUP BY f.file_name, f.tablespace_name, f.bytes, t.block_size "
           "ORDER BY f.tablespace_name, f.file_name";
}

std::string RecycleBinQuery(const ReportScope::SqlCondition& scope)
{
    return "SELECT r.owner, r.ts_name, COUNT(*), " + BytesColumn("SUM(r.space * t.block_size)") +
           " FROM dba_recyclebin r JOIN dba_tablespaces t ON t.tablespace_name = r.ts_name " +
           ReportScope::ConditionClause("WHERE", scope) +
           "GROUP BY r.owner, r.ts_name ORDER BY r.owner, r.ts_name";
}

std::uint64_t Bytes(const OraMetaDict::DictionaryQuery& query, int col)
{
    return std::stoull(query.ToString(col, "0"));
}

std::uint64_t RoundUpToMegabyte(std::uint64_t bytes)
{
    return (std::max(bytes, Megabyte) + Megabyte - 1) / Megabyte * Megabyte;
}

// The recycle bin is purged by schema and tablespace: the objects field does not apply to it.
void ReadRecycleBin(OraMetaDict::DictionarySession& session, const ReportScope::Scope& scope,
                    ReclaimableSpace& space)
{
    const ReportScope::SqlCondition where =
        ReportScope::ScopeCondition(ReportScope::SchemasAndTablespacesOf(scope),
                                    ReportScope::ScopeColumns{"r.owner", "", "r.ts_name", ""});
    OraMetaDict::DictionaryQuery query(session, RecycleBinQuery(where));
    ReportScope::BindCondition(query, where);
    query.Execute();
    while (query.Fetch()) {
        space.recycleBin.push_back(
            RecycleBinSpace{query.ToString(0), query.ToString(1), query.ToInt(2), Bytes(query, 3)});
    }
}

// A file belongs to a tablespace, not to a schema: only the tablespaces field applies to it.
void ReadFiles(OraMetaDict::DictionarySession& session, const ReclaimLimits& limits,
               const ReportScope::Scope& scope, ReclaimableSpace& space)
{
    const ReportScope::SqlCondition where = ReportScope::ScopeCondition(
        ReportScope::TablespacesOf(scope), ReportScope::ScopeColumns{"", "", "f.tablespace_name", ""});
    OraMetaDict::DictionaryQuery query(session, FileQuery(where));
    ReportScope::BindCondition(query, where);
    query.Execute();
    while (query.Fetch()) {
        const ShrinkableFile file{query.ToString(0), query.ToString(1), Bytes(query, 2),
                                  RoundUpToMegabyte(Bytes(query, 3))};
        if (file.bytes >= file.minimumBytes + limits.minimumFileGainBytes) {
            space.files.push_back(file);
        }
    }
}

// Columns of the segment query, from the space management of the tablespace on.
constexpr int SpaceManagementColumn = 6;
constexpr int RowMovementColumn = 7;
constexpr int CompressionColumn = 8;
constexpr int LongColumnsColumn = 9;
constexpr int BlockingIndexesColumn = 10;

// The restrictions of SHRINK SPACE that the dictionary shows; the server reports the rarer ones (ON COMMIT
// materialized views, for one) when the statement runs.
std::string ShrinkObstacle(const OraMetaDict::DictionaryQuery& query)
{
    if (query.ToString(SpaceManagementColumn) != "AUTO") {
        return "manual segment space management";
    }
    if (query.ToInt(LongColumnsColumn) > 0) {
        return "LONG column";
    }
    if (query.ToInt(BlockingIndexesColumn) > 0) {
        return "function-based, domain or bitmap join index";
    }
    if (query.ToString(CompressionColumn) == "ENABLED") {
        return "compressed table";
    }
    return {};
}

void SetAction(const OraMetaDict::DictionaryQuery& query, OCI8::EServerVersion version,
               ReclaimableSegment& segment)
{
    if (segment.type == "INDEX") {
        segment.action = SegmentAction::ShrinkIndex;
        return;
    }
    segment.rowMovementEnabled = query.ToString(RowMovementColumn) == "ENABLED";
    segment.shrinkObstacle = ShrinkObstacle(query);
    if (segment.shrinkObstacle.empty()) {
        segment.action = SegmentAction::ShrinkTable;
        return;
    }
    if (query.ToInt(LongColumnsColumn) > 0) {
        segment.action = SegmentAction::CopyOnly;
        return;
    }
    // MOVE ONLINE came with 12.2, which the server version does not tell apart from 12.1.
    segment.action =
        version >= OCI8::esvServer19X ? SegmentAction::MoveTableOnline : SegmentAction::MoveTable;
}

void ReadSegments(OraMetaDict::DictionarySession& session, const ReclaimLimits& limits,
                  const ReportScope::Scope& scope, ReclaimableSpace& space)
{
    const OCI8::EServerVersion version = session.GetVersion();
    const ReportScope::SqlCondition where = ReportScope::ScopeCondition(
        scope, ReportScope::DefineTarget(ReportScope::ScopeTarget::Segments, version).columns);
    OraMetaDict::DictionaryQuery query(session, SegmentQuery(version, space.mode, where));
    query.Bind("min_bytes", std::to_string(limits.minimumSegmentBytes));
    ReportScope::BindCondition(query, where);
    query.Execute();
    while (query.Fetch()) {
        constexpr int UsedColumn = 5;
        if (query.IsNull(UsedColumn)) {
            ++space.segmentsNotMeasured;
            continue;
        }
        ReclaimableSegment segment;
        segment.owner = query.ToString(0);
        segment.name = query.ToString(1);
        segment.type = query.ToString(2);
        segment.tablespace = query.ToString(3);
        segment.bytes = Bytes(query, 4);
        const std::uint64_t used = Bytes(query, UsedColumn);
        segment.reclaimableBytes = segment.bytes > used ? segment.bytes - used : 0;
        if (segment.reclaimableBytes * Percent <
            segment.bytes * static_cast<std::uint64_t>(limits.minimumReclaimablePercent)) {
            continue;
        }
        SetAction(query, version, segment);
        space.segments.push_back(segment);
    }
    std::stable_sort(space.segments.begin(), space.segments.end(),
                     [](const ReclaimableSegment& left, const ReclaimableSegment& right) {
                         return left.reclaimableBytes > right.reclaimableBytes;
                     });
}

} // namespace

ReclaimableSpace ReadReclaimableSpace(OraMetaDict::DictionarySession& session, CheckMode mode,
                                      const ReclaimLimits& limits, const ReportScope::Scope& scope)
{
    ReclaimableSpace space;
    // A function in the WITH clause, which the full measure needs, came with 12c.
    space.mode = session.GetVersion() >= OCI8::esvServer12X ? mode : CheckMode::Quick;
    ReadRecycleBin(session, scope, space);
    ReadSegments(session, limits, scope, space);
    ReadFiles(session, limits, scope, space);
    return space;
}

} // namespace SpaceTools
