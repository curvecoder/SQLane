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

/*
    31.03.2003 bug fix, "Month" is not recognized as a valid token for date conversion
*/

#include "stdafx.h"
#include <iomanip>
#include <sstream>
#include "DisplayFormatting.h"
#include "Text/Substitutor.h"

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#define new DEBUG_NEW
#endif

namespace SqlValues
{
    using namespace std;

    void date_c_to_oracle (const char* from, string& to)
    {
        Text::Substitutor subst;
        subst.AddPair("%d", "dd"  );
        subst.AddPair("%m", "mm"  );
        subst.AddPair("%B", "month" );
        subst.AddPair("%b", "mon" );
        subst.AddPair("%Y", "yyyy");
        subst.AddPair("%y", "yy"  );
        subst.AddPair("%H", "hh24");
        subst.AddPair("%I", "hh12");
        subst.AddPair("%p", "am"  );
        subst.AddPair("%M", "mi"  );
        subst.AddPair("%S", "ss"  );
        subst << from;
        to = subst.GetResult();
    }

    void date_oracle_to_c (const char* from, string& to)
    {
        Text::Substitutor subst(false);
        subst.AddPair("dd"  , "%d");
        subst.AddPair("mm"  , "%m");
         // 31.03.2003 bug fix, "Month" is not recognized as a valid token for date conversion
        subst.AddPair("month","%B");
        subst.AddPair("mon" , "%b");
        subst.AddPair("yyyy", "%Y");
        subst.AddPair("yy"  , "%y");
        subst.AddPair("rrrr", "%Y");
        subst.AddPair("rr"  , "%y");
        subst.AddPair("hh24", "%H");
        subst.AddPair("hh12", "%I");
        subst.AddPair("am"  , "%p");
        subst.AddPair("mi"  , "%M");
        subst.AddPair("ss"  , "%S");
        subst << from;
        to = subst.GetResult();
    }

    void filetime_to_string (FILETIME& filetime, CString& str)
    {
        SYSTEMTIME systemTime;
        const int buffLen = 40;
        TCHAR* buff = str.GetBuffer(buffLen);

        FileTimeToLocalFileTime(&filetime, &filetime);
        FileTimeToSystemTime(&filetime, &systemTime);

        int dateLen = GetDateFormat(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &systemTime, NULL, buff, buffLen);
        buff[dateLen - 1] = ' ';
        int timeLen = GetTimeFormat(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &systemTime, NULL, buff + dateLen, buffLen - dateLen);

        str.ReleaseBuffer(dateLen + timeLen);
    }

    void format_number (CString& str, unsigned int number, const wchar_t* units, bool noZero)
    {
        if (number)
        {
            wostringstream o;

            char separator = ',';//use_facet<numpunct<char> >(o.getloc()).thousands_sep();

            if (unsigned int gb = number/1000000000)
                o << gb << separator << setfill(L'0') << setw(3);
            if (unsigned int mb = (number - number/1000000000*1000000000)/1000000)
                o << mb << separator  << setfill(L'0') << setw(3);
            if (unsigned int kb = (number - number/1000000*1000000)/1000)
                o << kb << separator  << setfill(L'0') << setw(3);
            if (unsigned int b = (number - number/1000*1000)/1)
                o << b;

            o << units;

            str = o.str().c_str();
        }
        else if (!noZero)
        {
            str = "0";
            str += units;
        }
    }

    string print_time (double seconds)
    {
        ostringstream out;

        int n_hours = int(seconds)/3600;
        int n_minutes = (int(seconds) - n_hours*3600)/60;
        int n_seconds = int(seconds) - n_hours*3600 - n_minutes*60;
        double n_fraction = seconds - n_hours*3600 - n_minutes*60 - n_seconds;
        char s_fraction[20];
        _snprintf(s_fraction, sizeof(s_fraction), "%.3f", n_fraction);
        if (n_hours > 0)
            out << setw(2) << setfill('0') << n_hours
                << ':' << setw(2) << setfill('0') << n_minutes
                << ':' << setw(2) << setfill('0') << n_seconds
                << &s_fraction[1]
                << " (" << seconds << " sec.)";
        else if (n_minutes > 0)
            out << setw(2) << setfill('0') << n_minutes
                << ':' << setw(2) << setfill('0') << n_seconds
                << &s_fraction[1]
                << " (" << seconds << " sec.)";
        else if (n_seconds > 0)
            out << seconds << " sec.";
        else
            out << int(n_fraction * 1000) << " ms";

        return out.str();
    }

}// END namespace SqlValues
