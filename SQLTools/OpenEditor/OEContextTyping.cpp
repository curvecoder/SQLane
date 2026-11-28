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
*/

#include "stdafx.h"

#include "OpenEditor/BlockMode.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"
#include "OpenEditor/TabColumns.h"

#include <string>
#include <string_view>

namespace OpenEditor {

namespace {

// Deletes a span as a stream selection, whatever the block mode, then gives the block mode back unless the
// alternative columnar mode was on, which a stream selection ends.
void DeleteAsStream(EditContext& context, const Square& span)
{
    const EBlockMode blockMode = context.GetBlockMode();
    const bool altColumnarMode = context.IsAltColumnarMode();
    context.SetBlockMode(EBlockMode::Stream);
    context.SetSelection(span);
    context.DeleteBlock(false);
    if (!altColumnarMode) {
        context.SetBlockMode(blockMode);
    }
    context.AdjustCaretPosition();
}

} // namespace

// The undo stack keeps character indexes, not screen columns: a column inside a tab would come back
// elsewhere.
void EditContext::PushInUndoStack(Position pos)
{
    pos.column = pos2inx(pos, true);
    linkedStorage().PushInUndoStack(pos);
}

void EditContext::PushInUndoStack(EBlockMode mode, bool altColumnarMode, Square sel)
{
    sel.start.column = pos2inx(sel.start, true);
    sel.end.column = pos2inx(sel.end, true);
    linkedStorage().PushInUndoStack(mode, altColumnarMode, sel);
}

std::wstring EditContext::blanksBetween(ColumnSpan columns) const
{
    return TabColumns(GetTabSpacing())
        .Padding(columns, GetTabExpand() ? PaddingFill::Spaces : PaddingFill::Tabs);
}

void EditContext::expandVirtualSpace(Position at)
{
    Storage& storage = linkedStorage();
    storage.ExpandLinesTo(at.line);

    const int length = GetLineLength(at.line);
    if (at.column > length) {
        const std::wstring blanks = blanksBetween(ColumnSpan{length, at.column});
        storage.InsertLinePart(at.line, storage.GetLineLengthW(at.line), blanks.c_str(),
                               static_cast<int>(blanks.size()));
    }
}

void EditContext::InsertLinePart(Position at, std::wstring_view text)
{
    expandVirtualSpace(at);
    linkedStorage().InsertLinePart(at.line, pos2inx(at), text.data(), static_cast<int>(text.size()));
}

void EditContext::DeleteLinePart(int line, ColumnSpan columns)
{
    if (line < GetLineCount()) {
        linkedStorage().DeleteLinePart(line, pos2inx(Position{columns.start, line}),
                                       pos2inx(Position{columns.end, line}));
    }
}

void EditContext::SplitLine(Position at)
{
    if (at.line < GetLineCount()) {
        linkedStorage().SplitLine(at.line, pos2inx(at, true));
    }
}

void EditContext::Insert(wchar_t chr)
{
    Storage& storage = linkedStorage();

    if (chr == L'\r') {
        DoCarriageReturn();
    } else if (chr == L'\t') {
        DoIndent();
    } else {
        const UndoGroup undoGroup(*this);
        expandVirtualSpace(m_curPos);
        storage.Insert(chr, m_curPos.line, pos2inx(m_curPos));
        GoToRight(true);
    }
}

void EditContext::Backspace()
{
    Storage& storage = linkedStorage();

    const bool inText = m_curPos.line < GetLineCount();
    const int length = inText ? GetLineLength(m_curPos.line) : 0;
    if (!inText || m_curPos.column > length) {
        backspaceBeyondEnd(length);
        return;
    }

    const UndoGroup undoGroup(*this);
    if (m_curPos.column > 0) {
        deleteCharacterBeforeCursor();
    } else if (GoToLeft()) {
        storage.Delete(m_curPos.line, pos2inx(m_curPos, true));
    }
}

void EditContext::deleteCharacterBeforeCursor()
{
    Storage& storage = linkedStorage();

    const int index = pos2inx(m_curPos) - 1;
    // A column within the line, past its start, always has a character before it; a column that had none
    // would only move the cursor left, as in virtual space.
    if (index < 0 || index >= storage.GetLineLengthW(m_curPos.line)) {
        GoToLeft();
        return;
    }

    const wchar_t chr = storage.GetCharW(m_curPos.line, index);
    storage.Delete(m_curPos.line, index);
    if (chr == L'\t') {
        m_curPos.column = inx2pos(Position{index, m_curPos.line});
        m_orgHrzPos = m_curPos.column;
    } else {
        GoToLeft();
    }
}

// Past the end of the line, Backspace only moves the cursor: to the end of the line when it is within one
// indent of it, otherwise back by one indent.
void EditContext::backspaceBeyondEnd(int lineLength)
{
    if (m_curPos.column <= 0) {
        GoToLeft();
        return;
    }

    const int indentSize = GetIndentSpacing();
    const int lastIndent = (lineLength / indentSize + 1) * indentSize;
    if (m_curPos.column <= lastIndent) {
        GoToEnd();
    } else {
        DoUndent();
    }
}

void EditContext::Overwrite(wchar_t chr)
{
    Storage& storage = linkedStorage();
    const UndoGroup undoGroup(*this);

    if (chr == L'\r') {
        if (GoToDown()) {
            GoToStart();
        }
    } else if (chr == L'\t') {
        DoIndent();
    } else {
        expandVirtualSpace(Position{m_curPos.column + 1, m_curPos.line});
        storage.Overwrite(chr, m_curPos.line, pos2inx(m_curPos));
        GoToRight(true);
    }
}

void EditContext::Delete()
{
    if (m_curPos.line < GetLineCount()) {
        const UndoGroup undoGroup(*this);
        expandVirtualSpace(m_curPos);
        linkedStorage().Delete(m_curPos.line, pos2inx(m_curPos));
    }
}

void EditContext::DeleteLine()
{
    if (m_curPos.line < GetLineCount()) {
        const UndoGroup undoGroup(*this);

        // The notification handlers can move the cursor: it goes back to where the line was deleted.
        const Position pos = GetPosition();
        linkedStorage().DeleteLine(pos.line);
        MoveTo(pos);

        AdjustCaretPosition();
        ClearSelection(true);
    }
}

void EditContext::DeleteWordToLeft()
{
    const Square span{m_curPos, wordLeft(false)};
    if (!span.is_empty()) {
        DeleteAsStream(*this, span);
    }
}

void EditContext::DeleteWordToRight()
{
    const Square span{wordRight(false), m_curPos};
    if (!span.is_empty()) {
        DeleteAsStream(*this, span);
    }
}

} // namespace OpenEditor
