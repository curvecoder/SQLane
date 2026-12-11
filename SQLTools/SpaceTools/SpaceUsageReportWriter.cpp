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

#include "SpaceTools/SpaceUsageReportWriter.h"

#include "HealthCheck/HealthReportWriter.h"
#include "SpaceTools/SpaceUsage.h"
#include "Text/ByteSizeFormatter.h"
#include "Text/MarkdownTableWriter.h"

#include <cmath>
#include <cstdint>
#include <ostream>
#include <string>

namespace SpaceTools {

namespace {

using Text::MarkdownAlignment;
using Text::MarkdownColumn;

constexpr long double TenthsOfPercent = 1000.0L;

std::string ContentsText(const TablespaceSpace& tablespace)
{
    std::string text;
    switch (tablespace.contents) {
    case TablespaceContents::Undo:
        text = "Undo";
        break;
    case TablespaceContents::Temporary:
        text = "Temporary";
        break;
    case TablespaceContents::Permanent:
        text = "Permanent";
        break;
    }
    return tablespace.bigfile ? text + ", bigfile" : text;
}

// "-" for a tablespace without files, whose maximum is 0.
std::string ShareOfMaximum(const TablespaceSpace& tablespace)
{
    if (tablespace.maxBytes == 0) {
        return "-";
    }
    const long double share = TenthsOfPercent * static_cast<long double>(tablespace.usedBytes) /
                              static_cast<long double>(tablespace.maxBytes);
    return Text::FormatTenths(static_cast<std::uint64_t>(std::llround(share))) + " %";
}

std::string SegmentText(const SegmentSpace& segment)
{
    std::string text = segment.owner + "." + segment.name;
    if (!segment.partition.empty()) {
        text += ":" + segment.partition;
    }
    if (!segment.lobColumn.empty()) {
        text += " (" + segment.lobColumn + ")";
    }
    return text;
}

void WriteHeader(std::ostream& out, const HealthCheck::ReportContext& context)
{
    out << "# Space usage: " << context.database << " (" << context.version;
    if (!context.container.empty()) {
        out << ", container " << context.container;
    }
    out << ")\n\nGenerated on " << context.generatedAt << " by " << context.product << ", account "
        << context.account << ".\n\n";
    for (const std::string& line : context.scope) {
        out << "Scope: " << line << "\n";
    }
    if (!context.scope.empty()) {
        out << "\n";
    }
}

void WriteTablespaces(std::ostream& out, const SpaceUsage& usage)
{
    out << "## Tablespaces\n\n";
    if (usage.tablespaces.empty()) {
        out << "No tablespace.\n\n";
        return;
    }
    Text::MarkdownTableWriter table(out, {MarkdownColumn{"Tablespace"}, MarkdownColumn{"Contents"},
                                          MarkdownColumn{"Allocated", MarkdownAlignment::Right},
                                          MarkdownColumn{"Used", MarkdownAlignment::Right},
                                          MarkdownColumn{"Free", MarkdownAlignment::Right},
                                          MarkdownColumn{"Maximum size", MarkdownAlignment::Right},
                                          MarkdownColumn{"Used of maximum", MarkdownAlignment::Right}});
    table.WriteHeader();
    for (const TablespaceSpace& tablespace : usage.tablespaces) {
        const std::uint64_t free = tablespace.allocatedBytes > tablespace.usedBytes
                                       ? tablespace.allocatedBytes - tablespace.usedBytes
                                       : 0;
        table.WriteRow({tablespace.name, ContentsText(tablespace),
                        Text::FormatByteSize(tablespace.allocatedBytes),
                        Text::FormatByteSize(tablespace.usedBytes), Text::FormatByteSize(free),
                        Text::FormatByteSize(tablespace.maxBytes), ShareOfMaximum(tablespace)});
    }
    out << "\nFree is the allocated space not in use; the maximum size includes the growth autoextend "
           "allows. "
           "Undo counts its expired extents as used, though Oracle reuses them, and the free space of a "
           "permanent tablespace includes the recycle bin.\n\n";
}

void WriteSchemas(std::ostream& out, const SpaceUsage& usage)
{
    out << "## Schemas\n\n";
    if (usage.schemas.empty()) {
        out << "No segment.\n\n";
        return;
    }
    Text::MarkdownTableWriter table(out, {MarkdownColumn{"Schema"},
                                          MarkdownColumn{"Segments", MarkdownAlignment::Right},
                                          MarkdownColumn{"Size", MarkdownAlignment::Right}});
    table.WriteHeader();
    int maintainedSchemas = 0;
    int maintainedSegments = 0;
    std::uint64_t maintainedBytes = 0;
    for (const SchemaSpace& schema : usage.schemas) {
        if (schema.oracleMaintained) {
            ++maintainedSchemas;
            maintainedSegments += schema.segments;
            maintainedBytes += schema.bytes;
            continue;
        }
        table.WriteRow({schema.owner, std::to_string(schema.segments), Text::FormatByteSize(schema.bytes)});
    }
    if (maintainedSchemas > 0) {
        table.WriteRow({"Oracle-maintained schemas (" + std::to_string(maintainedSchemas) + ")",
                        std::to_string(maintainedSegments), Text::FormatByteSize(maintainedBytes)});
    }
    out << "\n";
}

void WriteLargestSegments(std::ostream& out, const SpaceUsage& usage)
{
    out << "## Largest segments\n\n";
    if (usage.largestSegments.empty()) {
        out << "No segment.\n";
        return;
    }
    out << "The " << usage.largestSegments.size() << " largest segments, partitions apart.\n\n";
    Text::MarkdownTableWriter table(out, {MarkdownColumn{"Segment"}, MarkdownColumn{"Type"},
                                          MarkdownColumn{"Tablespace"},
                                          MarkdownColumn{"Size", MarkdownAlignment::Right}});
    table.WriteHeader();
    for (const SegmentSpace& segment : usage.largestSegments) {
        table.WriteRow(
            {SegmentText(segment), segment.type, segment.tablespace, Text::FormatByteSize(segment.bytes)});
    }
}

} // namespace

void WriteSpaceUsageReport(std::ostream& out, const HealthCheck::ReportContext& context,
                           const SpaceUsage& usage)
{
    WriteHeader(out, context);
    WriteTablespaces(out, usage);
    WriteSchemas(out, usage);
    WriteLargestSegments(out, usage);
}

} // namespace SpaceTools
