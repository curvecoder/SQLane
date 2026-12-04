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

#include "Common/OEString.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/TabColumns.h"

#include <string>
#include <string_view>

namespace OpenEditor {

namespace {

std::wstring_view ViewOf(const Common::OEStringW& line)
{
    return {line.data(), line.length()};
}

} // namespace

int EditContext::adjustPosByTab(Position pos, TabSnap snap) const
{
    if (pos.line >= GetLineCount()) {
        return pos.column;
    }
    Common::OEStringW lineBuff;
    GetLineW(pos.line, lineBuff);
    return TabColumns(GetTabSpacing()).SnapToTab(ViewOf(lineBuff), pos.column, snap);
}

int EditContext::inx2pos(Position raw) const
{
    Common::OEStringW str;
    GetLineW(raw.line, str);
    return inx2pos(ViewOf(str), raw.column);
}

int EditContext::inx2pos(std::wstring_view line, int inx) const
{
    return TabColumns(GetTabSpacing()).ColumnOf(line, inx);
}

int EditContext::pos2inx(Position pos, bool virtualSpaces) const
{
    if (pos.line >= linkedStorage().GetLineCount()) {
        return pos.column;
    }
    Common::OEStringW str;
    GetLineW(pos.line, str);
    return pos2inx(ViewOf(str), pos.column, virtualSpaces);
}

int EditContext::pos2inx(std::wstring_view line, int pos, bool virtualSpaces) const
{
    return TabColumns(GetTabSpacing())
        .IndexOf(line, pos, virtualSpaces ? VirtualSpace::Extend : VirtualSpace::Stop);
}

bool EditContext::adjustCursorPosition()
{
    Position pos = m_curPos;
    AdjustPosition(pos, false);
    if (m_curPos == pos) {
        return false;
    }
    m_curPos = pos;
    return true;
}

void EditContext::line2buff(int line, ColumnSpan columns, std::wstring& result, SliceFill fill) const
{
    Common::OEStringW lineBuff;
    if (line < GetLineCount()) {
        GetLineW(line, lineBuff);
    }
    result += TabColumns(GetTabSpacing()).Slice(ViewOf(lineBuff), columns, fill);
}

} // namespace OpenEditor
