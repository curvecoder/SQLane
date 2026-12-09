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

#include "Markdown/PreviewTabPlacement.h"

#include <doctest/doctest.h>

#include <optional>

using MarkdownPreview::PreviewTabDestination;

TEST_CASE("PreviewTabDestination_WhenThePreviewFollowsItsDocument_KeepsIt")
{
    CHECK_FALSE(PreviewTabDestination(3, 2).has_value());
}

TEST_CASE("PreviewTabDestination_WhenThePreviewIsFurtherRight_MovesItAfterTheDocument")
{
    CHECK(PreviewTabDestination(5, 1) == std::optional<int>{2});
}

// The reopened editor tab comes last, after its preview: once the preview is taken out, the document sits
// one place to the left, and the preview goes where the document was.
TEST_CASE("PreviewTabDestination_WhenThePreviewIsLeftOfItsDocument_MovesItAfterTheDocument")
{
    CHECK(PreviewTabDestination(2, 3) == std::optional<int>{3});
    CHECK(PreviewTabDestination(0, 4) == std::optional<int>{4});
}
