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

// 22.07.2002 bug fix, stream block delete fails below EOF
// 03.08.2002 bug fix, block copy is too slow on 10M file
// 14.08.2002 bug fix, indent/undent block does not work if selection is not normalized
// 17.08.2002 bug fix, block copy fails below EOF
// 07.09.2002 bug fix, copy/paste operation loses the first blank line
// 17.09.2002 performance tuning, insert/delete block operation
// 13.01.2003 bug fix, useless selection on delete word undo
// 07.03.2003 bug fix, wrong columnar selection after undo
// 16.03.2003 bug fix, autoindent always uses a previos line as base even the line is empty
// 16.03.2003 bug fix, scroll position fails on delete boolmark lines operation
// 26.05.2003 bug fix, selection may still be out of visible text after undo
// 03.06.2003 bug fix, sql find match fails on select/insert/... if there is no ending ';'
// 10.06.2004 improvement, text has been sort implemented (currently only 1 sort key)
// 11.10.2004 improvement, columnar edit mode has been added
// 11.10.2004 improvement, columnar indent and undent mode has been added (if columnar mode is on)
// 24.10.2004 improvement, indent and undent align each line individually to the neatest indent level
// 30.03.2005 bug fix, sorting does not completely remove duplicate rows if a number of dups is even
// 2011.09.18 improvement, block indent keeps a selection anchored to a text
// 2011.09.18 bug fix, block undent does not work correctly if tab size > indent size
// 2011.11.28 bug fix, insert and delete of selection do not handle tabified lines properly in the column mode
// 2014.02.04 bug fix, selection stays on cursor move by Ctrl+[
// 2014.02.04 bug fix, paste on multi-line columnar selection uses the cursor position 
//                     instead of the beginning of selection
// 2014.05.09 bug fix, template changes are not available in already open files
// 2016.06.14 improvement, Alternative Columnar selection mode 
// 2026.07.27 bug fix, sort operation produced incorrect results when sorting text containing tab characters


#include "stdafx.h"
#include <algorithm>
#include <sstream>
#include <COMMON/ExceptionHandling.h>
#include <COMMON/StringTransforms.h>
#include "OpenEditor/OEContext.h"
#include "OpenEditor/CodeFragmentAligner.h"
#include "OpenEditor/LineSorter.h"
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


void EditContext::Sort (const SortCtx& ctx)
{
    _CHECK_ALL_PTR_

    Square sel;
    GetSelection(sel);
    
    UndoGroup undoGroup(*this);
    PushInUndoStack(m_curPos);
    PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), sel);

    if (sel.is_empty())
    {
        sel.start.column = 
        sel.end.column = 
        sel.start.line = 0;
        sel.end.line = GetLineCount();
        SetSelection(sel);
    }

    ConvertSelectionToLines();
    GetSelection(sel);
    sel.normalize();
    MoveTo(sel.start);

    int nLines = GetLineCount();
    int start  = min(sel.start.line, nLines);
    int end    = min(sel.end.line, nLines);

    const LineSorter sorter(SortKey{ ctx.mKeyStartColumn, ctx.mKeyLength },
                            ctx.mKeyOrder == 0 ? SortDirection::Ascending : SortDirection::Descending,
                            ctx.mIgnoreCase ? CaseSensitivity::Insensitive : CaseSensitivity::Sensitive,
                            TabColumns(GetTabSpacing()));

    vector<wstring> keys(end - start);

    for (int i = 0; i < static_cast<int>(keys.size()); i++)
    {
        OEStringW lineBuff;
        GetLineW(i + start, lineBuff);
        keys[i] = sorter.KeyOf(std::wstring_view(lineBuff.data(), lineBuff.length()));
    }

    ShowStatus("Sorting...");
    vector<int> order = sorter.Order(keys);

    for (int& line : order)
        line += start;

    ShowStatus("Moving...");
    m_pStorage->Reorder(start, order);

    int removedCounter = 0;

    if (ctx.mRemoveDuplicates)
    {
        ShowStatus("Removing duplicates (it may take more time than sorting)...");
        Storage::NotificationDisabler disabler(m_pStorage);

        OEStringW prevStr;
        bool firstCycle = true;

        for (int i = start; i < end; i++)
        {
            OEStringW curStr;
            GetLineW(i, curStr);


            if (!firstCycle 
            && prevStr.length() == curStr.length() 
            && (!prevStr.length() || !wcsncmp(prevStr.data(), curStr.data(), prevStr.length())))
            {
                m_pStorage->DeleteLine(i--);
                removedCounter++;
                end--;
            }
            else 
            // 30.03.2005 bug fix, sorting does not completely remove duplicate rows if a number of dups is even
            {
                prevStr = curStr;
                firstCycle = false;
            }
        }

        if (removedCounter)
        {
            sel.end.line -= removedCounter;
            SetSelection(sel);
            disabler.Enable();
            m_pStorage->Notify_ChangedLinesQuantity(sel.start.line, -removedCounter);
        }
    }

    PushInUndoStack(m_curPos);
    PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), sel);

    ostringstream o;
    o << order.size() << " line(s) sorted";
    
    if (removedCounter) 
        o << ", " << removedCounter << " duplicated line(s) removed." << ends;
    else
        o << '.' << ends;

    ShowStatus(o.str().c_str());
}

