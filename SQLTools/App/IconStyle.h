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

#include <array>
#include <cstdint>
#include <string_view>

// The look of the application's own icons, chosen in Tools > Settings and applied at the next start.
// No MFC, so it is tested offline; App/ToolbarImageList.cpp reads the setting once and every strip of
// icons asks this file which of its bitmaps to load.
enum class IconStyle : std::uint8_t {
    Colour,       // two tones: pale fill and dark outline in the colour of the function family (the default)
    ColourStrong, // fill in the full colour of the family, grey outline
    Monochrome,   // grey outline alone, as before the colour
};

inline constexpr std::array<IconStyle, 3> kIconStyles{IconStyle::Colour, IconStyle::ColourStrong,
                                                      IconStyle::Monochrome};

// The text of the style in the settings file and in the drop-down of the settings page.
std::string_view IconStyleName(IconStyle style);

// The style a name from the settings file stands for, ignoring case. A name no style carries (a file
// written by another version, an edited value) gives the default style rather than an error, so that the
// application still starts.
IconStyle ParseIconStyle(std::string_view name);

// The bitmap of one strip of icons in each style.
struct IconBitmapIds {
    unsigned colour;
    unsigned colourStrong;
    unsigned monochrome;
};

unsigned IconBitmapId(const IconBitmapIds& ids, IconStyle style);
