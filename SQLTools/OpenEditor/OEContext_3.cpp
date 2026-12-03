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
#include "OpenEditor/LineSplitter.h"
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


void EditContext::Undo ()
{
    _CHECK_ALL_PTR_

    UndoContext cxt(*m_pStorage);

    if (m_pStorage->Undo(cxt) && !cxt.m_onlyStorageAffected)
    {
        if (cxt.m_position.line < GetLineCount())
            cxt.m_position.column = inx2pos(cxt.m_position);
        // 26.06.2003 bug fix, selection may still be out of visible text after undo
        MoveToAndCenter(cxt.m_position);

        if (cxt.m_selMode != EBlockMode::Undefined)
        {
            if (cxt.m_selection.start.line < GetLineCount())
                cxt.m_selection.start.column = inx2pos(cxt.m_selection.start);
            if (cxt.m_selection.end.line < GetLineCount())
                cxt.m_selection.end.column = inx2pos(cxt.m_selection.end);

            SetBlockMode(cxt.m_selMode,  cxt.m_altColumnarMode);
            
            if (cxt.m_selection.is_empty())
                ClearSelection(true);
            else
                SetSelection(cxt.m_selection);
        }
        else
            ClearSelection(true);

        //if (cxt.m_position.line < GetLineCount())
        //    cxt.m_position.column = inx2pos(cxt.m_position.line, cxt.m_position.column);
        //MoveTo(cxt.m_position);
    }
}

void EditContext::Redo ()
{
    _CHECK_ALL_PTR_

    UndoContext cxt(*m_pStorage);

    if (m_pStorage->Redo(cxt) && !cxt.m_onlyStorageAffected)
    {
        if (cxt.m_selMode != EBlockMode::Undefined)
        {
            if (cxt.m_selection.start.line < GetLineCount())
                cxt.m_selection.start.column = inx2pos(cxt.m_selection.start);
            if (cxt.m_selection.end.line < GetLineCount())
                cxt.m_selection.end.column = inx2pos(cxt.m_selection.end);

            SetBlockMode(cxt.m_selMode, cxt.m_altColumnarMode);
            
            if (cxt.m_selection.is_empty())
                ClearSelection(true);
            else
                SetSelection(cxt.m_selection);
            
            SetSelection(cxt.m_selection);
        }
        else
            ClearSelection(true);

        if (cxt.m_position.line < GetLineCount())
            cxt.m_position.column = inx2pos(cxt.m_position);
        MoveTo(cxt.m_position);
    }
}

void EditContext::ClearSelection (bool clearAltColumnarMode /*= false*/)
{
    if (!m_blkPos.is_empty())
    {
        if (m_BlockMode == EBlockMode::Column)
            InvalidateSquare(m_blkPos);
        else
            InvalidateLines(m_blkPos.start.line, m_blkPos.end.line);

        m_blkPos.start = m_blkPos.end;

        if (m_bDirtyPosition)
            adjustCursorPosition();
    }

    if (clearAltColumnarMode
    && m_AltColumnarMode && m_BlockMode == EBlockMode::Column)
    {
        m_BlockMode = EBlockMode::Stream;
        m_AltColumnarMode = false;
    }
}

void EditContext::ConvertSelectionToLines ()
{
    if (GetBlockMode() != EBlockMode::Stream)
        SetBlockMode(EBlockMode::Stream);

    Square pos;
    GetSelection(pos);

    if (!pos.is_empty())
    {
        pos.normalize();

        bool reselect = false;

        if (pos.start.column > 0)
        {
            reselect = true;
            pos.start.column = 0;
        }

        if (pos.end.column > 0 && GetLineLength(pos.end.line))
        {
            reselect = true;
            pos.end.line++;
            pos.end.column = 0;
        }

        if (reselect)
        {
            SetSelection(pos);
            MoveTo(pos.end, true);
        }
    }
}

void EditContext::SetSelection (const Square& blkPos, bool clearAltColumnarMode /*= false*/)
{
    if (m_blkPos != blkPos)
    {
        ClearSelection(clearAltColumnarMode);

        m_blkPos = blkPos;

        if (GetBlockMode() == EBlockMode::Column)
            InvalidateSquare(m_blkPos);
        else
            InvalidateLines(m_blkPos.start.line, m_blkPos.end.line);
    }
}