void EditContext::CopyBookmarkedLines (std::wstring& buff) const
{
    _CHECK_ALL_PTR_

    vector<int> lines;
    int reserve = 0;
    
    m_pStorage->GetBookmarkedLines(lines, EBookmarkGroup::Group1);

    vector<int>::const_iterator it = lines.begin();
    for (; it != lines.end(); ++it)
        reserve += m_pStorage->GetLineLengthW(*it) + (sizeof("\r\n")-1);
    
    if (reserve)
    {
        buff.reserve(reserve);
        it = lines.begin();
        for (; it != lines.end(); ++it)
        {
            OEStringW lineBuff;
            GetLineW(*it, lineBuff);
            buff.append(lineBuff.data(), lineBuff.length());
            buff += L"\r\n";
        }
    }
}

void EditContext::DeleteBookmarkedLines ()
{
    _CHECK_ALL_PTR_

    vector<int> lines;
    m_pStorage->GetBookmarkedLines(lines, EBookmarkGroup::Group1);
    
    UndoGroup undoGroup(*this);
    Storage::NotificationDisabler disabler(m_pStorage);

    vector<int>::reverse_iterator it = lines.rbegin();
    for (; it != lines.rend(); ++it)
        m_pStorage->DeleteLine(*it);
    
    if (lines.size())
    {
        disabler.Enable();
        // Undo/Redo operation does not support this notification :(
        m_pStorage->Notify_ChangedLinesQuantity(lines[0], -(int)lines.size()); // 16.03.2003 bug fix, scroll position fails on delete boolmark lines operation
        AdjustCaretPosition();
        ClearSelection(true);
    }
}

void EditContext::RemoveBlankLines (bool excessiveOnly)
{
    _CHECK_ALL_PTR_

    vector<int> lines;

    Square blk;
    GetSelection(blk);
    blk.normalize();

    if (blk.start.column > 0) 
        blk.start.line++;

    if (blk.end.line > GetLineCount()-1) 
        blk.end.line = GetLineCount()-1;

    bool is_prev_line_blank = false;
    for (int i = blk.start.line; i < blk.end.line; i++)
    {
        OEStringW lineBuff;
        GetLineW(i, lineBuff);

        bool is_line_blank = Common::is_blank_line(lineBuff.data(), lineBuff.length());

        if (is_line_blank && (is_prev_line_blank || !excessiveOnly))
            lines.push_back(i);

        is_prev_line_blank = is_line_blank;
    }

    GetSelection(blk);

    if (!lines.empty())
    {
        UndoGroup undoGroup(*this);
        PushInUndoStack(m_curPos);
        PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), blk);

        Storage::NotificationDisabler disabler(m_pStorage);

        vector<int>::reverse_iterator it = lines.rbegin();
        for (; it != lines.rend(); ++it)
            m_pStorage->DeleteLine(*it);
        
        if (lines.size())
        {
            GetSelection(blk);

            disabler.Enable();
            m_pStorage->Notify_ChangedLinesQuantity(lines[0], -(int)lines.size()); 

            if (blk.start.line < blk.end.line)
                blk.end.line -= lines.size();
            else
                blk.start.line -= lines.size();

            SetSelection(blk);
            MoveTo(blk.end, true);

            PushInUndoStack(m_curPos);
            PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), blk);
        }
    }
}

int EditContext::AlignCodeFragment (const wchar_t* str, std::wstring& text)
{
    if (GetBlockMode() != EBlockMode::Stream)
        return 0;

    OEStringW lineBuff;
    if (GetPosition().line < GetLineCount())
        GetLineW(GetPosition().line, lineBuff);

    const CodeFragmentAligner aligner(std::wstring_view(lineBuff.data(), lineBuff.length()), GetPosition().column, TabColumns(GetTabSpacing()));
    text = aligner.Align(str);
    return aligner.Indent();
}

