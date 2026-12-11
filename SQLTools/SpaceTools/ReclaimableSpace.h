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

// The space a database could give back, added on 2026-12-07 (roadmap item 3, reclaimable space): the recycle
// bin, the segments much larger than their rows, and the data files larger than their last used block. The
// user chose that the tool proposes statements in a script and never runs them.

#pragma once

#include "HealthCheck/Finding.h"
#include "MetaDictionary/DictionarySession.h"
#include "ReportScope/ReportScope.h"

#include <cstdint>
#include <string>
#include <vector>

namespace SpaceTools {

// Set in Tools > Settings > Administration, and restated in the script.
struct ReclaimLimits {
    static constexpr std::uint64_t Megabyte = 1024ULL * 1024ULL;
    // Smaller segments are not looked at: the measure costs more than they could give back.
    std::uint64_t minimumSegmentBytes = 10 * Megabyte;
    int minimumReclaimablePercent = 20;
    std::uint64_t minimumFileGainBytes = 10 * Megabyte;
};

// The limits as the settings hold them, sizes in megabytes.
struct ReclaimSettings {
    int minimumSegmentMegabytes = 0;
    int minimumReclaimablePercent = 0;
    int minimumFileGainMegabytes = 0;
};

// A value out of its range, from a settings file edited by hand, keeps its default rather than making the
// search look at every segment or at none.
inline ReclaimLimits ReclaimLimitsFromSettings(const ReclaimSettings& settings)
{
    constexpr int MaximumMegabytes = 1024 * 1024;
    ReclaimLimits limits;
    if (settings.minimumSegmentMegabytes >= 1 && settings.minimumSegmentMegabytes <= MaximumMegabytes) {
        limits.minimumSegmentBytes =
            static_cast<std::uint64_t>(settings.minimumSegmentMegabytes) * ReclaimLimits::Megabyte;
    }
    if (settings.minimumReclaimablePercent >= 1 && settings.minimumReclaimablePercent <= 99) {
        limits.minimumReclaimablePercent = settings.minimumReclaimablePercent;
    }
    if (settings.minimumFileGainMegabytes >= 1 && settings.minimumFileGainMegabytes <= MaximumMegabytes) {
        limits.minimumFileGainBytes =
            static_cast<std::uint64_t>(settings.minimumFileGainMegabytes) * ReclaimLimits::Megabyte;
    }
    return limits;
}

struct RecycleBinSpace {
    std::string owner;
    std::string tablespace;
    int objects = 0;
    std::uint64_t bytes = 0;
};

// How a segment gives its space back. SHRINK SPACE works in place and online but has restrictions; MOVE
// ONLINE (19c) rebuilds the table and keeps its indexes valid; a plain MOVE leaves them unusable. A table
// with a LONG column refuses both (ORA-00997): only a copy of its rows gives the space back, which the script
// explains without a statement.
enum class SegmentAction : std::uint8_t { ShrinkTable, MoveTableOnline, MoveTable, ShrinkIndex, CopyOnly };

struct ReclaimableSegment {
    std::string owner;
    std::string name;
    std::string type;
    std::string tablespace;
    std::uint64_t bytes = 0;
    std::uint64_t reclaimableBytes = 0;
    SegmentAction action = SegmentAction::ShrinkTable;
    // A shrink needs row movement; the script enables it for the shrink only when it was disabled.
    bool rowMovementEnabled = false;
    // Why a table cannot be shrunk, empty when it can.
    std::string shrinkObstacle;
};

struct ShrinkableFile {
    std::string fileName;
    std::string tablespace;
    std::uint64_t bytes = 0;
    // The end of the last used block, rounded up to the megabyte: the smallest size RESIZE accepts.
    std::uint64_t minimumBytes = 0;
};

struct ReclaimableSpace {
    // Full measures the segments with DBMS_SPACE, exactly; quick estimates the tables from their optimizer
    // statistics and leaves the indexes out. Full needs 12c (a function in the WITH clause): an older server
    // gets quick, which this field then says.
    HealthCheck::CheckMode mode = HealthCheck::CheckMode::Quick;
    std::vector<RecycleBinSpace> recycleBin;
    // Most reclaimable first.
    std::vector<ReclaimableSegment> segments;
    std::vector<ShrinkableFile> files;
    // Segments above the minimum size that could not be measured: no statistics in quick mode; in full mode,
    // no privilege on another schema or manual segment space management.
    int segmentsNotMeasured = 0;
};

// Reads the recycle bin, the segments and the data files. A server error on a dictionary view propagates.
[[nodiscard]] ReclaimableSpace ReadReclaimableSpace(OraMetaDict::DictionarySession& session,
                                                    HealthCheck::CheckMode mode, const ReclaimLimits& limits,
                                                    const ReportScope::Scope& scope = {});

} // namespace SpaceTools
