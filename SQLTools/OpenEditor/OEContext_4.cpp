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

// 07/09/2002 bug fix, copy/paste operation loses the first blank line
// 2011.11.28 bug fix, insert and delete of selection do not handle tabified lines properly in the column mode

#include "stdafx.h"
#include <algorithm>
#include <sstream>
#include <COMMON/ExceptionHelper.h>
#include "OpenEditor/OEContext.h"
#include "OpenEditor/TabColumns.h"


#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

#define _CHECK_ALL_PTR_ _CHECK_AND_THROW_(m_pStorage, "Editor has not been initialized properly!")

namespace OpenEditor
{
    using namespace std;

int EditContext::adjustPosByTab (int line, int column, bool next) const
{
    _CHECK_ALL_PTR_;

    if (line < GetLineCount())
    {
        OEStringW lineBuff;
        GetLineW(line, lineBuff);
        return TabColumns(GetTabSpacing()).SnapToTab(std::wstring_view(lineBuff.data(), lineBuff.length()), column, next ? TabSnap::After : TabSnap::Before);
    }
    return column;
}

int EditContext::inx2pos (int line, int inx) const
{
    _CHECK_ALL_PTR_;

    OEStringW str;
    GetLineW(line, str);
    return inx2pos(str.data(), str.length(), inx);
}

int EditContext::inx2pos (const wchar_t* ptr, int len, int inx) const
{
    _CHECK_ALL_PTR_;

    return TabColumns(GetTabSpacing()).ColumnOf(std::wstring_view(ptr, static_cast<std::size_t>(len)), inx);
}

int EditContext::pos2inx (int line, int pos, bool virt_spaces) const
{
    _CHECK_ALL_PTR_;

    if (line < m_pStorage->GetLineCount())
    {
        OEStringW str;
        GetLineW(line, str);
        return pos2inx(str.data(), str.length(), pos, virt_spaces);
    }
    else
    {
        return pos;
    }
}

int EditContext::pos2inx (const wchar_t* ptr, int len, int pos, bool virt_spaces) const
{
    _CHECK_ALL_PTR_;

    return TabColumns(GetTabSpacing()).IndexOf(std::wstring_view(ptr, static_cast<std::size_t>(len)), pos, virt_spaces ? VirtualSpace::Extend : VirtualSpace::Stop);
}

//
// maybe the best way is throwing exceptions insted of ...
//
bool EditContext::adjustCursorPosition ()
{
    _CHECK_ALL_PTR_;

    Position pos = m_curPos;
    
    AdjustPosition(pos, false);

    if (m_curPos != pos)
    {
        m_curPos = pos;
        return true;
    }

    return false;
}

void EditContext::line2buff (int line, int start, int end, std::wstring& result, bool fill) const
{
    OEStringW lineBuff;
    if (line < GetLineCount())
        GetLineW(line, lineBuff);

    result += TabColumns(GetTabSpacing()).Slice(std::wstring_view(lineBuff.data(), lineBuff.length()), ColumnSpan{start, end}, fill ? SliceFill::Padded : SliceFill::Exact);
}

bool EditContext::getLine (const wchar_t* str, int& position, std::wstring& line, bool& cr)
{
    bool retVal = false;
    
    line.erase();
    cr = false;

    while (str[position])
    {
        retVal = true;

        switch (str[position])
        {
        case '\r':
            if (str[position + 1] == '\n') 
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

};
