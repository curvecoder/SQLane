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

#include <bitset>
#include <string_view>
#include <vector>

namespace OpenEditor {

// The characters that end a word in the editor: word moves and selection, highlighting, undo grouping,
// tokenizing for display. Set always adds the four blanks, so that a word never runs through them.
class DelimitersMap {
public:
    DelimitersMap() = default;
    explicit DelimitersMap(std::wstring_view delimiters);

    // Replaces the set with these characters and the four blanks.
    void Set(std::wstring_view delimiters);
    void Add(unsigned int ch);

    // Takes an unsigned int so that a plain char, sign-extended on the way, matches no Latin-1 entry.
    [[nodiscard]] bool operator[](unsigned int ch) const;

private:
    // The highlighter looks up every character it draws: the first 256 are a bit test, the rest a binary
    // search. A sorted vector rather than a std::set, whose move may allocate under MSVC.
    std::bitset<256> m_latin1;
    std::vector<unsigned int> m_others;
};

} // namespace OpenEditor