void EditContext::SelectAll()
{
    if (GetLineCount())
    {
        Square selection;
        selection.start.line   = 0;
        selection.end.line     = GetLineCount() - 1;
        selection.start.column = 0;
        selection.end.column   = GetLineLength(selection.end.line);

        SetBlockMode(EBlockMode::Stream);
        MoveTo(selection.end);
        SetSelection(selection);

        InvalidateLines(selection.start.line, selection.end.line);
    }
}

void EditContext::SelectLine (int line)
{
    ClearSelection(true);
    if (GetCursorBeyondEOF() || line < GetLineCount())
    {
        Square selection;
        selection.start.line   = line;
        selection.end.line     = line + 1;
        selection.start.column = 0;
        selection.end.column   = 0;

        SetBlockMode(EBlockMode::Stream);
        MoveTo(selection.end);
        SetSelection(selection);

        InvalidateLines(selection.start.line, selection.end.line);
    }
}

void EditContext::SelectByCursor (Position pos)
{
    if (m_blkPos.is_empty())
        m_blkPos.start = m_blkPos.end = pos;
    else if (m_BlockMode == EBlockMode::Column)
        InvalidateSquare(m_blkPos);

    int old_end_line = m_blkPos.end.line;

    // it's necessary to add checks here
    m_blkPos.end = GetPosition();

    if (m_BlockMode == EBlockMode::Column)
        InvalidateSquare(m_blkPos);
    else
        InvalidateLines(old_end_line, m_blkPos.end.line);
}

void EditContext::GetBlock (std::wstring& str, const Square* sqr) const
{
    _CHECK_ALL_PTR_

    Square blk;

    if (sqr)
        blk = *sqr;
    else
        GetSelection(blk);

    if (!blk.is_empty())
    {
        blk.normalize();

        int nLines = GetLineCount();

        switch (GetBlockMode())
        {
        case EBlockMode::Stream:
            {
                int reserve = 0;
                for (int i(blk.start.line); i <= blk.end.line; i++)
                    // 03/08/2002 bug fix, block copy is too slow on 10M file
                    // 17/08/2002 bug fix, block copy fails below EOF
                    if (i < nLines) 
                        reserve += m_pStorage->GetLineLengthW(i) + (sizeof("\r\n")-1);
                    else
                        break;

                str.reserve(reserve);

                if (blk.start.line == blk.end.line)
                {
                    line2buff(blk.start.line, ColumnSpan{blk.start.column, blk.end.column}, str);
                }
                else
                {
                    line2buff(blk.start.line, ColumnSpan{blk.start.column, INT_MAX}, str);
                    for (int i(blk.start.line + 1); i <= blk.end.line - 1; i++)
                    {
                        str += L"\r\n";
                        if (i < nLines)
                        {
                            OEStringW lineBuff;
                            GetLineW(i, lineBuff);
                            str.append(lineBuff.data(), lineBuff.length());
                        }
                    }
                    str += L"\r\n";
                    line2buff(blk.end.line, ColumnSpan{0, blk.end.column}, str);
                }
                TRACE("Copy Block reserved = %d, actual length = %d\n",  reserve, str.length());

                if ((blk.end.line < nLines
                  && blk.end.column > GetLineLength(blk.end.line))
                || (blk.end.line >= nLines
                  && blk.end.column > 0))
                        str += L"\r\n";
            }
            break;
        case EBlockMode::Column:
            {
                blk.normalize_columns();

                str.reserve((blk.end.line - blk.start.line)
                           *(blk.end.column - blk.start.column));

                for (int line = blk.start.line; line <= blk.end.line; ++line)
                {
                    if (line > blk.start.line)
                        str += L"\r\n";

                    line2buff(line, ColumnSpan{blk.start.column, blk.end.column}, str, SliceFill::Padded);
                }
            }
            break;
        }
    }
}

void EditContext::InsertBlock (const wchar_t* str)
{
    InsertBlock(str, !GetBlockKeepMarking());
}