bool EditContext::ExpandTemplate (OpenEditor::TemplatePtr tmpl, int index)
{
    _CHECK_ALL_PTR_

    Square sqr;
    std::wstring buff;
    if (index != -1 || GetBlockOrWordUnderCursor(buff, sqr, false))
    {
        Position pos;
        string textA;

        bool expand = false;
        
        if (index != -1)
        {
            expand = tmpl->ExpandKeyword(index, textA, pos);
            GetSelection(sqr);
        }
        else
        {
            expand = tmpl->ExpandKeyword(Common::str(buff), textA, pos);
        }

        if (expand)
        {
            EBlockMode orgBlockMode = GetBlockMode();
            if (orgBlockMode != EBlockMode::Stream)
                SetBlockMode(EBlockMode::Stream);

            UndoGroup undoGroup(*this);
            SetSelection(sqr);
            DeleteBlock(false);

            std::wstring textW;
            int indent_size = AlignCodeFragment(Common::wstr(textA).c_str(), textW);

            InsertBlock(textW.c_str(), false, false);

            if (!GetTabExpand()) 
                ScanAndReplaceText(TabifyLeadingSpaces, false);

            SetBlockMode(orgBlockMode);
            ClearSelection(true);

            pos.line += sqr.start.line;
            if (pos.line == sqr.start.line)
                pos.column += sqr.start.column;
            else
                pos.column += indent_size;

            MoveTo(pos);
            PushInUndoStack(pos);

            //GetSelection(sqr);
            //PushInUndoStack(orgBlockMode, sqr);

            return true;
        }
    }
    return false;
}


bool EditContext::GetMatchInfo (Position pos, LanguageSupport::Match & match)
{
    _CHECK_ALL_PTR_

    bool retVal = false;

    LanguageSupportPtr ls = m_pStorage->GetLanguageSupport();

    if (ls.get())
    {
        int line = pos.line, 
            offset = pos2inx(pos);

        if (ls->FindMatch(line, offset, match, true) )
            retVal = true;
        else if (match.broken)
            retVal = true;
        else if (offset > 0) // step back and try again
        {
            match.reset();
            if (ls->FindMatch(line, offset - 1, match, true)) 
                retVal = true;
            else if (match.broken)
                retVal = true;
        }
    }

    if (retVal)
    {
        match.offset[0] = InxToPos(match.line[0], match.offset[0]);
        if (!match.broken)
            match.offset[1] = InxToPos(match.line[1], match.offset[1]);
    }

    return retVal;
}

void EditContext::FindMatch (bool select)
{
    _CHECK_ALL_PTR_
    
    LanguageSupportPtr ls = m_pStorage->GetLanguageSupport();

    if (ls.get())
    {
        int line = m_curPos.line, 
            offset = pos2inx(m_curPos);

        LanguageSupport::Match match;
        ls->FindMatch(line, offset, match);

        if (offset > 0 && (!match.found || match.partial))
        {
            LanguageSupport::Match match2;
            ls->FindMatch(line, offset-1, match2); // step back and try again
            
            if (match2.found && !match2.partial)
                match = match2;
        }

        if (match.found)
        {
            Position pos;
            pos.line   = match.line[1];
            pos.column = (match.line[1] < m_pStorage->GetLineCount()) ? InxToPos(match.line[1], match.offset[1]) : match.offset[1];
            MoveTo(pos);

            // 2014.02.04 bug fix, selection stays on cursor move by Ctrl+[
            if (!select)
                ClearSelection(true);

            if (select && !match.broken)
            {
                Square sqr;
                GetSelection(sqr);

                if (match.partial)
                {
                    LanguageSupport::Match match2;

                    if (ls->FindMatch(match.line[1], match.offset[1], match2))
                    {
                        sqr.start.line   = match2.line[1];
                        sqr.start.column = InxToPos(match2.line[1], match2.offset[1]);
                    }
                }
                else if (sqr.is_empty()) // adjust a original cursor position to a start token position
                {
                    if (!match.backward) 
                    {
                        sqr.start.line   = match.line[0];
                        sqr.start.column = InxToPos(match.line[0], match.offset[0]);
                    }
                    else
                    {
                        sqr.end.line   = match.line[0];
                        sqr.end.column = InxToPos(match.line[0], match.offset[0] + match.length[0]);
                    }
                }

                if (match.backward) 
                {
                    sqr.start.line   = match.line[1];
                    sqr.start.column = InxToPos(match.line[1], match.offset[1]);
                }
                else
                {
                    sqr.end.line   = match.line[1];
                    sqr.end.column = InxToPos(match.line[1], match.offset[1] + match.length[1]);
                }
                SetSelection(sqr);
                MoveTo(sqr.end);
            }
            
            if (match.broken) 
                Beep();

            ShowStatus(!match.broken ? "Match found." : "Match brocken.");
        }
        else
            ShowStatus("Match not found.");
    }
}

};



