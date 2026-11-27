/*
    Copyright (C) 2002 Aleksey Kochetov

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

#include <cstddef>
#include <string>
#include <string_view>

// Rewrites of one line of text behind the editor's case, justification and trimming commands. A blank is a
// space or a tab; the line holds no line break.
namespace OpenEditor {

[[nodiscard]] std::wstring ToLowerCase(std::wstring_view text);
[[nodiscard]] std::wstring ToUpperCase(std::wstring_view text);
// Each letter that follows a letter is lowered, every other character is raised.
[[nodiscard]] std::wstring Capitalize(std::wstring_view text);
[[nodiscard]] std::wstring InvertCase(std::wstring_view text);

// The leading blanks move to the end; a text of blanks only is returned as is.
[[nodiscard]] std::wstring JustifyLeft(std::wstring_view text);
// The text without its surrounding blanks, centred in width columns (the extra column goes to the right);
// a text of blanks only is centred untrimmed, a text wider than width is only trimmed.
[[nodiscard]] std::wstring JustifyCenter(std::wstring_view text, std::size_t width);
// The trailing blanks move to the front, then the text is padded on the left up to width.
[[nodiscard]] std::wstring JustifyRight(std::wstring_view text, std::size_t width);

// A text of blanks only becomes empty.
[[nodiscard]] std::wstring TrimLeadingBlanks(std::wstring_view text);
[[nodiscard]] std::wstring TrimTrailingBlanks(std::wstring_view text);
// The trailing blanks go and each inner run of white space shrinks to its first character; the leading
// white space stays.
[[nodiscard]] std::wstring CollapseSpaces(std::wstring_view text);

} // namespace OpenEditor