void EditContext::InsertBlock (const wchar_t* str, bool hideSelection, bool putSelInUndo)
{
    _CHECK_ALL_PTR_

    Position pos = GetPosition();
    UndoGroup undoGroup(*this);
    PushInUndoStack(m_curPos);

    Square sel;
    GetSelection(sel);
    if (putSelInUndo)
        PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), sel);

    switch (GetBlockMode())
    {
    case EBlockMode::Stream:
        {
            LineSplitter splitter(str);

            if (const auto first = splitter.Next())
            {
                const int firstLength = static_cast<int>(first->text.size());

                if (first->broken)
                    SplitLine(m_curPos); // multiline selection

                InsertLinePart(m_curPos, std::wstring_view(first->text.data(), static_cast<std::size_t>(firstLength)));

                if (first->broken) // multiline selection
                {
                    StringArrayW lines(1024, Common::GrowthStep{16 * 1024});

                    m_curPos.column = 0;
                    while (const auto next = splitter.Next())
                    {
                        const int length = static_cast<int>(next->text.size());

                        if (next->broken)
                            lines.append().assign(next->text.data(), next->text.size(), true);
                        else
                        {
                            InsertLinePart(Position{0, m_curPos.line+1}, std::wstring_view(next->text.data(), static_cast<std::size_t>(length)));
                            m_curPos.column = inx2pos(std::wstring_view(next->text.data(), length), length);
                        }
                    }

                    if (lines.size())
                        m_pStorage->InsertLines(m_curPos.line+1, lines);

                    m_curPos.line += lines.size() + 1;
                }
                else
                    m_curPos.column = inx2pos(Position{pos2inx(m_curPos) + firstLength, m_curPos.line});

                MoveTo(m_curPos);
            }

            sel.start = pos;
            sel.end   = m_curPos;
            SetSelection(sel);
        }
        break;
    case EBlockMode::Column:
        {
            // fill 0-with selection with a single line text
            if (str && wcslen(str) && !wcschr(str, '\n') 
            && sel.start.line != sel.end.line
            && sel.start.column == sel.end.column)
            {
                Square orgSel = sel;

                UntabifyForColumnarOperation(sel);

                sel.normalize();
                sel.normalize_columns();

                int length = wcslen(str);

                Storage::NotificationDisabler disabler(m_pStorage);

                for (int line = sel.start.line; line <= sel.end.line; ++line)
                    InsertLinePart(Position{sel.start.column, line}, std::wstring_view(str, static_cast<std::size_t>(length)));
                
                disabler.Enable();

                // move to the right size of the inserted text
                pos.column = inx2pos(Position{pos2inx(pos) + length, pos.line});
                MoveTo(pos, true);
                hideSelection = false;
                // restore 0-width selection
                sel = orgSel;
                sel.start.column = pos.column;
                sel.end.column = pos.column;
                SetSelection(sel);
            }
            else
            {
                // 2014.02.04 bug fix, paste on multi-line columnar selection uses the cursor position 
                //                     instead of the beginning of selection insert at the begging of selection
                // 2014.02.06 bug fix, revisited
                sel.normalize();
                if (m_curPos == sel.end)
                {
                    pos = sel.start;
                    MoveTo(pos, true);
                }

                {
                    Square sel2;
                    sel2.start = sel2.end = m_curPos;
                    for (const wchar_t* ptr = str; *ptr; ++ptr)
                        if (*ptr == '\n') sel2.end.line++;

                    UntabifyForColumnarOperation(sel2);
                }

                Storage::NotificationDisabler disabler(m_pStorage);

                wstring buff;
                int width = 0;
                const TabColumns columns(GetTabSpacing());
                //calculate block width
                {
                    LineSplitter splitter(str);
                    while (const auto next = splitter.Next())
                    {
                        buff = columns.Untabify(next->text, 0, TabScope::Whole);
                        width = max<int>(width, buff.size());
                    }
                }

                int lastLineLen = 0;
                int line = m_curPos.line;
                {
                    LineSplitter splitter(str);
                    while (const auto next = splitter.Next())
                    {
                        buff = columns.Untabify(next->text, 0, TabScope::Whole);
                        buff.resize(width, ' ');
                        InsertLinePart(Position{m_curPos.column, line}, buff);
                        line++;
                        lastLineLen = buff.size();
                    }
                }

                disabler.Enable();

                pos.line  += line - m_curPos.line - 1;
                pos.column = inx2pos(Position{pos2inx(Position{m_curPos.column, pos.line}) + lastLineLen, pos.line});
                sel.start = m_curPos;
                sel.end   = pos;
                SetSelection(sel);
                if (GetColBlockCursorToStartAfterPaste())
                    MoveTo(pos);
            }
        }
        break;
    }

    if (putSelInUndo)
    {
        GetSelection(sel);
        PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), sel);
    }

    if (hideSelection)
        ClearSelection(true);

    AdjustCaretPosition();
    PushInUndoStack(m_curPos);
}

