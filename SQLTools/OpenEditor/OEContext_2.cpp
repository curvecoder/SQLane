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
    17.04.2002 bug fix, strange vertical cursor movement on leading tabs and spaces
    26.07.2002 bug fix, program hangs on template expanding
    08.09.2002 bug fix, WordFromPoint has been updated
    09.01.2003 bug fix, unkown exception on word left on empty line
    29.06.2003 improvement, "Restrict cursor" has been replaced with "Cursor beyond EOL" and "Cursor beyond EOF"
    09.01.2003 bug fix, template cannot be expanded properly for a word at the end of line
    10.09.2025 bug fix, unintended appending to existing buffer
*/

#include "stdafx.h"
#include <algorithm>
#include <COMMON/ExceptionHandling.h>
#include "OpenEditor/OEContext.h"
#include "OpenEditor/WordBounds.h"


#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

#define _CHECK_ALL_PTR_ _CHECK_AND_THROW_(m_pStorage, "Editor has not been initialized properly!")

namespace OpenEditor
{
    using namespace std;

    class LineWatcher
    {
        EditContext& m_context;
        int m_line;
    public:
        LineWatcher (EditContext& context)
        : m_context(context)
        {
            m_line = m_context.GetPosition().line;
        }

        ~LineWatcher ()
        {
            if (m_context.IsCurrentLineHighlighted()
            && m_line != m_context.GetPosition().line)
            {
                m_context.InvalidateLines(m_line, m_line);
                m_context.InvalidateLines(m_context.GetPosition().line, m_context.GetPosition().line);
            }
        }
    };

bool EditContext::GoToUp (bool force)
{
    _CHECK_ALL_PTR_;

    if (!force && m_bDirtyPosition && adjustCursorPosition())
        return false;

    LineWatcher watcher(*this);

    // The landing line comes from NextNavigableLine instead of being
    // m_curPos.line - 1 outright. With folding on the view redirects the step
    // over any lines hidden inside a collapsed run, so one arrow press moves one
    // visible ROW and a step that would land inside a fold lands on that fold's
    // anchor instead (md/CodeFolding.md stage 5, D4 and D5). While folding is off
    // the hook returns m_curPos.line - 1, so the test below is still the original
    // m_curPos.line > 0; it returns -1 when nothing visible is above, which the
    // same test rejects.
    const int target = NextNavigableLine(m_curPos.line, -1);

    if (target >= 0)
    {
        m_curPos.line = target;

        m_curPos.column = m_orgHrzPos;

        if (!force && !GetCursorBeyondEOL())
        {
            m_curPos.column
                = min(m_orgHrzPos, GetLineLength(m_curPos.line));
        }
        m_curPos.column = adjustPosByTab(m_curPos);

        return true;
    }
    return false;
}

bool EditContext::GoToDown (bool force)
{
    _CHECK_ALL_PTR_;

    if (!force && m_bDirtyPosition && adjustCursorPosition())
        return false;

    LineWatcher watcher(*this);

    int lines = GetLineCount();

    // As in GoToUp the step goes through the view so that it lands on a VISIBLE
    // line and one press clears a whole collapsed run. NextVisibleLine reports
    // `lines` when nothing visible is below, and that is precisely the
    // one-past-EOF line "Cursor beyond end of file" parks the caret on - so
    // target == lines is acceptable exactly when that setting, or force, allows
    // it. With folding off target is m_curPos.line + 1, which makes
    // "target < lines" the original "m_curPos.line < lines - 1".
    const int target = NextNavigableLine(m_curPos.line, +1);

    if (target >= 0 && (target < lines || force || GetCursorBeyondEOF()))
    {
        m_curPos.line = target;

        m_curPos.column = m_orgHrzPos;

        if (!force && !GetCursorBeyondEOL())
        {
            m_curPos.column
                = min(m_orgHrzPos, GetLineLength(m_curPos.line));
        }
        m_curPos.column = adjustPosByTab(m_curPos);

        return true;
    }

    return false;
}

bool EditContext::GoToLeft (bool force)
{
    _CHECK_ALL_PTR_;

    if (!force && m_bDirtyPosition && adjustCursorPosition())
        return false;

    if (m_curPos.column > 0)
    {
        m_curPos.column--;
        // 17/04/2002 bug fix, strange vertical cursor movement on leading tabs and spaces
        m_orgHrzPos = /*m_curPos.column;*/
        m_curPos.column = adjustPosByTab(m_curPos);

        return true;
    }
    else if (m_curPos.line > 0)
    {
        LineWatcher watcher(*this);

        bool retVal = false;
        if (GoToUp())
        {
            GoToEnd();
            retVal = true;
        }
        return retVal;
    }
    return false;
}

bool EditContext::GoToRight (bool force)
{
    _CHECK_ALL_PTR_;

    if (!force && m_bDirtyPosition && adjustCursorPosition())
        return false;

    int count = GetLineCount();
    int len = (m_curPos.line < count) ? GetLineLength(m_curPos.line) : 0;

    if (force || GetCursorBeyondEOL() || m_curPos.column < len)
    {
        m_curPos.column++;
        // 17/04/2002 bug fix, strange vertical cursor movement on leading tabs and spaces
        m_orgHrzPos = /*m_curPos.column;*/
        m_curPos.column = adjustPosByTab(m_curPos, TabSnap::After);
        return true;
    }
    else if (m_curPos.line < count - 1)
    {
        LineWatcher watcher(*this);

        bool retVal = false;
        if (GoToDown())
        {
            GoToStart();
            retVal = true;
        }
        return retVal;
    }
    return false;
}

bool EditContext::GoToTop ()
{
    _CHECK_ALL_PTR_;

    LineWatcher watcher(*this);

    if (m_curPos.line > 0 || m_curPos.column > 0)
    {
        m_curPos.line   =
        m_orgHrzPos     =
        m_curPos.column = 0;
        return true;
    }
    return false;
}

bool EditContext::GoToBottom ()
{
    _CHECK_ALL_PTR_;

    LineWatcher watcher(*this);

    int lines  = GetLineCount();

    if (lines > 0)
    {
        int column = GetLineLength(lines - 1);

        if (m_curPos.line != lines - 1 || m_curPos.column != column)
        {
            m_curPos.line   = lines - 1;
            m_orgHrzPos     =
            m_curPos.column = column;
            return true;
        }
    }
    else
    {
        if (m_curPos.line || m_curPos.column)
        {
            m_curPos.line   =
            m_orgHrzPos     =
            m_curPos.column = 0;
            return true;
        }
    }

    return false;
}

bool EditContext::GoToStart (bool force)
{
    if (!force && m_bDirtyPosition && adjustCursorPosition())
        return false;

    if (m_curPos.column > 0 || m_orgHrzPos > 0)
    {
        m_curPos.column = 0;
        m_orgHrzPos = m_curPos.column;
        return true;
    }
    return false;
}

bool EditContext::GoToEnd (bool force)
{
    _CHECK_ALL_PTR_;

    if (!force && m_bDirtyPosition && adjustCursorPosition())
        return false;

    if (m_curPos.line < GetLineCount())
    {
        int len = GetLineLength(m_curPos.line);

        if (m_curPos.column != len)
        {
            m_curPos.column = len;
            m_orgHrzPos = m_curPos.column;
            return true;
        }
    }
    else
        return GoToStart();

    return false;
}

bool EditContext::WordRight ()
{
    if (m_bDirtyPosition && adjustCursorPosition())
        return false;

    Position pos = wordRight(true);
    bool ret_val = (m_curPos != pos);
    //m_curPos = pos;
    MoveTo(pos);
    return ret_val;
}

bool EditContext::WordLeft ()
{
    if (m_bDirtyPosition && adjustCursorPosition())
        return false;

    Position pos = wordLeft(true);
    bool ret_val = (m_curPos != pos);
    //m_curPos = pos;
    MoveTo(pos);
    return ret_val;
}

bool EditContext::MoveTo (Position pos, bool force)
{
    _CHECK_ALL_PTR_;

    LineWatcher watcher(*this);

    pos.line   = max(0, pos.line);
    pos.column = max(0, pos.column);

    if (force || (GetCursorBeyondEOL() && GetCursorBeyondEOF()))
    {
        m_curPos.line   = pos.line;
        m_orgHrzPos     =
        m_curPos.column = pos.column;

        if (force)
            m_bDirtyPosition = force;
    }
    else
    {
        int lines = GetLineCount();

        if (lines > 0)
        {
            m_curPos.line   = GetCursorBeyondEOF() ? pos.line : min(pos.line, lines - 1);
            m_orgHrzPos     =
            m_curPos.column = GetCursorBeyondEOL() ? pos.column : min(pos.column, GetLineLength(pos.line));
        }
        else
        {
            m_curPos.line   =
            m_orgHrzPos     =
            m_curPos.column = 0;
        }
    }

    //if (!force)
        m_curPos.column = adjustPosByTab(m_curPos);

    AdjustCaretPosition();

    return true;
}

void EditContext::AdjustPosition (Position& pos, bool force) const
{
    _CHECK_ALL_PTR_;

    pos.line   = max(0, pos.line);
    pos.column = max(0, pos.column);

    if (!force
    && !(GetCursorBeyondEOL() && GetCursorBeyondEOF()))
    {
        int lines = GetLineCount();

        if (lines > 0)
        {
            pos.line   = GetCursorBeyondEOF() ? pos.line : min(pos.line, lines - 1);
            pos.column = GetCursorBeyondEOL() ? pos.column : min(pos.column, GetLineLength(pos.line));
        }
        else
        {
            pos.line   =
            pos.column = 0;
        }
    }

    if (!force)
        pos.column = adjustPosByTab(pos);
}

bool EditContext::SmartGoToStart ()
{
    _CHECK_ALL_PTR_;

    // if before the end and 'Home key goes to the beggining of text' in preferences 
    if (m_curPos.line < GetLineCount() && GetSettings().GetUseSmartHome())
    {
        OEStringW lineBuff;
        GetLineW(m_curPos.line, lineBuff);
        const wchar_t* str = lineBuff.data(); 
        int len = lineBuff.length();

        int true_pos(0);
        for (; true_pos < len && iswspace(str[true_pos]); true_pos++)
            ;
        true_pos = inx2pos(std::wstring_view(str, len), true_pos);
        m_orgHrzPos = (m_curPos.column == true_pos) ? 0 : true_pos;
        bool ret_val = (m_curPos.column != m_orgHrzPos) ? true : false;
        m_curPos.column = m_orgHrzPos;
        return ret_val;
    }
    else
        return GoToStart();
}

bool EditContext::SmartGoToEnd ()
{
    _CHECK_ALL_PTR_;

    // if before the end and 'Home key goes to the beggining of text' in preferences 
    if (m_curPos.line < GetLineCount() && GetSettings().GetUseSmartEnd())
    {
        OEStringW lineBuff;
        GetLineW(m_curPos.line, lineBuff);
        const wchar_t* str = lineBuff.data(); 
        int len = lineBuff.length();

        int true_pos(len);
        for (; true_pos > 0 && iswspace(str[true_pos-1]); true_pos--)
            ;
        true_pos = inx2pos(std::wstring_view(str, len), true_pos);
        m_orgHrzPos = (m_curPos.column == true_pos) ? inx2pos(std::wstring_view(str, len), len) : true_pos;
        bool ret_val = (m_curPos.column != m_orgHrzPos) ? true : false;
        m_curPos.column = m_orgHrzPos;
        return ret_val;
    }
    else
        return GoToEnd();
}

Position
EditContext::wordRight (bool hurry)
{
    _CHECK_ALL_PTR_;

    bool skip_space_only = false;
    Position pos = m_curPos;

    if (pos.line >= GetLineCount()
    || pos.column >= GetLineLength(pos.line))
    {
        pos.column = 0;
        pos.line++;

        if (pos.line >= GetLineCount())
            return pos;

        skip_space_only = true;
    }

    OEStringW lineBuff;
    GetLineW(pos.line, lineBuff);
    const wchar_t* str = lineBuff.data();
    int len = lineBuff.length();

    const WordBounds bounds(std::wstring_view(str, len), GetDelimiters());
    const int first = pos2inx(std::wstring_view(str, len), pos.column);
    const int i = skip_space_only
        ? bounds.AfterBlanks(first)
        : bounds.NextWordStart(first, hurry ? DelimiterRun::Whole : DelimiterRun::Single);

    pos.column = inx2pos(std::wstring_view(str, len), i);
    return pos;
}

Position
EditContext::wordLeft (bool hurry)
{
    _CHECK_ALL_PTR_;

    Position pos = m_curPos;

    if (pos.line >= GetLineCount()) // on virtual space
    {
        if (pos.column || --pos.line >= GetLineCount())
        {
            pos.column = 0;
            return pos;
        }
        else
            pos.column = GetLineLength(pos.line);
    }
    if (!pos.column)  // on line begin
    {
        if (pos.line == 0) return pos;
        pos.column = GetLineLength(--pos.line);
    }

    OEStringW lineBuff;
    GetLineW(pos.line, lineBuff);
    const wchar_t* str = lineBuff.data();
    int len = lineBuff.length();

    // From the end of the previous line, the search starts on the null character after it.
    int last = max(0, pos2inx(std::wstring_view(str, len), pos.column)
                           - ((m_curPos.line == pos.line) ? 1 : 0));

    const WordBounds bounds(std::wstring_view(str, len), GetDelimiters());
    pos.column = inx2pos(std::wstring_view(str, len), bounds.PreviousWordStart(last, hurry ? DelimiterRun::Whole : DelimiterRun::Single));
    return pos;
}

bool EditContext::WordFromPoint (Position pos, Square& sqr, const char* delims) const
{
    _CHECK_ALL_PTR_;

    if (pos.line < GetLineCount()
    && pos.column <= GetLineLength(pos.line))
    {
        OEStringW lineBuff;
        GetLineW(pos.line, lineBuff);
        const wchar_t* str = lineBuff.data();
        int len = lineBuff.length();

        DelimitersMap delimsMap;

        if (delims)
            delimsMap.Set(Common::wstr(delims));
        else
            delimsMap = GetDelimiters();

        int inx = pos2inx(std::wstring_view(str, len), pos.column); // covert screen position to string index

        if (const auto word = WordBounds(std::wstring_view(str, len), delimsMap).WordAt(inx))
        {
            sqr.start.line = sqr.end.line = pos.line;
            sqr.start.column = inx2pos(std::wstring_view(str, len), word->start);
            sqr.end.column   = inx2pos(std::wstring_view(str, len), word->end);
            return true;
        }
    }
    sqr.clear();
    return false;
}

bool EditContext::WordOrSpaceFromPoint (Position pos, Square& sqr, const char* delims) const
{
    _CHECK_ALL_PTR_;

    sqr.clear();

    if (pos.line < GetLineCount())
    {
        OEStringW lineBuff;
        GetLineW(pos.line, lineBuff);
        const wchar_t* str = lineBuff.data();
        int len = lineBuff.length();

        if (len > 0)
        {
            DelimitersMap delimsMap;

            if (delims)
                delimsMap.Set(Common::wstr(delims));
            else
                delimsMap = GetDelimiters();

            int inx = pos2inx(std::wstring_view(str, len), pos.column, true); // covert screen position to string index

            if (const auto run = WordBounds(std::wstring_view(str, len), delimsMap).RunAroundDelimiter(inx))
            {
                sqr.start.line = sqr.end.line = pos.line;
                sqr.start.column = inx2pos(std::wstring_view(str, len), run->start);
                sqr.end.column   = inx2pos(std::wstring_view(str, len), run->end);

                return true;
            }
            else
                return WordFromPoint(pos, sqr, delims);
        }
    }

    return false;
}

bool EditContext::GetBlockOrWordUnderCursor (std::wstring& buff, Square& sqr, bool onlyOneLine, const char* delims)
{
    _CHECK_ALL_PTR_;

	buff.clear(); // 10.09.2025 bug fix, unintended appending to existing buffer
    sqr.clear(); // 26/07/2002 bug fix, program hangs on template expanding

    if (!IsSelectionEmpty())
    {
        GetSelection(sqr);
        sqr.normalize();

        if (onlyOneLine && sqr.end.line != sqr.start.line)
            return false;
    }
    else
    {
        WordFromPoint(GetPosition(), sqr, delims);
    }

    if (!sqr.is_empty())
    {
        GetBlock(buff, &sqr);
        return buff.size() ? true : false;
    }

    return false;
}

};
