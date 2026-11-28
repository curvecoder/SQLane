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
    29.06.2003 improvement, "Restrict cursor" has been replaced with "Cursor beyond EOL" and "Cursor beyond
   EOF" 09.01.2003 bug fix, template cannot be expanded properly for a word at the end of line 10.09.2025 bug
   fix, unintended appending to existing buffer
*/

#include "stdafx.h"

#include "Common/MyUtf.h"
#include "Common/OEString.h"
#include "OpenEditor/DelimitersMap.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"
#include "OpenEditor/TabColumns.h"
#include "OpenEditor/WordBounds.h"

#include <algorithm>
#include <cwctype>
#include <iterator>
#include <string>
#include <string_view>

// An editor without a text throws from linkedStorage() before a move changes anything: the functions that
// would change the cursor before reading the text ask for the storage first.

namespace OpenEditor {

namespace {

// Repaints the line the cursor leaves and the line it reaches, when the current line is highlighted.
class LineWatcher {
public:
    explicit LineWatcher(EditContext& context) : m_context(&context), m_line(context.GetPosition().line) {}
    LineWatcher(const LineWatcher&) = delete;
    LineWatcher& operator=(const LineWatcher&) = delete;
    LineWatcher(LineWatcher&&) = delete;
    LineWatcher& operator=(LineWatcher&&) = delete;

    ~LineWatcher()
    {
        const int line = m_context->GetPosition().line;
        if (m_context->IsCurrentLineHighlighted() && m_line != line) {
            m_context->InvalidateLines(m_line, m_line);
            m_context->InvalidateLines(line, line);
        }
    }

private:
    EditContext* m_context;
    int m_line;
};

// A line of the text, read once from the storage.
class LineText {
public:
    LineText(const EditContext& context, int line) { context.GetLineW(line, m_text); }

