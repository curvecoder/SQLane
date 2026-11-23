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

namespace Common {

// Oracle alternative quoting: q'X ... X' and nq'X ... X'.
//
// Several independent scanners have to agree on where such a literal ends: the script splitter, the
// editor highlighter, the multiline-quotes storage scanner and the formatter's tokeniser. This one
// function is the single source of that rule so that they cannot drift apart.
//
// The opening delimiter X terminates the literal on its own, except for the four paired brackets, where
// Oracle terminates on the matching closer instead: q'[it''s fine]' ends at "]'" and not at the embedded
// quote.
//
// Returns 0 when X cannot delimit a q-literal at all (whitespace, or the quote character itself), so that
// a caller can reject the construct and read an identifier followed by an ordinary string, rather than
// enter a state that could never be closed.
wchar_t q_closer_for(wchar_t open);
char q_closer_for(char open);

} // namespace Common
