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

// The page the Markdown preview shows, added on 2026-12-08 (roadmap item 12): md4c turns the text into HTML,
// and the page around it carries its own style sheet and a policy that lets nothing run or load.

#pragma once

#include <cstdint>
#include <string>

namespace Markdown {

enum class PageTheme : std::uint8_t { Light, Dark };

// A whole HTML page in UTF-8, titled title, for markdown, itself UTF-8, in the GitHub dialect (tables,
// strike-through, task lists, autolinks). HTML written in the text is shown as text: a report quotes object
// names and SQL that the database holds, and none of it may become markup.
[[nodiscard]] std::string RenderMarkdownPage(const std::string& title, PageTheme theme,
                                             const std::string& markdown);

// The theme that matches the editor's text background, a Windows COLORREF (0x00BBGGRR).
[[nodiscard]] PageTheme ThemeForBackground(std::uint32_t colorRef);

} // namespace Markdown