void EditContext::DeleteBlock (bool putSelInUndo)
{
    _CHECK_ALL_PTR_

    Square sel;
    GetSelection(sel);
    sel.normalize();
    int nLines = GetLineCount();

    if (sel.start.line < nLines 
    && (sel.start.line != nLines-1 || sel.start.column < GetLineLength(nLines-1))
    && !sel.is_empty())
    {
        UndoGroup undoGroup(*this);
        PushInUndoStack(m_curPos);
        if (putSelInUndo) 
            PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), sel);

        switch (GetBlockMode())
        {
        case EBlockMode::Stream:
            {
                // for single-line selection
                if (sel.start.line == sel.end.line)
                {
                    DeleteLinePart(sel.start.line, ColumnSpan{sel.start.column, sel.end.column});
                }
                else if (sel.start.line < nLines) // 22/07/2002 bug fix, stream block delete fails below EOF
                {
                    // delete selection, skip first and last lines
                    if (sel.end.line-sel.start.line > 1)
                        m_pStorage->DeleteLines(sel.start.line + 1, 
                            sel.end.line - sel.start.line - 1);

                    DeleteLinePart(sel.start.line, ColumnSpan{sel.start.column, OEStringA::maxlen});
                    expandVirtualSpace(Position{sel.start.column, sel.start.line});
                    DeleteLinePart(sel.start.line + 1, ColumnSpan{0, sel.end.column});
                    m_pStorage->MergeLines(sel.start.line);
                }

                MoveTo(sel.start);
            }
            ClearSelection();
            break;
        case EBlockMode::Column:
            {
                sel.normalize_columns();

                UntabifyForColumnarOperation(sel);

                Storage::NotificationDisabler disabler(m_pStorage);

                bool deleteSpace = GetColBlockDeleteSpaceAfterMove();
                std::wstring space;

                if (!deleteSpace)
                    space.resize(sel.end.column > sel.start.column
                                 ? sel.end.column - sel.start.column
                                 : sel.start.column - sel.end.column, ' ');

                for (int i(sel.start.line); i <= sel.end.line && i < nLines; i++)
                {
                    DeleteLinePart(i, ColumnSpan{sel.start.column, sel.end.column});

                    if (!deleteSpace)
                        InsertLinePart(Position{sel.start.column, i}, space);
                }

                disabler.Enable();

                Position pos;
                pos.line = m_curPos.line;
                pos.column = sel.start.column;
                MoveTo(pos);
            }
            if (GetColBlockEditMode())
            {
                sel.end.column = sel.start.column;
                SetSelection(sel);
            }
            else
                ClearSelection();
            break;
        }

        AdjustCaretPosition();
        
        if (putSelInUndo)
        {
            GetSelection(sel); // save empty selection in undo stack
            PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), sel);
        }
        PushInUndoStack(m_curPos);
    }
    else if (!sel.is_empty())
    {
        if (GetBlockMode() != EBlockMode::Column || !GetColBlockEditMode())
        {
            ClearSelection();
            MoveTo(sel.start);
        }
    }
}

void EditContext::UntabifyForColumnarOperation (Square blk)
{
    Square orgBlkPos;
    GetSelection(orgBlkPos);

    blk.normalize();
    blk.normalize_columns();
    int tabSpacing = GetTabSpacing();
    blk.start.column = (blk.start.column / tabSpacing) * tabSpacing;
    blk.end.column = (blk.end.column / tabSpacing) * tabSpacing + tabSpacing;
    SetSelection(blk);
    ScanAndReplaceText(UntabifyText, false);

    SetSelection(orgBlkPos);
}

