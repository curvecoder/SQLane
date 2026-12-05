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
    22.07.2002 bug fix, stream block delete fails below EOF
    03.08.2002 bug fix, block copy is too slow on 10M file
    17.08.2002 bug fix, block copy fails below EOF
    07.09.2002 bug fix, copy/paste operation loses the first blank line
    17.09.2002 performance tuning, insert/delete block operation
    2011.11.28 bug fix, insert and delete of selection do not handle tabified lines properly in the column
   mode 2014.02.04 bug fix, paste on multi-line columnar selection uses the cursor position instead of the
   beginning of selection
*/

#include "stdafx.h"

#include "Common/OEString.h"
#include "Containers/QuickArray.h"
#include "OpenEditor/BlockMode.h"
#include "OpenEditor/LineSplitter.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"
#include "OpenEditor/StorageString.h"
#include "OpenEditor/TabColumns.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace OpenEditor {

namespace {

constexpr std::wstring_view lineBreak = L"\r\n";
constexpr int endOfLine = std::numeric_limits<int>::max();

// A one-line text pasted on a column selection without width over several lines goes on each of its lines.
bool FillsColumnSelection(std::wstring_view text, const Square& selection)
{
    return !text.empty() && text.find(L'\n') == std::wstring_view::npos &&
           selection.start.line != selection.end.line && selection.start.column == selection.end.column;
}

int LineBreaksIn(std::wstring_view text)
{
    return static_cast<int>(std::count(text.begin(), text.end(), L'\n'));
}

// The lines of a text pasted as a rectangle: tabs turned into spaces, each line padded with blanks up to the
// widest one.
std::vector<std::wstring> RectangleOf(std::wstring_view text, const TabColumns& columns)
{
    std::vector<std::wstring> rows;
    std::size_t width = 0;
    LineSplitter splitter(text);
    while (const auto next = splitter.Next()) {
        rows.push_back(columns.Untabify(next->text, 0, TabScope::Whole));
        width = std::max(width, rows.back().size());
    }
    for (std::wstring& row : rows) {
        row.resize(width, L' ');
    }
    return rows;
}

} // namespace

void EditContext::GetBlock(std::wstring& str, const Square* sqr) const
{
    static_cast<void>(linkedStorage());

    Square block;
    if (sqr != nullptr) {
        block = *sqr;
    } else {
        GetSelection(block);
    }
    if (block.is_empty()) {
        return;
    }
    block.normalize();

    if (GetBlockMode() == EBlockMode::Stream) {
        appendStreamBlock(block, str);
    } else if (GetBlockMode() == EBlockMode::Column) {
        appendColumnBlock(block, str);
    }
}

void EditContext::appendStreamBlock(const Square& block, std::wstring& text) const
{
    const Storage& storage = linkedStorage();
    const int lineCount = GetLineCount();

    // Reserved at once: a block copied line by line from a 10 MB text was too slow (03.08.2002).
    std::size_t length = text.size();
    const int lastTextLine = std::min(block.end.line, lineCount - 1);
    for (int line = block.start.line; line <= lastTextLine; ++line) {
        length += static_cast<std::size_t>(storage.GetLineLengthW(line)) + lineBreak.size();
    }
    text.reserve(length);

    if (block.start.line == block.end.line) {
        line2buff(block.start.line, ColumnSpan{block.start.column, block.end.column}, text);
    } else {
        line2buff(block.start.line, ColumnSpan{block.start.column, endOfLine}, text);
        for (int line = block.start.line + 1; line < block.end.line; ++line) {
            text += lineBreak;
            // The lines below the text are empty lines of the block (17.08.2002).
            if (line < lineCount) {
                Common::OEStringW content;
                GetLineW(line, content);
                text.append(content.data(), content.length());
            }
        }
        text += lineBreak;
        line2buff(block.end.line, ColumnSpan{0, block.end.column}, text);
    }

    // A block that ends past the end of its last line takes the line break of that line.
    const bool takesLastLineBreak =
        block.end.line < lineCount ? block.end.column > GetLineLength(block.end.line) : block.end.column > 0;
    if (takesLastLineBreak) {
        text += lineBreak;
    }
}

