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
#ifndef __DisplayFormatting_h__
#define __DisplayFormatting_h__

#include <string>

namespace SqlValues
{
    using std::string;

    void date_c_to_oracle (const char* from, string& to);
    void date_oracle_to_c (const char* from, string& to);

#ifdef _AFX
    void filetime_to_string (FILETIME& filetime, CString& str);
    void format_number (CString& str, unsigned int number, const wchar_t* units, bool noZero);
#endif//_AFX

    string print_time (double seconds);

} // END namespace SqlValues

#endif//__DisplayFormatting_h__
