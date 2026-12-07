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

#include "App/IconStyle.h"

#include <doctest/doctest.h>

#include <string_view>

TEST_CASE("ParseIconStyle_WhenNameIsColour_ReturnsColour")
{
    CHECK(ParseIconStyle("Colour") == IconStyle::Colour);
}

TEST_CASE("ParseIconStyle_WhenNameIsColourStrong_ReturnsColourStrong")
{
    CHECK(ParseIconStyle("Colour (strong)") == IconStyle::ColourStrong);
}

TEST_CASE("ParseIconStyle_WhenNameIsMonochrome_ReturnsMonochrome")
{
    CHECK(ParseIconStyle("Monochrome") == IconStyle::Monochrome);
}

TEST_CASE("ParseIconStyle_WhenCaseDiffers_ReturnsTheMatchingStyle")
{
    CHECK(ParseIconStyle("MONOCHROME") == IconStyle::Monochrome);
    CHECK(ParseIconStyle("colour (STRONG)") == IconStyle::ColourStrong);
}

TEST_CASE("ParseIconStyle_WhenNameIsUnknown_ReturnsColour")
{
    CHECK(ParseIconStyle("Sepia") == IconStyle::Colour);
}

TEST_CASE("ParseIconStyle_WhenNameIsEmpty_ReturnsColour")
{
    CHECK(ParseIconStyle("") == IconStyle::Colour);
}

TEST_CASE("ParseIconStyle_WhenNameOnlyStartsLikeAStyle_ReturnsColour")
{
    CHECK(ParseIconStyle("Monochrome ") == IconStyle::Colour);
    CHECK(ParseIconStyle("Colour (strong") == IconStyle::Colour);
}

TEST_CASE("IconStyleName_ForEachStyle_ParsesBackToThatStyle")
{
    for (const IconStyle style : kIconStyles) {
        CHECK(ParseIconStyle(IconStyleName(style)) == style);
    }
}

TEST_CASE("IconStyleName_ForEachStyle_ReturnsADistinctNonEmptyName")
{
    CHECK(IconStyleName(IconStyle::Colour) == std::string_view{"Colour"});
    CHECK(IconStyleName(IconStyle::ColourStrong) == std::string_view{"Colour (strong)"});
    CHECK(IconStyleName(IconStyle::Monochrome) == std::string_view{"Monochrome"});
}

TEST_CASE("IconBitmapId_ForEachStyle_ReturnsTheBitmapOfThatStyle")
{
    const IconBitmapIds ids{10, 20, 30};

    CHECK(IconBitmapId(ids, IconStyle::Colour) == 10U);
    CHECK(IconBitmapId(ids, IconStyle::ColourStrong) == 20U);
    CHECK(IconBitmapId(ids, IconStyle::Monochrome) == 30U);
}
