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
    14.08.2002 bug fix, indent/undent block does not work if selection is not normalized
    16.03.2003 bug fix, autoindent always uses a previos line as base even the line is empty
    24.10.2004 improvement, indent and undent align each line individually to the neatest indent level
    2011.09.18 improvement, block indent keeps a selection anchored to a text
    2011.09.18 bug fix, block undent does not work correctly if tab size > indent size
*/

#include "stdafx.h"

#include "Common/OEString.h"
#include "OpenEditor/IndentType.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/OESmartIndent.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"
#include "OpenEditor/TabColumns.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cwctype>
#include <optional>
#include <string>
#include <string_view>

namespace OpenEditor {

namespace {

std::wstring TextOf(const EditContext& context, int line)
{
    Common::OEStringW text;
    context.GetLineW(line, text);
    return {text.data(), text.length()};
}

// The character index just past the blanks that start a line.
int IndentEnd(std::wstring_view text)
{
    return static_cast<int>(
        std::find_if_not(text.begin(), text.end(),
                         [](wchar_t chr) { return std::iswspace(static_cast<std::wint_t>(chr)) != 0; }) -
        text.begin());
}

// What was typed on a line after its indentation, up to the cursor, which does not precede it.
std::wstring_view Typed(std::wstring_view text, int indentEnd, int caretIndex)
{
    return text.substr(static_cast<std::size_t>(indentEnd), static_cast<std::size_t>(caretIndex - indentEnd));
}

bool IsBlank(std::wstring_view text)
{
    return IndentEnd(text) == static_cast<int>(text.size());
}

int NextIndentStop(int column, int indentSize)
{
    return (column / indentSize + 1) * indentSize;
}

// The last indent stop before the column, so that Tab then Shift+Tab come back where they started.
int PreviousIndentStop(int column, int indentSize)
{
    if (column <= 0) {
        return 0;
    }
    return (column - 1) / indentSize * indentSize;
}

bool IsCloser(wchar_t chr)
{
    return chr == L')' || chr == L']' || chr == L'}';
}

// The keywords whose completion pulls a line back out of the block it was indented into, without regard to
// case. A match is only a gate: SmartIndent::DedentLevel decides.
bool IsDedentWord(std::wstring_view word)
{
    static constexpr std::array<std::wstring_view, 6> keywords{L"end",       L"else", L"elsif",
                                                               L"exception", L"when", L"begin"};
    const auto sameLetter = [](wchar_t left, wchar_t right) {
        return std::towlower(static_cast<std::wint_t>(left)) ==
               std::towlower(static_cast<std::wint_t>(right));
    };
    return std::any_of(keywords.begin(), keywords.end(), [&](std::wstring_view keyword) {
        return keyword.size() == word.size() &&
               std::equal(keyword.begin(), keyword.end(), word.begin(), sameLetter);
    });
}

// With tabs wider than the indent, an indent stop can fall inside a tab.
bool FallsInsideTab(int column, int tabSize, int indentSize)
{
    return tabSize > indentSize && column % tabSize != 0;
}

// The rules of the language when the indentation is EIndent::Smart: without them, nothing can dedent.
const SmartIndent* SmartRules(const EditContext& context)
{
    if (context.GetIndentType() != static_cast<int>(EIndent::Smart)) {
        return nullptr;
    }
    return FindSmartIndent(context.GetSettings().GetLanguage());
}

// Moves an end of the selection that lies on the line, at or after its text, with the text. A selection on a
// single line has both ends there.
bool FollowText(Position& end, int line, int fromColumn, int toColumn)
{
    if (end.line != line || end.column < fromColumn) {
        return false;
    }
    end.column += toColumn - fromColumn;
    return true;
}

} // namespace

void EditContext::DoIndent(bool moveOnly)
{
    const UndoGroup undoGroup(*this);

    const Position pos = GetPosition();
    const int newColumn = NextIndentStop(pos.column, GetIndentSpacing());

    // Where the cursor can go beyond the end of a line, Tab past the text only moves it.
    const bool insideText = pos.line < GetLineCount() && pos.column < GetLineLength(pos.line);
    if (!moveOnly && (!GetCursorBeyondEOL() || insideText)) {
        InsertLinePart(pos, blanksBetween(ColumnSpan{pos.column, newColumn}));
    }
    MoveTo(Position{newColumn, pos.line});
}

void EditContext::DoUndent()
{
    const Position pos = GetPosition();
    MoveTo(Position{PreviousIndentStop(pos.column, GetIndentSpacing()), pos.line});
}

void EditContext::DoCarriageReturn()
{
    Storage& storage = linkedStorage();
    const UndoGroup undoGroup(*this);

    const int column =
        m_curPos.line < GetLineCount() ? std::min(m_curPos.column, GetLineLength(m_curPos.line)) : 0;
    const Position split{column, m_curPos.line};
    expandVirtualSpace(split);
    storage.Insert(L'\r', split.line, pos2inx(split));

    // GoToStart fails at column 0: a line split there goes down as it is, without indentation.
    if (GoToDown(true) && GoToStart(true)) {
        indentNewLine();
    }
    PushInUndoStack(m_curPos);
}

void EditContext::indentNewLine()
{
    const int indentType = GetIndentType();
    const bool smart = indentType == static_cast<int>(EIndent::Smart);
    if (!smart && indentType != static_cast<int>(EIndent::Auto)) {
        return;
    }

    const int line = GetPosition().line;
    // Enter can land inside the indentation of a line, leaving a blank head whose column is not the level the
    // rules read that line at.
    if (smart) {
        clearLineIfBlank(line - 1);
    }

    int column = autoIndentColumn(line);
    if (smart) {
        if (const std::optional<int> smartColumn = smartIndentColumn(Position{column, line})) {
            // The new line is the tail of a split and can already carry the indentation of the head: the
            // rules own it, so it is cleared, or the two would add up.
            clearLeadingWhitespace(line);
            column = *smartColumn;
        }
    }
    insertAutoIndent(Position{column, line});
}

int EditContext::autoIndentColumn(int line) const
{
    for (int base = line - 1; base >= 0; --base) {
        const std::wstring text = TextOf(*this, base);
        if (!text.empty()) {
            return inx2pos(text, IndentEnd(text));
        }
    }
    return 0;
}

std::optional<int> EditContext::smartIndentColumn(Position base) const
{
    const SmartIndent* rules = FindSmartIndent(GetSettings().GetLanguage());
    if (rules == nullptr) {
        return std::nullopt;
    }

    // Enter split the line of the cursor: what follows column 0 is the tail of the same statement, whose
    // first token says whether it dedents under its opener or keeps continuing.
    const SmartIndentInfo info = rules->Compute(linkedStorage(), base.line, SmartIndent::kWholeLine);
    if (!info.confident || info.inComment || info.inString) {
        return std::nullopt;
    }
    // The levels are negative for a tail that starts with END, ELSE, ELSIF, EXCEPTION, WHEN or ')'.
    return std::max(0, base.column + (info.levels * GetIndentSpacing()));
}

void EditContext::insertAutoIndent(const Position& base)
{
    if (!GetCursorBeyondEOL() || GetLineLength(base.line) != 0) {
        InsertLinePart(Position{0, base.line}, blanksBetween(ColumnSpan{0, base.column}));
    }
    MoveTo(base, true);
}

void EditContext::clearLeadingWhitespace(int line)
{
    const std::wstring text = TextOf(*this, line);
    const int indentEnd = IndentEnd(text);
    if (indentEnd > 0) {
        DeleteLinePart(line, ColumnSpan{0, inx2pos(text, indentEnd)});
    }
}

void EditContext::clearLineIfBlank(int line)
{
    if (const std::wstring text = TextOf(*this, line); !text.empty() && IsBlank(text)) {
        clearLeadingWhitespace(line);
    }
}

int EditContext::smartDedentColumn(Position caret) const
{
    const SmartIndent* rules = SmartRules(*this);
    if (rules == nullptr || caret.line >= GetLineCount()) {
        return -1;
    }

    const std::wstring text = TextOf(*this, caret.line);
    const int indentEnd = IndentEnd(text);
    // Only what precedes the cursor counts: the `end` of `x := 1; end` does not start the line. The cursor
    // can stand beyond the end of the line.
    const int caretIndex = std::min(pos2inx(caret), static_cast<int>(text.size()));
    if (caretIndex <= indentEnd) {
        return -1;
    }

    // A closing bracket first on the line, or a closing keyword alone up to the cursor (`end_x` is not one).
    const std::wstring_view typed = Typed(text, indentEnd, caretIndex);
    if (!IsCloser(typed.front()) && !IsDedentWord(typed)) {
        return -1;
    }

    // The index of the cursor, not SmartIndent::kWholeLine: the rest of the line has not been typed yet, and
    // its words would decide the level.
    const int level = rules->DedentLevel(linkedStorage(), caret.line, caretIndex);
    return level < 0 ? -1 : level * GetIndentSpacing();
}

bool EditContext::completesDedentToken(wchar_t chr, Position caret) const
{
    if (SmartRules(*this) == nullptr || caret.line >= GetLineCount()) {
        return false;
    }

    const std::wstring text = TextOf(*this, caret.line);
    const int indentEnd = IndentEnd(text);
    const int caretIndex = std::min(pos2inx(caret), static_cast<int>(text.size()));
    if (caretIndex < indentEnd) {
        return false;
    }

    // A closing bracket dedents where the first token of the line stands; a quote is its own opener.
    if (IsCloser(chr)) {
        return caretIndex == indentEnd;
    }
    std::wstring word(Typed(text, indentEnd, caretIndex));
    word += chr;
    return IsDedentWord(word);
}

int EditContext::setLineIndent(int wantColumn, Position caret)
{
    const int line = caret.line;
    if (line >= GetLineCount()) {
        return 0;
    }

    const std::wstring text = TextOf(*this, line);
    const int indentEnd = IndentEnd(text);
    const int haveColumn = inx2pos(text, indentEnd);
    if (haveColumn == wantColumn) {
        return 0;
    }

    if (indentEnd > 0) {
        DeleteLinePart(line, ColumnSpan{0, haveColumn});
    }
    const std::wstring blanks = blanksBetween(ColumnSpan{0, wantColumn});
    if (!blanks.empty()) {
        InsertLinePart(Position{0, line}, blanks);
    }

    // Forced, so that the column kept for up and down follows the text: otherwise the next arrow would land
    // where the cursor used to be.
    MoveTo(Position{std::max(0, caret.column - haveColumn + wantColumn), caret.line}, true);

    // Characters, not columns: the automatic closing pairs are shifted by it.
    return static_cast<int>(blanks.size()) - indentEnd;
}

int EditContext::undentTargetColumn(int line) const
{
    if (line >= GetLineCount()) {
        return -1;
    }

    // A blank line has no first token for a level to belong to; a line flush left would give an undo step
    // that changes nothing.
    const std::wstring text = TextOf(*this, line);
    if (IsBlank(text)) {
        return -1;
    }
    const int haveColumn = inx2pos(text, IndentEnd(text));
    if (haveColumn <= 0) {
        return -1;
    }
    return PreviousIndentStop(haveColumn, GetIndentSpacing());
}

void EditContext::IndentBlock()
{
    shiftBlock(BlockShift::Indent);
}

void EditContext::UndentBlock()
{
    shiftBlock(BlockShift::Undent);
}

void EditContext::shiftBlock(BlockShift shift)
{
    Storage& storage = linkedStorage();

    Square sel;
    GetSelection(sel);
    const bool selectionSwapped = sel.normalize();
    if (sel.is_empty()) {
        return;
    }

    const UndoGroup undoGroup(*this);
    PushInUndoStack(m_curPos);
    PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), sel);

    // A selection that ends at column 0 leaves its last line out.
    const int lineLimit = std::min(GetLineCount(), sel.end.column == 0 ? sel.end.line : sel.end.line + 1);
    bool selectionChanged = false;

    Storage::NotificationDisabler disabler(&storage);
    for (int line = sel.start.line; line < lineLimit; ++line) {
        const std::optional<IndentShift> moved =
            shift == BlockShift::Indent ? indentLine(line) : undentLine(line);
        if (moved) {
            const bool startMoved = FollowText(sel.start, line, moved->from, moved->to);
            const bool endMoved = FollowText(sel.end, line, moved->from, moved->to);
            selectionChanged = selectionChanged || startMoved || endMoved;
        }
    }

    if (selectionSwapped) {
        sel.swap();
    }
    if (selectionChanged) {
        SetSelection(sel);
        MoveTo(sel.end, true);
    }

    disabler.Enable();
    PushInUndoStack(m_curPos);
}