    [[nodiscard]] std::wstring_view View() const { return {m_text.data(), m_text.length()}; }

private:
    Common::OEStringW m_text;
};

bool IsBlank(wchar_t ch)
{
    return std::iswspace(static_cast<std::wint_t>(ch)) != 0;
}

DelimiterRun RunOf(bool hurry)
{
    return hurry ? DelimiterRun::Whole : DelimiterRun::Single;
}

DelimitersMap DelimitersFor(const EditContext& context, const char* delims)
{
    if (delims == nullptr) {
        return context.GetDelimiters();
    }
    return DelimitersMap(Common::wstr(delims));
}

Position NonNegative(Position pos)
{
    return Position{std::max(0, pos.column), std::max(0, pos.line)};
}

// Where a position lands when the settings keep the cursor inside the text: on the last line at most unless
// it may go beyond the end of the text, and within the line it lands on unless it may go beyond the end of
// a line.
Position BoundedToText(const EditContext& context, Position pos)
{
    const bool beyondLines = context.GetCursorBeyondEOL();
    const bool beyondText = context.GetCursorBeyondEOF();
    if (beyondLines && beyondText) {
        return pos;
    }
    const int lines = context.GetLineCount();
    if (lines == 0) {
        return Position{};
    }
    if (!beyondText) {
        pos.line = std::min(pos.line, lines - 1);
    }
    if (!beyondLines) {
        pos.column = std::min(pos.column, context.GetLineLength(pos.line));
    }
    return pos;
}

// The column a vertical move lands on: the column kept for vertical moves, within the line unless the
// cursor may go beyond its end.
int VerticalColumn(const EditContext& context, int line, int kept, bool force)
{
    if (force || context.GetCursorBeyondEOL()) {
        return kept;
    }
    return std::min(kept, context.GetLineLength(line));
}

} // namespace

bool EditContext::GoToUp(bool force)
{
    static_cast<void>(linkedStorage());

    if (!force && m_bDirtyPosition && adjustCursorPosition()) {
        return false;
    }

    const LineWatcher watcher(*this);

    // The landing line comes from NextNavigableLine instead of being m_curPos.line - 1 outright. With
    // folding on the view redirects the step over any lines hidden inside a collapsed run, so one arrow
    // press moves one visible ROW and a step that would land inside a fold lands on that fold's anchor
    // instead (md/CodeFolding.md stage 5, D4 and D5). It returns -1 when nothing visible is above.
    const int target = NextNavigableLine(m_curPos.line, -1);
    if (target < 0) {
        return false;
    }
    m_curPos.line = target;
    m_curPos.column = VerticalColumn(*this, target, m_orgHrzPos, force);
    m_curPos.column = adjustPosByTab(m_curPos);
    return true;
}

bool EditContext::GoToDown(bool force)
{
    if (!force && m_bDirtyPosition && adjustCursorPosition()) {
        return false;
    }

    const LineWatcher watcher(*this);

    const int lines = GetLineCount();
    // As in GoToUp the step goes through the view so that it lands on a VISIBLE line and one press clears a
    // whole collapsed run. NextNavigableLine reports `lines` when nothing visible is below, and that is
    // precisely the one-past-EOF line "Cursor beyond end of file" parks the caret on.
    const int target = NextNavigableLine(m_curPos.line, +1);
    if (target < 0 || (target >= lines && !force && !GetCursorBeyondEOF())) {
        return false;
    }
    m_curPos.line = target;
    m_curPos.column = VerticalColumn(*this, target, m_orgHrzPos, force);
    m_curPos.column = adjustPosByTab(m_curPos);
    return true;
}

bool EditContext::GoToLeft(bool force)
{
    static_cast<void>(linkedStorage());

    if (!force && m_bDirtyPosition && adjustCursorPosition()) {
        return false;
    }

    if (m_curPos.column > 0) {
        // The column kept for vertical moves is the one snapped to the tab, so that a vertical move over
        // leading tabs and spaces does not drift (17.04.2002 fix).
        m_curPos.column = adjustPosByTab(Position{m_curPos.column - 1, m_curPos.line});
        m_orgHrzPos = m_curPos.column;
        return true;
    }
    if (m_curPos.line <= 0) {
        return false;
    }

    const LineWatcher watcher(*this);
    if (!GoToUp()) {
        return false;
    }
    GoToEnd();
    return true;
}

bool EditContext::GoToRight(bool force)
{
    if (!force && m_bDirtyPosition && adjustCursorPosition()) {
        return false;
    }

    const int lines = GetLineCount();
    if (force || GetCursorBeyondEOL() || m_curPos.column < GetLineLength(m_curPos.line)) {
        // Snapped to the tab as in GoToLeft.
        m_curPos.column = adjustPosByTab(Position{m_curPos.column + 1, m_curPos.line}, TabSnap::After);
        m_orgHrzPos = m_curPos.column;
        return true;
    }
    if (m_curPos.line >= lines - 1) {
        return false;
    }

    const LineWatcher watcher(*this);
    if (!GoToDown()) {
        return false;
    }
    GoToStart();
    return true;
}

bool EditContext::GoToTop()
{
    static_cast<void>(linkedStorage());

    const LineWatcher watcher(*this);

    if (m_curPos.line <= 0 && m_curPos.column <= 0) {
        return false;
    }
    m_curPos = Position{};
    m_orgHrzPos = 0;
    return true;
}

bool EditContext::GoToBottom()
{
    const LineWatcher watcher(*this);

    const int lines = GetLineCount();
    const Position bottom = lines > 0 ? Position{GetLineLength(lines - 1), lines - 1} : Position{};
    if (m_curPos == bottom) {
        return false;
    }
    m_curPos = bottom;
    m_orgHrzPos = bottom.column;
    return true;
}

bool EditContext::GoToStart(bool force)
{
    if (!force && m_bDirtyPosition && adjustCursorPosition()) {
        return false;
    }

    if (m_curPos.column <= 0 && m_orgHrzPos <= 0) {
        return false;
    }
    m_curPos.column = 0;
    m_orgHrzPos = 0;
    return true;
}

bool EditContext::GoToEnd(bool force)
{
    if (!force && m_bDirtyPosition && adjustCursorPosition()) {
        return false;
    }

    if (m_curPos.line >= GetLineCount()) {
        return GoToStart();
    }
    const int length = GetLineLength(m_curPos.line);
    if (m_curPos.column == length) {
        return false;
    }
    m_curPos.column = length;
    m_orgHrzPos = length;
    return true;
}

bool EditContext::WordRight()
{
    if (m_bDirtyPosition && adjustCursorPosition()) {
        return false;
    }

    const Position pos = wordRight(true);
    const bool moved = m_curPos != pos;
    MoveTo(pos);
    return moved;
}

bool EditContext::WordLeft()
{
    if (m_bDirtyPosition && adjustCursorPosition()) {
        return false;
    }

    const Position pos = wordLeft(true);
    const bool moved = m_curPos != pos;
    MoveTo(pos);
    return moved;
}

bool EditContext::MoveTo(Position pos, bool force)
{
    static_cast<void>(linkedStorage());

    const LineWatcher watcher(*this);

    m_curPos = force ? NonNegative(pos) : BoundedToText(*this, NonNegative(pos));
    m_orgHrzPos = m_curPos.column;
    if (force) {
        m_bDirtyPosition = true;
    }
    // A forced position may stay past the ends of the text, but not inside a tab, unlike AdjustPosition.
    m_curPos.column = adjustPosByTab(m_curPos);

    AdjustCaretPosition();
    return true;
}

void EditContext::AdjustPosition(Position& pos, bool force) const
{
    static_cast<void>(linkedStorage());

    pos = NonNegative(pos);
    if (force) {
        return;
    }
    pos = BoundedToText(*this, pos);
    pos.column = adjustPosByTab(pos);
}

bool EditContext::SmartGoToStart()
{
    // Home goes to the start of the text of the line, then to column 0, when the settings ask for it.
    if (m_curPos.line >= GetLineCount() || !GetSettings().GetUseSmartHome()) {
        return GoToStart();
    }

    const LineText text(*this, m_curPos.line);
    const std::wstring_view line = text.View();
    const auto blanks = std::distance(line.begin(), std::find_if_not(line.begin(), line.end(), IsBlank));
    const int textStart = inx2pos(line, static_cast<int>(blanks));

    m_orgHrzPos = m_curPos.column == textStart ? 0 : textStart;
    const bool moved = m_curPos.column != m_orgHrzPos;
    m_curPos.column = m_orgHrzPos;
    return moved;
}

bool EditContext::SmartGoToEnd()
{
    // End goes after the text of the line, then after its trailing blanks, when the settings ask for it.
    if (m_curPos.line >= GetLineCount() || !GetSettings().GetUseSmartEnd()) {
        return GoToEnd();
    }

    const LineText text(*this, m_curPos.line);
    const std::wstring_view line = text.View();
    const auto throughText =
        std::distance(std::find_if_not(line.rbegin(), line.rend(), IsBlank), line.rend());
    const int textEnd = inx2pos(line, static_cast<int>(throughText));

    m_orgHrzPos = m_curPos.column == textEnd ? inx2pos(line, static_cast<int>(line.length())) : textEnd;
    const bool moved = m_curPos.column != m_orgHrzPos;
    m_curPos.column = m_orgHrzPos;
    return moved;
}

Position EditContext::wordRight(bool hurry)
{
    Position pos = m_curPos;
    const int lines = GetLineCount();
    bool blanksOnly = false;

    if (pos.line >= lines || pos.column >= GetLineLength(pos.line)) {
        pos = Position{0, pos.line + 1};
        if (pos.line >= lines) {
            return pos;
        }
        blanksOnly = true;
    }

    const LineText text(*this, pos.line);
    const std::wstring_view line = text.View();
    const WordBounds bounds(line, GetDelimiters());
    const int first = pos2inx(line, pos.column);
    const int next = blanksOnly ? bounds.AfterBlanks(first) : bounds.NextWordStart(first, RunOf(hurry));
    pos.column = inx2pos(line, next);
    return pos;
}

Position EditContext::wordLeft(bool hurry)
{
    Position pos = m_curPos;
    const int lines = GetLineCount();

    if (pos.line >= lines) { // on the virtual lines below the text
        if (pos.column != 0) {
            return Position{0, pos.line};
        }
        --pos.line;
        if (pos.line >= lines) {
            return pos;
        }
        pos.column = GetLineLength(pos.line);
    }
    if (pos.column == 0) { // at the start of a line
        if (pos.line == 0) {
            return pos;
        }
        --pos.line;
        pos.column = GetLineLength(pos.line);
    }

    const LineText text(*this, pos.line);
    const std::wstring_view line = text.View();
    // From the end of the previous line, the search starts on the null character after it.
    const int before = pos.line == m_curPos.line ? 1 : 0;
    const int last = std::max(0, pos2inx(line, pos.column) - before);
    const WordBounds bounds(line, GetDelimiters());
    pos.column = inx2pos(line, bounds.PreviousWordStart(last, RunOf(hurry)));
    return pos;
}

bool EditContext::WordFromPoint(Position pos, Square& sqr, const char* delims) const
{
    const int lines = GetLineCount();
    sqr.clear();
    if (pos.line >= lines || pos.column > GetLineLength(pos.line)) {
        return false;
    }

    const LineText text(*this, pos.line);
    const std::wstring_view line = text.View();
    const DelimitersMap delimiters = DelimitersFor(*this, delims);
    const auto word = WordBounds(line, delimiters).WordAt(pos2inx(line, pos.column));
    if (!word) {
        return false;
    }
    sqr =
        Square{Position{inx2pos(line, word->start), pos.line}, Position{inx2pos(line, word->end), pos.line}};
    return true;
}

bool EditContext::WordOrSpaceFromPoint(Position pos, Square& sqr, const char* delims) const
{
    const int lines = GetLineCount();
    sqr.clear();
    if (pos.line >= lines) {
        return false;
    }

    const LineText text(*this, pos.line);
    const std::wstring_view line = text.View();
    if (line.empty()) {
        return false;
    }
    const DelimitersMap delimiters = DelimitersFor(*this, delims);
    const auto run = WordBounds(line, delimiters).RunAroundDelimiter(pos2inx(line, pos.column, true));
    if (!run) {
        return WordFromPoint(pos, sqr, delims);
    }
    sqr = Square{Position{inx2pos(line, run->start), pos.line}, Position{inx2pos(line, run->end), pos.line}};
    return true;
}

bool EditContext::GetBlockOrWordUnderCursor(std::wstring& buff, Square& sqr, bool onlyOneLine,
                                            const char* delims)
{
    static_cast<void>(linkedStorage());

    // Both cleared first: a buffer still holding an earlier word was appended to (10.09.2025 fix), and a
    // stale square made template expansion loop (26.07.2002 fix).
    buff.clear();
    sqr.clear();

    if (IsSelectionEmpty()) {
        WordFromPoint(GetPosition(), sqr, delims);
    } else {
        GetSelection(sqr);
        sqr.normalize();
        if (onlyOneLine && sqr.end.line != sqr.start.line) {
            return false;
        }
    }

    if (sqr.is_empty()) {
        return false;
    }
    GetBlock(buff, &sqr);
    return !buff.empty();
}

} // namespace OpenEditor
