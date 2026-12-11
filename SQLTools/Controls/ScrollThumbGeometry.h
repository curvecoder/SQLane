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

// The thumb of the thin scroll bars SQLane Hub draws over the tree and the list of sessions, added on
// 2026-12-11. The ranges follow SCROLLINFO: positions run from min to max - page + 1, so the last page
// shows max; a control whose content fits in one page has nothing to scroll.

#pragma once

namespace ScrollThumbGeometry {
struct ScrollRange {
    int min;
    int max;
    int page;
    int pos;
};

// The track the thumb runs along, in pixels, and the shortest thumb drawn on it, so that the thumb stays
// easy to grab on a long list.
struct Track {
    int length;
    int minThumbLength;
};

struct ThumbSpan {
    int start;
    int length;
};

// Where the thumb lies along the track.
ThumbSpan ThumbOnTrack(const ScrollRange& range, const Track& track);

// The position that puts the thumb at thumbStart on the track, as when it is dragged there; a start
// past either end gives the first or the last position.
int PositionForThumb(const ScrollRange& range, const Track& track, int thumbStart);
} // namespace ScrollThumbGeometry
