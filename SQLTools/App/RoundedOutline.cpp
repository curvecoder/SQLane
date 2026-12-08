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

#include "App/RoundedOutline.h"

#include <algorithm>
#include <array>

namespace RoundedOutline {

namespace {

// Start angles of the quarter circles, clockwise from the x axis with y pointing down, as GDI+ draws them.
constexpr int TopLeftAngle = 180;
constexpr int TopRightAngle = 270;
constexpr int BottomRightAngle = 0;
constexpr int BottomLeftAngle = 90;

bool RoundsTop(Corners rounded)
{
    return rounded != Corners::Bottom;
}

bool RoundsBottom(Corners rounded)
{
    return rounded != Corners::Top;
}

} // namespace

int FitRadius(const Box& box, int radius)
{
    const int shorterSide = std::min(box.right - box.left, box.bottom - box.top);
    return std::max(0, std::min(radius, shorterSide / 2));
}

std::array<Corner, 4> Outline(const Box& box, int radius, Corners rounded)
{
    const int diameter = 2 * FitRadius(box, radius);
    const int top = RoundsTop(rounded) ? diameter : 0;
    const int bottom = RoundsBottom(rounded) ? diameter : 0;
    return {
        Corner{box.left, box.top, top, TopLeftAngle},
        Corner{box.right - top, box.top, top, TopRightAngle},
        Corner{box.right - bottom, box.bottom - bottom, bottom, BottomRightAngle},
        Corner{box.left, box.bottom - bottom, bottom, BottomLeftAngle},
    };
}

} // namespace RoundedOutline
