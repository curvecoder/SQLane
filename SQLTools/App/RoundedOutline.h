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

// The outline of a rectangle with rounded corners, added on 2026-12-08 (roadmap item 7, Windows 11 look): the
// toolbar highlight and the tabs are drawn with it. It is computed apart from the drawing, as the four
// corners that a GDI+ path joins with straight lines, so that its geometry is tested without Windows.

#pragma once

#include <array>
#include <cstdint>

namespace RoundedOutline {

// Pixel edges, right and bottom excluded, as in a Windows RECT.
struct Box {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
};

enum class Corners : std::uint8_t { All, Top, Bottom };

// A quarter circle in the square of side diameter at (left, top), starting at startAngle degrees clockwise
// from the x axis and sweeping 90 degrees; with a diameter of 0, the point (left, top).
struct Corner {
    int left = 0;
    int top = 0;
    int diameter = 0;
    int startAngle = 0;
};

// The radius that fits the box: at most half its shorter side, and 0 for an empty box.
[[nodiscard]] int FitRadius(const Box& box, int radius);

// The four corners clockwise from the top left one; the corners left out of `rounded` stay square.
[[nodiscard]] std::array<Corner, 4> Outline(const Box& box, int radius, Corners rounded);

} // namespace RoundedOutline
