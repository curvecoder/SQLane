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
    11.10.2004 improvement, columnar edit mode has been added
    11.10.2004 improvement, columnar indent and undent mode has been added (if columnar mode is on)
    2011.11.28 bug fix, insert and delete of selection do not handle tabified lines properly in the column
   mode 2016.06.14 improvement, Alternative Columnar selection mode
*/

#include "stdafx.h"

#include "Common/OEString.h"
#include "OpenEditor/BlockMode.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"
#include "OpenEditor/TabColumns.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cwctype>
#include <string>
#include <string_view>

namespace OpenEditor {

namespace {

// The column selection, its start before its end on both axes.
Square ColumnSelectionOf(const EditContext& context)
{
    Square block;
    context.GetSelection(block);
    block.normalize();
    block.normalize_columns();
    return block;
}

} // namespace

void EditContext::UntabifyForColumnarOperation(Square blk)
{
    Square selection;
    GetSelection(selection);

    blk.normalize();
    blk.normalize_columns();
    // Widened to whole tab stops, so that a tab crossing an edge of the block becomes spaces too.
    const int tabSpacing = GetTabSpacing();
    blk.start.column = (blk.start.column / tabSpacing) * tabSpacing;
    blk.end.column = ((blk.end.column / tabSpacing) * tabSpacing) + tabSpacing;
    SetSelection(blk);
    ScanAndReplaceText(UntabifyText, false);

    SetSelection(selection);
}

void EditContext::ColumnarInsert(wchar_t ch)
{
    assert(GetBlockMode() == EBlockMode::Column);

    Square blk = ColumnSelectionOf(*this);

    // The edit rewrites every line of the block, so a line a collapsed fold hides would change without the
    // user seeing it (md/CodeFolding.md B8/B9): the lines are revealed first. Revealing remaps the cursor and
    // the corners of the selection, so the block is read again.
    if (GetColInsertRevealLine()) {
        for (int line = blk.start.line; line <= blk.end.line; ++line) {
            RevealLine(line);
        }
        blk = ColumnSelectionOf(*this);
    }

    Position pos = GetPosition();

    // A selection with width has each of its columns replaced; one without width gets one character per line.
    const int width = blk.end.column - blk.start.column;
    const std::wstring row(static_cast<std::size_t>(std::max(width, 1)), ch);
    std::wstring text;
    for (int line = blk.start.line; line <= blk.end.line; ++line) {
        text += row;
        text += L"\r\n";
    }

    const UndoGroup undoGroup(*this);
    PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
    PushInUndoStack(pos);

    UntabifyForColumnarOperation(blk);
    if (width != 0) {
        DeleteBlock(false);
    }
    MoveTo(blk.start, true);
    InsertBlock(text.c_str(), false, width != 0);

    if (width == 0) {
        ++pos.column;
        ++blk.start.column;
        ++blk.end.column;
        SetSelection(blk);
        PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
    }

    MoveTo(pos);
    PushInUndoStack(pos);
}

// Wraps each line of a column selection with width in its own opener and closer, as one undo group. The view
// decides whether to surround (COEditorView::AutoSurroundColumnSelection); the writing is here because
// InsertLinePart is private. One pass under a NotificationDisabler, as the column paste and delete do,
// rather than Insert in a loop, which would notify and move the cursor twice per line.
void EditContext::ColumnarSurround(SurroundPair pair)
{
    assert(GetBlockMode() == EBlockMode::Column);

    Square blk = ColumnSelectionOf(*this);

    // The view rejects a selection without width: it has no text to surround, and typing on it puts the
    // character on each line (ColumnarInsert).
    if (blk.end.column == blk.start.column) {
        return;
    }

    Position pos = GetPosition();
    const int lastLine = std::min(blk.end.line, GetLineCount() - 1);

    const UndoGroup undoGroup(*this);
    PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
    PushInUndoStack(pos);

    // The tabs across the edges become spaces, so that both columns are one character position on each line.
    UntabifyForColumnarOperation(blk);

    Storage::NotificationDisabler disabler(&linkedStorage());
    for (int line = blk.start.line; line <= lastLine; ++line) {
        // The closer first: the column of the opener stays right. And the two inserts are never side by side,
        // so the undo cannot merge them into one insert of two characters.
        InsertLinePart(Position{blk.end.column, line}, std::wstring_view(&pair.closer, 1));
        InsertLinePart(Position{blk.start.column, line}, std::wstring_view(&pair.opener, 1));
    }
    disabler.Enable();

    // Each line gained one column on the left of the block: the selected text and the cursor move with it.
    ++blk.start.column;
    ++blk.end.column;
    SetSelection(blk);

    ++pos.column;
    MoveTo(pos);

    PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
    PushInUndoStack(pos);
}

void EditContext::ColumnarIndent()
{
    assert(GetBlockMode() == EBlockMode::Column);

    Square blk = ColumnSelectionOf(*this);
    Position pos = GetPosition();

    const UndoGroup undoGroup(*this);
    PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
    PushInUndoStack(pos);

    const int lastLine = std::min(blk.end.line, GetLineCount() - 1);
    for (int line = blk.start.line; line <= lastLine; ++line) {
        MoveTo(Position{blk.start.column, line});
        DoIndent(false);
    }

    // The block moves as far as the indent of its last line of text moved the cursor.
    const int offset = GetPosition().column - blk.start.column;
    blk.end.column += offset;
    blk.start.column += offset;
    SetSelection(blk);
    pos.column += offset;
    MoveTo(pos);

    PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
    PushInUndoStack(pos);
}

void EditContext::ColumnarUndent()
{
    assert(GetBlockMode() == EBlockMode::Column);

    Square blk = ColumnSelectionOf(*this);

    // The indent stop before the start of the block, the one at the start excluded.
    const int indentSize = GetIndentSpacing();
    const int stop = (blk.start.column / indentSize) - (blk.start.column % indentSize != 0 ? 0 : 1);
    int newIndent = std::max(0, stop * indentSize);
    if (newIndent == blk.start.column) {
        return;
    }

    // The block goes back over blanks only: it stops after the text of the line that reaches furthest.
    const int lastLine = std::min(blk.end.line, GetLineCount() - 1);
    for (int line = blk.start.line; line <= lastLine; ++line) {
        newIndent = std::max(newIndent, blanksStartBefore(line, ColumnSpan{newIndent, blk.start.column}));
    }
    if (newIndent == blk.start.column) {
        return;
    }

    const UndoGroup undoGroup(*this);
    PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
    PushInUndoStack(GetPosition());

    for (int line = blk.start.line; line <= lastLine; ++line) {
        DeleteLinePart(line, ColumnSpan{newIndent, blk.start.column});
    }

    const int offset = blk.start.column - newIndent;
    Position pos = GetPosition();
    pos.column -= offset;
    MoveTo(pos);

    blk.end.column -= offset;
    blk.start.column = newIndent;
    SetSelection(blk);

    PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), blk);
    PushInUndoStack(GetPosition());
}

