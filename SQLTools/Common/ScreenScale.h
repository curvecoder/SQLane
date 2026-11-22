/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2020 Aleksey Kochetov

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

#pragma once

// The screen's scale (1.0 at 96 dpi). The application is system DPI aware, so it does not change while
// the application runs.
double ScreenScale();

// A length drawn in pixels for 100 %, at the screen's scale. Fonts already follow the screen's dpi;
// margins, gutters and insets laid out around their text have to follow it too, or they shrink
// relative to it as the scale grows.
int ScaleToScreen(int pixels);