void EditContext::ColumnarInsert (wchar_t ch)
{
    ASSERT(GetBlockMode() == EBlockMode::Column);

    Square blk;
    GetSelection(blk);
    blk.normalize();
    blk.normalize_columns();

    // Stage 6 B8/B9: everything below rewrites the Square's WHOLE row range -
    // UntabifyForColumnarOperation scans it, then DeleteBlock / InsertBlock write it
    // - so a row a collapsed fold hides would be space-padded and deleted without
    // the user ever seeing it. A zero-width block never reaches DeleteBlock at all
    // and goes straight to InsertBlock, so the delete funnel does not cover this
    // path either.
    //
    // RevealLine is the virtual EditContext hook (OEContext.h:193): a no-op for any
    // EditContext that is not a folding view, fold-aware in COEditorView. Gated on
    // ColInsertRevealLine so the behaviour can be turned off.
    if (GetColInsertRevealLine())
    {
        // RevealLine rejects out-of-range values, so blk.end.line being the
        // one-past-EOF line under CursorBeyondEOF needs no clamp here.
        for (int line = blk.start.line; line <= blk.end.line; line++)
            RevealLine(line);

        // Re-read the geometry: RevealLine runs ApplyFoldChange, which remaps the
        // caret and both selection corners. By the Stage 6 invariant documented at
        // OEView_2.cpp:1075-1082 that remap is a no-op here - every corner already
        // sits on a visible line - but re-reading costs nothing and keeps this
        // exactly equivalent to revealing before the Square was captured at all.
        GetSelection(blk);
        blk.normalize();
        blk.normalize_columns();
    }

    Position pos = GetPosition();

    int width = blk.end.column - blk.start.column;
    wstring text, line(width ? width : 1, ch);

    line += L"\r\n";
    for (int i = 0; i < blk.end.line - blk.start.line + 1; i++)
        text.append(line);

    UndoGroup undoGroup(*this);
    PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
    PushInUndoStack(pos);

    UntabifyForColumnarOperation(blk);
    if (width) DeleteBlock(false);
    MoveTo(blk.start, true/*force*/);
    InsertBlock(text.c_str(), false, width ? true : false);

    if (!width) 
    {
        pos.column++;
        blk.start.column++, blk.end.column++;
        SetSelection(blk);
        PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
    }

    MoveTo(pos);
    PushInUndoStack(pos);
}

// Spec "Editor Auto-closing and Auto-surround" §2.2 / §3.4 (decision D6): wrap every line of a
// non-zero-width column selection in its own opener/closer pair, as one undo group.
//
// The view layer decides *whether* to surround - §3.11 pair table, the AutoSurround* settings and
// the §3.2 in-string test all live there (COEditorView::AutoSurroundColumnSelection). This is the
// mechanics, and it has to live here because InsertLinePart is private to EditContext
// (OEContext.h:291-295).
//
// Same shape as the neighbouring columnar edits: normalize, one UndoGroup bracketed by
// before/after selection+cursor records (ColumnarIndent :1097-1099 and :1117-1118), untabify the
// edges, then a single batched per-line pass under a NotificationDisabler - which is what both the
// zero-width branch of InsertBlock (:747-752) and DeleteBlock's column branch (:892-910) do.
//
// Not EditContext::Insert(wchar_t) in a loop, although that would function correctly: it would
// raise 2N storage notifications and move the caret 2N times for what this does in one pass. Not
// InsertBlock either - its column branch either requires a zero-width selection (:734-736) or
// *replaces* the block contents (:764 onwards), and neither of those is a surround.
void EditContext::ColumnarSurround (wchar_t opener, wchar_t closer)
{
    ASSERT(GetBlockMode() == EBlockMode::Column);

    Square blk;
    GetSelection(blk);
    blk.normalize();
    blk.normalize_columns();

    // The caller rejects zero-width blocks: they carry no text to surround, and typing into one
    // means "put this character on every line" (ColumnarInsert's !width branch, :988-994).
    ASSERT(blk.end.column > blk.start.column);
    if (blk.end.column <= blk.start.column)
        return;

    Position pos = GetPosition();
    const int nlines = GetLineCount();

    UndoGroup undoGroup(*this);
    PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
    PushInUndoStack(pos);

    // Tabs spanning either edge become spaces first, so blk.start.column / blk.end.column pick out
    // one unambiguous character position on every affected line instead of a spot inside a tab
    // field. Takes Square by value and widens it to whole tab stops (:954-955), so blk itself is
    // left untouched and still means what it did on entry.
    UntabifyForColumnarOperation(blk);

    {
        Storage::NotificationDisabler disabler(m_pStorage);

        const wchar_t openerStr[2] = { opener, 0 };
        const wchar_t closerStr[2] = { closer, 0 };

        for (int line = blk.start.line; line <= blk.end.line && line < nlines; line++)
        {
            // Right edge before left edge. InsertLinePart takes display columns and converts with
            // pos2inx, but only after expandVirtualSpace has materialized the
            // cells the line is short - the common case, since a column block may run past
            // end-of-line. Writing the closer first leaves the opener's column valid, so neither
            // call needs an offset applied to it.
            //
            // That order also makes UndoInsert::Append unreachable. Merging needs
            // m_position.column + len == col (OEUndo.cpp:397-408), i.e. the second insert sitting
            // immediately after the first, and blk.start.column < blk.end.column rules that out.
            // A merged record would claim a 2-character insert where the buffer really gained
            // 1 + width + 1, and undoing it would eat the selected text along with the pair.
            InsertLinePart(Position{blk.end.column, line}, std::wstring_view(closerStr, 1));
            InsertLinePart(Position{blk.start.column, line}, std::wstring_view(openerStr, 1));
        }

        disabler.Enable();
    }

    // Every affected line gained exactly one column on its left, so the whole block - and the
    // caret inside it - moves right by one, leaving the originally selected text still selected.
    // SetSelection assigns m_blkPos verbatim and never touches m_curPos (:515-528), and MoveTo
    // never touches m_blkPos (OEContext_2.cpp:302-340), so both are needed and this is the order
    // ColumnarIndent uses (:1113-1115).
    blk.start.column++;
    blk.end.column++;
    SetSelection(blk);

    pos.column++;
    MoveTo(pos);

    PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
    PushInUndoStack(pos);
}

