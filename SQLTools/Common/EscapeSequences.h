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
#ifndef __EscapeSequences_h__
#define __EscapeSequences_h__

#include <string>

namespace Common
{
    using std::string;
    using std::wstring;

    void to_printable_str (const char* from, string& to);
    void to_printable_str (const char* from, wstring& to);

    void to_unprintable_str (const char* from, string& to, bool skipEscDgt = false);
    void to_unprintable_str (const char* from, wstring& to, bool skipEscDgt = false);

} // END namespace Common

#endif//__EscapeSequences_h__
