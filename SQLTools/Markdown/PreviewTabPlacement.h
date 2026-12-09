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

// Where the tab of a Markdown preview goes in the tab bar of the editor: right after the tab of its document.
// A new tab is added at the end of the bar, and a report run again closes and reopens its editor tab, which
// then comes after the preview; without this placement the preview stood at the far right, then moved one
// place to the left at the first "Refresh data".

#pragma once

#include <optional>

namespace MarkdownPreview {

// The index to move the preview tab to, given its index and that of its document's tab in the same bar;
// nothing when it already follows the document.
[[nodiscard]] std::optional<int> PreviewTabDestination(int previewIndex, int documentIndex);

} // namespace MarkdownPreview
