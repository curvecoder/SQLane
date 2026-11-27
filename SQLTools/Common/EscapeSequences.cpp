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
#include "EscapeSequences.h"

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#define new DEBUG_NEW
#endif

namespace Common
{
    using namespace std;

    void to_printable_str (const char* from, string& _to)
    {
        string to;

        for (; from && *from; from++)
        {
            switch (*from)
            {
            case '\a': to += "\\a";  break; // \a Bell (alert) 
            case '\b': to += "\\b";  break; // \b Backspace 
            case '\f': to += "\\f";  break; // \f Formfeed 
            case '\n': to += "\\n";  break; // \n New line 
            case '\r': to += "\\r";  break; // \r Carriage return 
            case '\t': to += "\\t";  break; // \t Horizontal tab 
            case '\v': to += "\\v";  break; // \v Vertical tab 
//            case '\'': to += "\'";   break; // \' Single quotation mark 
//            case '\"': to += "\"";   break; // \" Double quotation mark 
            case '\\': to += "\\\\"; break; // \\ Backslash 
//            case '\?': to += "\?";   break; // \? Literal question mark 
            default:
                if (isprint(*from))
                    to += (char)*from;
                else // \ddd ASCII character in decimal notation
                {
                    char buff[20];
                    to += "\\";
                    itoa(*from, buff, 10);
                    for (int j(0), len(3-strlen(buff)); j < len; j++)
                        to += '0';
                    to += buff;
                }
            }
        }
        _to = to;
    }

    void to_unprintable_str (const char* from, string& _to, bool skipEscDgt)
    {
        string to;

        for (; *from; from++)
        {
            unsigned char ch = *from;

            if (*from == '\\')
            {
                switch (from[1])
                {
                case 'a':  ch = '\a'; from++; break; // \a Bell (alert) 
                case 'b':  ch = '\b'; from++; break; // \b Backspace 
                case 'f':  ch = '\f'; from++; break; // \f Formfeed 
                case 'n':  ch = '\n'; from++; break; // \n New line 
                case 'r':  ch = '\r'; from++; break; // \r Carriage return 
                case 't':  ch = '\t'; from++; break; // \t Horizontal tab 
                case 'v':  ch = '\v'; from++; break; // \v Vertical tab 
                case '\'': ch = '\''; from++; break; // \' Single quotation mark 
                case '\"': ch = '\"'; from++; break; // \" Double quotation mark 
                case '\\': ch = '\\'; from++; break; // \\ Backslash 
                case '?':  ch = '\?'; from++; break; // \? Literal question mark 
                default:
                    if (!skipEscDgt)
                    {
                        char digits[4];
                        int j(0);
                        for (; j < 3 && isdigit(from[j+1]); j++)
                            digits[j] = from[j+1];
                
                        if (j > 0)
                        {
                            digits[j] = 0;
                            ch = static_cast<char>(static_cast<unsigned>(atoi(digits)));
                            from += j; 
                        }
                        else
                            _ASSERTE(0);
                    }
                }
            }
            to += ch;
        }
        _to = to;
    }

}// END namespace Common