void EditContext::appendColumnBlock(Square block, std::wstring& text) const
{
    block.normalize_columns();

    const auto rows = static_cast<std::size_t>(block.end.line - block.start.line) + 1;
    const auto width = static_cast<std::size_t>(block.end.column - block.start.column);
    text.reserve(text.size() + (rows * (width + lineBreak.size())));

    for (int line = block.start.line; line <= block.end.line; ++line) {
        if (line > block.start.line) {
            text += lineBreak;
        }
        line2buff(line, ColumnSpan{block.start.column, block.end.column}, text, SliceFill::Padded);
    }
}

void EditContext::InsertBlock(const wchar_t* str)
{
    InsertBlock(str, !GetBlockKeepMarking());
}

void EditContext::InsertBlock(const wchar_t* str, bool hideSelection, bool putSelInUndo)
{
    static_cast<void>(linkedStorage());
    const std::wstring_view text{str};

    const UndoGroup undoGroup(*this);
    PushInUndoStack(m_curPos);

    Square selection;
    GetSelection(selection);
    if (putSelInUndo) {
        PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), selection);
    }

    bool keepsSelection = !hideSelection;
    if (GetBlockMode() == EBlockMode::Stream) {
        insertStream(text);
    } else if (GetBlockMode() == EBlockMode::Column) {
        if (FillsColumnSelection(text, selection)) {
            fillColumnSelection(text, selection);
            // The selection without width stays after the text, for the next characters typed on its lines.
            keepsSelection = true;
        } else if (!text.empty()) {
            pasteRectangle(text, selection);
        }
    }

    if (putSelInUndo) {
        GetSelection(selection);
        PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), selection);
    }
    if (!keepsSelection) {
        ClearSelection(true);
    }

    AdjustCaretPosition();
    PushInUndoStack(m_curPos);
}

void EditContext::insertStream(std::wstring_view text)
{
    const Position start = m_curPos;

    LineSplitter splitter(text);
    if (const auto first = splitter.Next()) {
        if (first->broken) {
            SplitLine(m_curPos);
            InsertLinePart(m_curPos, first->text);
            insertFollowingLines(splitter);
        } else {
            InsertLinePart(m_curPos, first->text);
            const int end = pos2inx(m_curPos) + static_cast<int>(first->text.size());
            m_curPos.column = inx2pos(Position{end, m_curPos.line});
        }
        MoveTo(m_curPos);
    }

    SetSelection(Square{start, m_curPos});
}

void EditContext::insertFollowingLines(LineSplitter& splitter)
{
    // Inserted together: one storage operation for the whole lines of a large paste (17.09.2002).
    constexpr std::size_t initialLines = 1024;
    constexpr std::size_t growthLines = std::size_t{16} * 1024;
    StringArrayW lines(initialLines, Containers::GrowthStep{growthLines});

    m_curPos.column = 0;
    while (const auto next = splitter.Next()) {
        if (next->broken) {
            lines.append().assign(next->text.data(), next->text.size(), true);
        } else {
            InsertLinePart(Position{0, m_curPos.line + 1}, next->text);
            m_curPos.column = inx2pos(next->text, static_cast<int>(next->text.size()));
        }
    }

    if (lines.size() != 0) {
        linkedStorage().InsertLines(m_curPos.line + 1, lines);
    }
    m_curPos.line += static_cast<int>(lines.size()) + 1;
}

void EditContext::fillColumnSelection(std::wstring_view text, Square selection)
{
    Position cursor = m_curPos;
    UntabifyForColumnarOperation(selection);

    Square lines = selection;
    lines.normalize();
    Storage::NotificationDisabler disabler(linkedStorage());
    for (int line = lines.start.line; line <= lines.end.line; ++line) {
        InsertLinePart(Position{lines.start.column, line}, text);
    }
    disabler.Enable();

    cursor.column = inx2pos(Position{pos2inx(cursor) + static_cast<int>(text.size()), cursor.line});
    MoveTo(cursor, true);
    selection.start.column = cursor.column;
    selection.end.column = cursor.column;
    SetSelection(selection);
}

