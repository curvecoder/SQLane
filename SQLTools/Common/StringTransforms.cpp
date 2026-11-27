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

#include "stdafx.h"
#include <string>
#include <wctype.h>   // iswspace for is_blank_line
#include "StringTransforms.h"
#include "MyUtf.h"
#include "Substitutor.h"

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#define new DEBUG_NEW
#endif

namespace Common
{
    using namespace std;

    void trim_symmetric (string& str, const char* skip)
    {
        if (!str.empty()) {
            string::size_type beg = str.find_first_not_of(skip);
            string::size_type end = str.find_last_not_of(skip);

            if (beg != string::npos || end != string::npos) {
                if (string::npos == beg) beg = 0;
                if (string::npos == end) end = str.size();
                str = str.substr(beg, end - beg + 1);
            }
        }
    }

    void trim_symmetric (wstring& str, const wchar_t* skip )
    {
        if (!str.empty()) {
            auto beg = str.find_first_not_of(skip);
            auto end = str.find_last_not_of(skip);

            if (beg != wstring::npos || end != wstring::npos) {
                if (wstring::npos == beg) beg = 0;
                if (wstring::npos == end) end = str.size();
                str = str.substr(beg, end - beg + 1);
            }
        }
    }

    string sub_str (const string& text, int startLine, int startCol, int length)
    {
        string::const_iterator it = text.begin();
        for (int line = 0, col = 0; it != text.end(); ++it, col++)
        {
            if (line == startLine && col == startCol)
                return string(it, length != -1 ? it + length : text.end());
            else if (*it == '\n') 
                { col = -1; line++; }
        }
        return string();
    }

    string sub_str (const string& text, int startLine, int startCol, int endLine, int endCol)
    {
        string buffer;
        string::const_iterator it = text.begin();
        for (int line = 0, col = 0; !(line == endLine && col == endCol) && it != text.end(); ++it, col++)
        {
            if ((line > startLine) || (line == startLine && col >= startCol))
                buffer += *it;
            
            if (*it == '\n') 
                { col = -1; line++; }
        }
        return buffer;
    }

    void to_upper_str (const char* from, string& _to)
    {
        string to;
        for (const char* ptr = from; ptr && *ptr; ptr++)
            to += toupper(*ptr);
        _to = to;
    }

    void to_upper_str (const wchar_t* from, wstring& _to)
    {
        wstring to;
        for (const wchar_t* ptr = from; ptr && *ptr; ptr++)
            to += (wchar_t)towupper(*ptr);
        _to = to;
    }

    void to_lower_str (const char* from, string& _to)
    {
        string to;
        for (const char* ptr = from; ptr && *ptr; ptr++)
            to += tolower(*ptr);
        _to = to;
    }

    void make_safe_filename (const char* from, string& to)
    {
        Substitutor subst;
        subst.AddPair("\\","%5c");
        subst.AddPair("/","%2f");
        subst.AddPair(":","%3a");
        subst.AddPair("*","%2a");
        subst.AddPair("?","%3f");
        subst.AddPair("\"","%22");
        subst.AddPair("<","%3c");
        subst.AddPair(">","%3e");
        subst.AddPair("|","%7c");
        subst << from;
        to = subst.GetResult();
    }

    void make_safe_filename (const wchar_t* from, wstring& to)
    {
        string _to;
        make_safe_filename(str(from).c_str(), _to);
        to = wstr(_to);
    }

#ifdef _AFX
    void make_safe_filename (const char* from, CString& to)
    {
        string _to;
        make_safe_filename(from, _to);
        to = wstr(_to).c_str();
    }

    void make_safe_filename (const wchar_t* from, CString& to)
    {
        string _to;
        make_safe_filename(str(from).c_str(), _to);
        to = wstr(_to).c_str();
    }
#endif//_AFX

    bool is_blank_line (const char *str, const int len)
    {
        if (!str) return true;

        for (int i = 0; i < len; i++)
            if (!isspace(*(str + i)))
                return false;

        return true;
    }

    bool is_blank_line (const wchar_t *str, const int len)
    {
        if (!str) return true;

        for (int i = 0; i < len; i++)
            if (!iswspace(*(str + i)))
                return false;

        return true;
    }

    bool get_line (const wchar_t* str, int len, int& position, std::wstring& line, bool& cr)
    {
        bool retVal = false;
    
        line.erase();
        cr = false;

        while (position < len && str[position])
        {
            retVal = true;

            switch (str[position])
            {
            case '\r':
                if (position + 1 < len &&  str[position + 1] == '\n') 
                    position++;
            case '\n':
                position++;
                cr = true;
                break;
            }

            if (cr) break;

            line += str[position++];
        }

        return retVal;
    }

}// END namespace Common