std::optional<EditContext::IndentShift> EditContext::indentLine(int line)
{
    const std::wstring text = TextOf(*this, line);
    if (IsBlank(text)) {
        return std::nullopt;
    }

    const int column = inx2pos(text, IndentEnd(text));
    const IndentShift moved{column, NextIndentStop(column, GetIndentSpacing())};
    InsertLinePart(Position{column, line}, blanksBetween(ColumnSpan{moved.from, moved.to}));
    return moved;
}

std::optional<EditContext::IndentShift> EditContext::undentLine(int line)
{
    const std::wstring text = TextOf(*this, line);
    const int indentEnd = IndentEnd(text);
    if (indentEnd == 0 || IsBlank(text)) {
        return std::nullopt;
    }

    const int column = inx2pos(text, indentEnd);
    const IndentShift moved{column, PreviousIndentStop(column, GetIndentSpacing())};

    const int tabSize = GetTabSpacing();
    if (!FallsInsideTab(moved.to, tabSize, GetIndentSpacing())) {
        DeleteLinePart(line, ColumnSpan{moved.to, moved.from});
    } else {
        // The tab that holds the new column gives way to spaces up to it.
        const int tabStop = moved.to / tabSize * tabSize;
        const std::wstring padding(static_cast<std::size_t>(moved.to - tabStop), L' ');
        linkedStorage().ReplaceLinePart(line, pos2inx(Position{tabStop, line}),
                                        pos2inx(Position{column, line}), padding.c_str(),
                                        static_cast<int>(padding.size()));
    }
    return moved;
}

} // namespace OpenEditor
