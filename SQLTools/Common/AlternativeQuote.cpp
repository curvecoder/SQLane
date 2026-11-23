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

#include "Common/AlternativeQuote.h"

#include <cwctype>

namespace Common {

wchar_t q_closer_for(wchar_t open)
{
    switch (open) {
    case L'[':
        return L']';
    case L'{':
        return L'}';
    case L'(':
        return L')';
    case L'<':
        return L'>';
    default:
        break;
    }

    // A quote cannot delimit a q-literal (q''' is not a q-quote), and neither can whitespace, because the
    // delimiter is the character immediately after the opening quote and Oracle takes it verbatim.
    if (open == L'\'' || std::iswspace(static_cast<std::wint_t>(open)) != 0) {
        return L'\0';
    }
    return open;
}

char q_closer_for(char open)
{
    // The script splitter reads narrow text. Widening through unsigned char keeps a byte >= 0x80 from
    // sign-extending into a negative wchar_t; q delimiters are ASCII in practice, so narrowing the answer
    // back loses nothing. Delegating keeps the bracket table in one place.
    return static_cast<char>(q_closer_for(static_cast<wchar_t>(static_cast<unsigned char>(open))));
}

} // namespace Common
