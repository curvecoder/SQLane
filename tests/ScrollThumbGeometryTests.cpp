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

#include <doctest/doctest.h>

using ScrollThumbGeometry::PositionForThumb;
using ScrollThumbGeometry::ScrollRange;
using ScrollThumbGeometry::ThumbOnTrack;
using ScrollThumbGeometry::Track;

TEST_CASE("ThumbOnTrack_WhenContentFitsInOnePage_FillsTheTrack")
{
    const ScrollRange range{0, 9, 10, 0};

    const auto thumb = ThumbOnTrack(range, Track{200, 20});

    CHECK(thumb.start == 0);
    CHECK(thumb.length == 200);
}

TEST_CASE("ThumbOnTrack_WhenAtFirstAndLastPosition_TouchesEachEnd")
{
    const ScrollRange first{0, 99, 25, 0};
    const ScrollRange last{0, 99, 25, 75};

    const auto top = ThumbOnTrack(first, Track{200, 20});
    const auto bottom = ThumbOnTrack(last, Track{200, 20});

    CHECK(top.start == 0);
    CHECK(top.length == 50);
    CHECK(bottom.start == 150);
    CHECK(bottom.length == 50);
}

TEST_CASE("ThumbOnTrack_WhenPageIsTinyAgainstTheRange_KeepsTheMinimumLength")
{
    const ScrollRange range{0, 9999, 10, 0};

    const auto thumb = ThumbOnTrack(range, Track{200, 20});

    CHECK(thumb.length == 20);
}

TEST_CASE("ThumbOnTrack_WhenRangeDoesNotStartAtZero_PlacesTheThumbFromMin")
{
    const ScrollRange range{10, 109, 50, 35};

    const auto thumb = ThumbOnTrack(range, Track{100, 10});

    CHECK(thumb.length == 50);
    CHECK(thumb.start == 25);
}

TEST_CASE("PositionForThumb_WhenThumbIsDraggedMidway_ReturnsTheMiddlePosition")
{
    const ScrollRange range{0, 99, 25, 0};

    CHECK(PositionForThumb(range, Track{200, 20}, 75) == 38);
    CHECK(PositionForThumb(range, Track{200, 20}, 150) == 75);
}

TEST_CASE("PositionForThumb_WhenThumbGoesPastEitherEnd_ClampsToFirstOrLastPosition")
{
    const ScrollRange range{10, 109, 50, 35};

    CHECK(PositionForThumb(range, Track{100, 10}, -40) == 10);
    CHECK(PositionForThumb(range, Track{100, 10}, 500) == 60);
}

TEST_CASE("PositionForThumb_WhenContentFitsInOnePage_ReturnsMin")
{
    const ScrollRange range{0, 9, 10, 0};

    CHECK(PositionForThumb(range, Track{200, 20}, 50) == 0);
}
