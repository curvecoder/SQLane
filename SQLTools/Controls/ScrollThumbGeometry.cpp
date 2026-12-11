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

#include "Controls/ScrollThumbGeometry.h"

#include <algorithm>

namespace ScrollThumbGeometry {
namespace {
int LastPosition(const ScrollRange& range)
{
    return std::max(range.min, range.max - range.page + 1);
}

int ThumbLength(const ScrollRange& range, const Track& track)
{
    const long long count = static_cast<long long>(range.max) - range.min + 1;
    if (range.page <= 0 || count <= range.page) {
        return track.length;
    }
    const auto proportional = static_cast<int>((static_cast<long long>(track.length) * range.page) / count);
    return std::min(track.length, std::max(track.minThumbLength, proportional));
}
} // namespace

ThumbSpan ThumbOnTrack(const ScrollRange& range, const Track& track)
{
    const int length = ThumbLength(range, track);
    const int last = LastPosition(range);
    if (last == range.min) {
        return {0, length};
    }
    const int pos = std::clamp(range.pos, range.min, last);
    const long long freeTrack = track.length - length;
    return {static_cast<int>((freeTrack * (pos - range.min)) / (last - range.min)), length};
}

int PositionForThumb(const ScrollRange& range, const Track& track, int thumbStart)
{
    const int last = LastPosition(range);
    const int freeTrack = track.length - ThumbLength(range, track);
    if (last == range.min || freeTrack <= 0) {
        return range.min;
    }
    const long long start = std::clamp(thumbStart, 0, freeTrack);
    // Rounded to the nearest position, so that a thumb dropped where it already stands does not move.
    return range.min + static_cast<int>(((start * (last - range.min) * 2) + freeTrack) / (2LL * freeTrack));
}
} // namespace ScrollThumbGeometry