void EditContext::ColumnarIndent ()
{
    ASSERT(GetBlockMode() == EBlockMode::Column);

    Square blk;
    GetSelection(blk);
    blk.normalize();
    blk.normalize_columns();
    Position pos = GetPosition();

    UndoGroup undoGroup(*this);
    PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
    PushInUndoStack(pos);

    int nlines = GetLineCount();
    for (int line = blk.start.line; line <= blk.end.line && line < nlines; line++)
    {
        Position pos2; 
        pos2.line = line;
        pos2.column = blk.start.column;
        MoveTo(pos2);
        DoIndent(false);
    }
    int offset = GetPosition().column - blk.start.column;
    blk.end.column += offset;
    blk.start.column += offset;
    SetSelection(blk);
    pos.column += offset;
    MoveTo(pos);

    PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
    PushInUndoStack(pos);
}

void EditContext::ColumnarUndent ()
{
    ASSERT(GetBlockMode() == EBlockMode::Column);

    Square blk;
    GetSelection(blk);
    blk.normalize();
    blk.normalize_columns();

    int indentSize = GetIndentSpacing();
    int newIndent = max(0, 
        (blk.start.column / indentSize - ((blk.start.column % indentSize) ? 0 : 1)) * indentSize);

    if (newIndent == blk.start.column) return;

    int nlines = GetLineCount();
    for (int line = blk.start.line; line <= blk.end.line && line < nlines; line++)
    {
        OEStringW lineBuff;
        GetLineW(line, lineBuff);
        int len = lineBuff.length();
        const wchar_t* str = lineBuff.data();

        int indentInx = pos2inx(std::wstring_view(str, len), blk.start.column, true);
        int newIndentInx = pos2inx(std::wstring_view(str, len), newIndent, true);

        if (newIndentInx < len)
        {
            int i = min(indentInx-1, len-1);
            for (; newIndentInx <= i && iswspace(str[i]); i--) {}
            newIndent = max<int>(newIndent, inx2pos(std::wstring_view(str, len), i + 1));
        }
    }

    if (newIndent == blk.start.column) return;

    UndoGroup undoGroup(*this);
    PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
    PushInUndoStack(GetPosition());

    for (int line = blk.start.line; line <= blk.end.line; line++)
        DeleteLinePart(line, ColumnSpan{newIndent, blk.start.column});

    int offset = blk.start.column - newIndent;
    Position pos = GetPosition();
    pos.column -= offset;
    MoveTo(pos);

    blk.end.column -= offset;
    blk.start.column = newIndent;
    SetSelection(blk);

    PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
    PushInUndoStack(GetPosition());
}

void EditContext::ColumnarBackspace ()
{
    ASSERT(GetBlockMode() == EBlockMode::Column);

    Square blk;
    GetSelection(blk);
    blk.normalize();
    blk.normalize_columns();

    if (blk.end.column == blk.start.column)
    {
        if (blk.start.column > 0)
        {
            UndoGroup undoGroup(*this);
            PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
            PushInUndoStack(GetPosition());
            blk.start.column--;
            SetSelection(blk);
            DeleteBlock(false);
            blk.end.column--;
            SetSelection(blk);
            PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
        }
    }
    else
        DeleteBlock();
}

void EditContext::ColumnarDelete ()
{
    ASSERT(GetBlockMode() == EBlockMode::Column);

    Square blk;
    GetSelection(blk);
    blk.normalize();
    blk.normalize_columns();

    if (blk.end.column == blk.start.column)
    {
        UndoGroup undoGroup(*this);
        PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
        PushInUndoStack(GetPosition());
        blk.end.column++;
        SetSelection(blk);
        DeleteBlock(false);
        blk.end.column--;
        SetSelection(blk);
        PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
    }
    else
        DeleteBlock();
}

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



