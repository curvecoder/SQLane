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
#ifndef __StringTransforms_h__
#define __StringTransforms_h__

#include <string>

namespace Common
{
    using std::string;
    using std::wstring;

    void trim_symmetric (string& str, const char* skip = " \t\n\r");
    void trim_symmetric (wstring& str, const wchar_t* skip = L" \t\n\r");

    void to_upper_str (const char* from, string& to);
    void to_upper_str (const wchar_t* from, wstring& to);

    void to_lower_str (const char* from, string& to);
    void to_lower_str (const wchar_t* from, wstring& to);

    void make_safe_filename (const char* from, string& to);
    void make_safe_filename (const wchar_t* from, wstring& to);
#ifdef _AFX
    void make_safe_filename (const char* from, CString& to);
    void make_safe_filename (const wchar_t* from, CString& to);
#endif//_AFX

    string sub_str (const string& text, int startLine, int startCol, int length = -1);
    string sub_str (const string& text, int startLine, int startCol, int endLine, int endCol);

    bool is_blank_line (const char *str, int len);
    bool is_blank_line (const wchar_t *str, int len);

    bool get_line (const wchar_t* str, int len, int& position, std::wstring& line, bool& cr);

} // END namespace Common

#endif//__StringTransforms_h__
