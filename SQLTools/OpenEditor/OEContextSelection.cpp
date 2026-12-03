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
    07.03.2003 bug fix, wrong columnar selection after undo
    26.05.2003 bug fix, selection may still be out of visible text after undo
    2016.06.14 improvement, Alternative Columnar selection mode
*/

#include "stdafx.h"

#include "OpenEditor/BlockMode.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/OEUndo.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"

namespace OpenEditor {

namespace {

// The undo stack keeps character indexes (see PushInUndoStack): back to screen columns on the lines the text
// has, a line past its end keeping the index.
Position ColumnsOf(const EditContext& context, Position saved)
{
    return Position{context.InxToPos(saved.line, saved.column), saved.line};
}

// The selection an undone or redone action saved, in the block mode it was made in. An action that saved
// none, or an empty one, leaves no selection and ends the alternative columnar mode.
void RestoreSelection(EditContext& context, const UndoContext& replayed)
{
    if (replayed.m_selMode == EBlockMode::Undefined) {
        context.ClearSelection(true);
        return;
    }
    const Square selection{ColumnsOf(context, replayed.m_selection.start),
                           ColumnsOf(context, replayed.m_selection.end)};
    context.SetBlockMode(replayed.m_selMode, replayed.m_altColumnarMode);
    if (selection.is_empty()) {
        context.ClearSelection(true);
    } else {
        context.SetSelection(selection);
    }
}

// A column selection repaints its rectangle, a stream selection its whole lines.
void RepaintSelection(EditContext& context, const Square& selection)
{
    if (context.GetBlockMode() == EBlockMode::Column) {
        context.InvalidateSquare(selection);
    } else {
        context.InvalidateLines(selection.start.line, selection.end.line);
    }
}

// Selects `stream` as a stream with the cursor at its end. The lines are repainted once more even when the
// selection was already there, as the commands that call it always did.
void SelectStreamToItsEnd(EditContext& context, const Square& stream)
{
    context.SetBlockMode(EBlockMode::Stream);
    context.MoveTo(stream.end);
    context.SetSelection(stream);
    context.InvalidateLines(stream.start.line, stream.end.line);
}

} // namespace

void EditContext::Undo()
{
    UndoContext undone(linkedStorage());
    if (!linkedStorage().Undo(undone) || undone.m_onlyStorageAffected) {
        return;
    }
    // Centered, so that the text the undo brings back is in view.
    MoveToAndCenter(ColumnsOf(*this, undone.m_position));
    RestoreSelection(*this, undone);
}

void EditContext::Redo()
{
    UndoContext redone(linkedStorage());
    if (!linkedStorage().Redo(redone) || redone.m_onlyStorageAffected) {
        return;
    }
    RestoreSelection(*this, redone);
    MoveTo(ColumnsOf(*this, redone.m_position));
}

void EditContext::ClearSelection(bool clearAltColumnarMode)
{
    if (!m_blkPos.is_empty()) {
        RepaintSelection(*this, m_blkPos);
        m_blkPos.start = m_blkPos.end;
        // A cursor forced past the end of a line or of the text (MoveTo with force, as
        // ConvertSelectionToLines does) goes back into the text once the selection is gone.
        if (m_bDirtyPosition) {
            adjustCursorPosition();
        }
    }
    if (clearAltColumnarMode && IsAltColumnarMode()) {
        m_BlockMode = EBlockMode::Stream;
        m_AltColumnarMode = false;
    }
}

void EditContext::ConvertSelectionToLines()
{
    if (GetBlockMode() != EBlockMode::Stream) {
        SetBlockMode(EBlockMode::Stream);
    }
    Square selection;
    GetSelection(selection);
    if (selection.is_empty()) {
        return;
    }
    selection.normalize();

    Square lines{Position{0, selection.start.line}, selection.end};
    // An end inside an empty line stays: there is nothing of that line to take.
    if (selection.end.column > 0 && GetLineLength(selection.end.line) != 0) {
        lines.end = Position{0, selection.end.line + 1};
    }
    if (lines != selection) {
        SetSelection(lines);
        // Forced: the end of the last line of the text is the start of a line that does not exist yet.
        MoveTo(lines.end, true);
    }
}

void EditContext::SetSelection(const Square& square, bool clearAltColumnarMode)
{
    if (m_blkPos != square) {
        ClearSelection(clearAltColumnarMode);
        m_blkPos = square;
        RepaintSelection(*this, m_blkPos);
    }
}

void EditContext::SelectAll()
{
    const int lineCount = GetLineCount();
    if (lineCount == 0) {
        return;
    }
    const int lastLine = lineCount - 1;
    SelectStreamToItsEnd(*this, Square{Position{0, 0}, Position{GetLineLength(lastLine), lastLine}});
}

void EditContext::SelectLine(int line)
{
    ClearSelection(true);
    if (line >= GetLineCount() && !GetCursorBeyondEOF()) {
        return;
    }
    SelectStreamToItsEnd(*this, Square{Position{0, line}, Position{0, line + 1}});
}

void EditContext::SelectByCursor(Position prevPos)
{
    const bool columnar = m_BlockMode == EBlockMode::Column;
    if (m_blkPos.is_empty()) {
        m_blkPos = Square{prevPos, prevPos};
    } else if (columnar) {
        InvalidateSquare(m_blkPos);
    }

    const int oldEndLine = m_blkPos.end.line;
    m_blkPos.end = GetPosition();

    if (columnar) {
        InvalidateSquare(m_blkPos);
    } else {
        InvalidateLines(oldEndLine, m_blkPos.end.line);
    }
}

} // namespace OpenEditor