int EditContext::blanksStartBefore(int line, ColumnSpan columns) const
{
    Common::OEStringW content;
    GetLineW(line, content);
    const std::wstring_view text(content.data(), content.length());
    const int length = static_cast<int>(text.size());

    const int floor = pos2inx(text, columns.start, true);
    if (floor >= length) {
        return columns.start;
    }

    int inx = std::min(pos2inx(text, columns.end, true) - 1, length - 1);
    while (inx >= floor &&
           std::iswspace(static_cast<std::wint_t>(text[static_cast<std::size_t>(inx)])) != 0) {
        --inx;
    }
    return inx2pos(text, inx + 1);
}

void EditContext::ColumnarBackspace()
{
    assert(GetBlockMode() == EBlockMode::Column);

    const Square blk = ColumnSelectionOf(*this);
    if (blk.end.column != blk.start.column) {
        DeleteBlock();
    } else if (blk.start.column > 0) {
        deleteColumn(blk, blk.start.column - 1);
    }
}

void EditContext::ColumnarDelete()
{
    assert(GetBlockMode() == EBlockMode::Column);

    const Square blk = ColumnSelectionOf(*this);
    if (blk.end.column != blk.start.column) {
        DeleteBlock();
    } else {
        deleteColumn(blk, blk.start.column);
    }
}

void EditContext::deleteColumn(Square block, int column)
{
    const UndoGroup undoGroup(*this);
    PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), block);
    PushInUndoStack(GetPosition());

    block.start.column = column;
    block.end.column = column + 1;
    SetSelection(block);
    DeleteBlock(false);

    block.end.column = column;
    SetSelection(block);
    PushInUndoStack(EBlockMode::Column, IsAltColumnarMode(), block);
}

} // namespace OpenEditor
