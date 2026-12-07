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

#include "SpaceTools/ReclaimScriptWriter.h"

#include "HealthCheck/Finding.h"
#include "HealthCheck/HealthReportWriter.h"
#include "SpaceTools/ReclaimableSpace.h"
#include "Text/ByteSizeFormatter.h"

#include <cstddef>
#include <cstdint>
#include <numeric>
#include <ostream>
#include <string>

namespace SpaceTools {

namespace {

using HealthCheck::CheckMode;

// Dictionary names are quoted as they are stored, so that a mixed-case or reserved name stays one name.
std::string Quoted(const std::string& name)
{
    return "\"" + name + "\"";
}

std::string QualifiedName(const std::string& owner, const std::string& name)
{
    return Quoted(owner) + "." + Quoted(name);
}

std::string Counted(std::size_t count, const std::string& noun)
{
    return std::to_string(count) + " " + noun + (count == 1 ? "" : "s");
}

// A file name is a string literal, in which a quote is doubled.
std::string FileLiteral(const std::string& fileName)
{
    std::string literal = "'";
    for (const char character : fileName) {
        literal += character;
        if (character == '\'') {
            literal += '\'';
        }
    }
    return literal + "'";
}

void WriteHeader(std::ostream& out, const HealthCheck::ReportContext& context, const ReclaimableSpace& space,
                 const ReclaimLimits& limits)
{
    out << "-- Reclaimable space: " << context.database << " (" << context.version;
    if (!context.container.empty()) {
        out << ", container " << context.container;
    }
    out << ")\n-- Generated on " << context.generatedAt << " by " << context.product << ", account "
        << context.account << ".\n";
    if (space.mode == CheckMode::Full) {
        out << "-- full mode: tables and indexes measured with DBMS_SPACE.\n";
    } else {
        out << "-- quick mode: tables estimated from their optimizer statistics; indexes are not measured.\n";
    }
    out << "-- Limits: segments of at least " << Text::FormatByteSize(limits.minimumSegmentBytes)
        << " with at least " << limits.minimumReclaimablePercent
        << " % reclaimable; data files with at least " << Text::FormatByteSize(limits.minimumFileGainBytes)
        << " above their last used block.\n"
        << "-- Nothing below has run. Read each statement before running it, and run the steps in their "
           "order.\n\n";
}

void WriteNotMeasured(std::ostream& out, const ReclaimableSpace& space)
{
    if (space.segmentsNotMeasured == 0) {
        return;
    }
    out << "-- " << space.segmentsNotMeasured << " segments could not be measured ("
        << (space.mode == CheckMode::Full
                ? "no privilege on another schema, or manual segment space management"
                : "tables without optimizer statistics")
        << ").\n\n";
}

void WriteRecycleBin(std::ostream& out, const ReclaimableSpace& space)
{
    if (space.recycleBin.empty()) {
        return;
    }
    std::uint64_t bytes = 0;
    int objects = 0;
    for (const RecycleBinSpace& entry : space.recycleBin) {
        bytes += entry.bytes;
        objects += entry.objects;
    }
    out << "-- 1. Recycle bin: " << Text::FormatByteSize(bytes) << " in "
        << Counted(static_cast<std::size_t>(objects), "object")
        << ". A purged object can no longer be restored by FLASHBACK TABLE ... TO BEFORE DROP.\n";
    // SQL*Plus reads a comment after the semicolon as part of the statement: each comment goes on the line
    // before its statement.
    for (const RecycleBinSpace& entry : space.recycleBin) {
        out << "-- " << entry.owner << ": " << Counted(static_cast<std::size_t>(entry.objects), "object")
            << ", " << Text::FormatByteSize(entry.bytes) << "\n"
            << "PURGE TABLESPACE " << Quoted(entry.tablespace) << " USER " << Quoted(entry.owner) << ";\n";
    }
    out << "\n";
}

void WriteTableAction(std::ostream& out, const ReclaimableSegment& segment)
{
    const std::string table = QualifiedName(segment.owner, segment.name);
    switch (segment.action) {
    case SegmentAction::ShrinkTable:
        if (!segment.rowMovementEnabled) {
            out << "ALTER TABLE " << table << " ENABLE ROW MOVEMENT;\n";
        }
        out << "ALTER TABLE " << table << " SHRINK SPACE CASCADE;\n";
        if (!segment.rowMovementEnabled) {
            out << "ALTER TABLE " << table << " DISABLE ROW MOVEMENT;\n";
        }
        break;
    case SegmentAction::MoveTableOnline:
        out << "-- SHRINK SPACE is not possible (" << segment.shrinkObstacle << ")\n"
            << "ALTER TABLE " << table << " MOVE ONLINE;\n";
        break;
    case SegmentAction::MoveTable:
        out << "-- SHRINK SPACE is not possible (" << segment.shrinkObstacle << ")\n"
            << "-- MOVE leaves the indexes of the table unusable: rebuild each of them after it.\n"
            << "ALTER TABLE " << table << " MOVE;\n";
        break;
    case SegmentAction::ShrinkIndex:
        out << "ALTER INDEX " << table << " SHRINK SPACE;\n";
        break;
    case SegmentAction::CopyOnly:
        out << "-- Neither SHRINK SPACE nor MOVE works on a table with a LONG column: only a copy of its "
               "rows "
               "(Data Pump, or CREATE TABLE ... AS SELECT with TO_LOB) gives its space back.\n";
        break;
    }
}

void WriteSegments(std::ostream& out, const ReclaimableSpace& space)
{
    if (space.segments.empty()) {
        return;
    }
    const std::uint64_t bytes = std::accumulate(
        space.segments.begin(), space.segments.end(), std::uint64_t{0},
        [](std::uint64_t sum, const ReclaimableSegment& segment) { return sum + segment.reclaimableBytes; });
    out << "-- 2. Segments: " << Text::FormatByteSize(bytes) << " reclaimable in "
        << Counted(space.segments.size(), "segment") << ".\n"
        << "-- SHRINK SPACE and MOVE change the ROWIDs: save or cancel the edits of a grid opened on the "
           "table "
           "before, and fetch it again after.\n";
    for (const ReclaimableSegment& segment : space.segments) {
        out << "-- " << segment.owner << "." << segment.name << " (" << segment.type << ", "
            << segment.tablespace << "): " << Text::FormatByteSize(segment.reclaimableBytes) << " of "
            << Text::FormatByteSize(segment.bytes) << " reclaimable\n";
        WriteTableAction(out, segment);
    }
    out << "\n";
}

void WriteFiles(std::ostream& out, const ReclaimableSpace& space)
{
    if (space.files.empty()) {
        return;
    }
    const std::uint64_t bytes = std::accumulate(
        space.files.begin(), space.files.end(), std::uint64_t{0},
        [](std::uint64_t sum, const ShrinkableFile& file) { return sum + file.bytes - file.minimumBytes; });
    out << "-- 3. Data files: " << Text::FormatByteSize(bytes) << " above their last used block in "
        << Counted(space.files.size(), "file")
        << ". The first steps can lower the last used block: write this "
        << "script again after steps 1 and 2 to resize further.\n";
    for (const ShrinkableFile& file : space.files) {
        out << "-- " << file.tablespace << ": " << Text::FormatByteSize(file.bytes) << " now\n"
            << "ALTER DATABASE DATAFILE " << FileLiteral(file.fileName) << " RESIZE "
            << file.minimumBytes / ReclaimLimits::Megabyte << "M;\n";
    }
}

} // namespace

void WriteReclaimScript(std::ostream& out, const HealthCheck::ReportContext& context,
                        const ReclaimableSpace& space, const ReclaimLimits& limits)
{
    WriteHeader(out, context, space, limits);
    WriteNotMeasured(out, space);
    if (space.recycleBin.empty() && space.segments.empty() && space.files.empty()) {
        out << "-- Nothing to reclaim above the limits.\n";
        return;
    }
    WriteRecycleBin(out, space);
    WriteSegments(out, space);
    WriteFiles(out, space);
}

} // namespace SpaceTools