void EditContext::pasteRectangle(std::wstring_view text, Square selection)
{
    Position end = m_curPos;
    selection.normalize();
    // At the start of the selection, not at the cursor at its end (2014.02.04).
    if (m_curPos == selection.end) {
        end = selection.start;
        MoveTo(end, true);
    }
    UntabifyForColumnarOperation(
        Square{m_curPos, Position{m_curPos.column, m_curPos.line + LineBreaksIn(text)}});

    Storage::NotificationDisabler disabler(linkedStorage());
    const std::vector<std::wstring> rows = RectangleOf(text, TabColumns(GetTabSpacing()));
    int line = m_curPos.line;
    for (const std::wstring& row : rows) {
        InsertLinePart(Position{m_curPos.column, line}, row);
        ++line;
    }
    disabler.Enable();

    const int width = static_cast<int>(rows.front().size());
    end.line += static_cast<int>(rows.size()) - 1;
    end.column = inx2pos(Position{pos2inx(Position{m_curPos.column, end.line}) + width, end.line});
    SetSelection(Square{m_curPos, end});
    if (GetColBlockCursorToStartAfterPaste()) {
        MoveTo(end);
    }
}

void EditContext::DeleteBlock(bool putSelInUndo)
{
    static_cast<void>(linkedStorage());

    Square selection;
    GetSelection(selection);
    selection.normalize();
    if (selection.is_empty()) {
        return;
    }

    // From the end of the text on there is nothing to delete: the selection goes away and the cursor goes to
    // its start, except a column selection in ColBlockEditMode, which stays for typing.
    const int lineCount = GetLineCount();
    const bool startsInText =
        selection.start.line < lineCount &&
        (selection.start.line != lineCount - 1 || selection.start.column < GetLineLength(lineCount - 1));
    if (!startsInText) {
        if (GetBlockMode() != EBlockMode::Column || !GetColBlockEditMode()) {
            ClearSelection();
            MoveTo(selection.start);
        }
        return;
    }

    const UndoGroup undoGroup(*this);
    PushInUndoStack(m_curPos);
    if (putSelInUndo) {
        PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), selection);
    }

    if (GetBlockMode() == EBlockMode::Stream) {
        deleteStream(selection);
    } else if (GetBlockMode() == EBlockMode::Column) {
        deleteColumns(selection);
    }

    AdjustCaretPosition();
    if (putSelInUndo) {
        GetSelection(selection);
        PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), selection);
    }
    PushInUndoStack(m_curPos);
}

void EditContext::deleteStream(const Square& block)
{
    if (block.start.line == block.end.line) {
        DeleteLinePart(block.start.line, ColumnSpan{block.start.column, block.end.column});
    } else {
        Storage& storage = linkedStorage();
        if (block.end.line - block.start.line > 1) {
            storage.DeleteLines(block.start.line + 1, block.end.line - block.start.line - 1);
        }
        DeleteLinePart(block.start.line, ColumnSpan{block.start.column, endOfLine});
        expandVirtualSpace(block.start);
        DeleteLinePart(block.start.line + 1, ColumnSpan{0, block.end.column});
        storage.MergeLines(block.start.line);
    }

    MoveTo(block.start);
    ClearSelection();
}

void EditContext::deleteColumns(Square block)
{
    block.normalize_columns();
    UntabifyForColumnarOperation(block);

    // Off, blanks take the place of the columns, and the text on their right stays where it was.
    const bool keepsBlanks = !GetColBlockDeleteSpaceAfterMove();
    const std::wstring blanks(static_cast<std::size_t>(block.end.column - block.start.column), L' ');

    const int lastLine = std::min(block.end.line, GetLineCount() - 1);
    Storage::NotificationDisabler disabler(linkedStorage());
    for (int line = block.start.line; line <= lastLine; ++line) {
        DeleteLinePart(line, ColumnSpan{block.start.column, block.end.column});
        if (keepsBlanks) {
            InsertLinePart(Position{block.start.column, line}, blanks);
        }
    }
    disabler.Enable();

    MoveTo(Position{block.start.column, m_curPos.line});
    if (GetColBlockEditMode()) {
        block.end.column = block.start.column;
        SetSelection(block);
    } else {
        ClearSelection();
    }
}

} // namespace OpenEditor
