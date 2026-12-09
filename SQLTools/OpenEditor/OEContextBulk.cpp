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
    16.03.2003 bug fix, scroll position fails on delete boolmark lines operation
    03.06.2003 bug fix, sql find match fails on select/insert/... if there is no ending ';'
    10.06.2004 improvement, text has been sort implemented (currently only 1 sort key)
    30.03.2005 bug fix, sorting does not completely remove duplicate rows if a number of dups is even
    2014.02.04 bug fix, selection stays on cursor move by Ctrl+[
    2014.05.09 bug fix, template changes are not available in already open files
    2026.07.27 bug fix, sort operation produced incorrect results when sorting text containing tab characters
*/

#include "stdafx.h"

#include "OpenEditor/BlockMode.h"
#include "OpenEditor/CodeFragmentAligner.h"
#include "OpenEditor/LineSorter.h"
#include "OpenEditor/LineStatusMap.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/OELanguageSupport.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/OETemplates.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"
#include "OpenEditor/StorageString.h"
#include "OpenEditor/TabColumns.h"
#include "Text/MyUtf.h"
#include "Text/StringTransforms.h"

#include <algorithm>
#include <cstddef>
#include <numeric>
#include <string>
#include <string_view>
#include <vector>

namespace OpenEditor {

namespace {

std::wstring_view TextOf(const OEStringW& line)
{
    return {line.data(), line.length()};
}

// The lines from `lines.firstLine` on, `lines.count` of them.
std::vector<std::wstring> SortKeysOf(const Storage& storage, const LineSorter& sorter, LineWindow lines)
{
    std::vector<std::wstring> keys;
    keys.reserve(static_cast<std::size_t>(lines.count));
    for (int line = lines.firstLine; line < lines.firstLine + lines.count; ++line) {
        OEStringW text;
        storage.GetLineW(line, text);
        keys.push_back(sorter.KeyOf(TextOf(text)));
    }
    return keys;
}

// Deletes each line of the window equal to the line before it, the lines being sorted; returns how many went.
int DeleteRepeatedLines(Storage& storage, LineWindow lines)
{
    std::wstring previous;
    int line = lines.firstLine;
    int end = lines.firstLine + lines.count;
    while (line < end) {
        OEStringW text;
        storage.GetLineW(line, text);
        if (line > lines.firstLine && TextOf(text) == previous) {
            storage.DeleteLine(line);
            --end;
            continue;
        }
        previous.assign(TextOf(text));
        ++line;
    }
    return lines.firstLine + lines.count - end;
}

LineSorter SorterOf(const SortCtx& sortCtx, int tabSpacing)
{
    return LineSorter(SortKey{sortCtx.mKeyStartColumn, sortCtx.mKeyLength},
                      sortCtx.mKeyOrder == 0 ? SortDirection::Ascending : SortDirection::Descending,
                      sortCtx.mIgnoreCase ? CaseSensitivity::Insensitive : CaseSensitivity::Sensitive,
                      TabColumns(tabSpacing));
}

std::string SortReport(const std::vector<int>& order, int removed)
{
    const std::string sorted = std::to_string(order.size()) + " line(s) sorted";
    if (removed == 0) {
        return sorted + '.';
    }
    return sorted + ", " + std::to_string(removed) + " duplicated line(s) removed.";
}

// The blank lines of the window that go: all of them, or with `excessiveOnly` those after another blank line.
std::vector<int> BlankLinesToRemove(const Storage& storage, LineWindow lines, bool excessiveOnly)
{
    std::vector<int> blankLines;
    bool previousIsBlank = false;
    for (int line = lines.firstLine; line < lines.firstLine + lines.count; ++line) {
        OEStringW text;
        storage.GetLineW(line, text);
        const bool isBlank = Text::is_blank_line(text.data(), static_cast<int>(text.length()));
        if (isBlank && (previousIsBlank || !excessiveOnly)) {
            blankLines.push_back(line);
        }
        previousIsBlank = isBlank;
    }
    return blankLines;
}

// Deletes the lines, given in ascending order, from the last one up so that the others keep their numbers.
void DeleteLines(Storage& storage, const std::vector<int>& lines)
{
    std::for_each(lines.rbegin(), lines.rend(), [&storage](int line) { storage.DeleteLine(line); });
}

// Where the token the search started from starts and ends, and where the token it found starts and ends.
Position StartTokenStart(const EditContext& context, const LanguageSupport::Match& match)
{
    return Position{context.InxToPos(match.line[0], match.offset[0]), match.line[0]};
}

Position StartTokenEnd(const EditContext& context, const LanguageSupport::Match& match)
{
    return Position{context.InxToPos(match.line[0], match.offset[0] + match.length[0]), match.line[0]};
}

Position FoundTokenStart(const EditContext& context, const LanguageSupport::Match& match)
{
    return Position{context.InxToPos(match.line[1], match.offset[1]), match.line[1]};
}

Position FoundTokenEnd(const EditContext& context, const LanguageSupport::Match& match)
{
    return Position{context.InxToPos(match.line[1], match.offset[1] + match.length[1]), match.line[1]};
}

// The selection Find Match leaves: from the token under the cursor to the one it pairs with, or the current
// selection extended to it. A partial match (a keyword in the middle of a construct) selects from the token
// that pairs with the found one.
Square MatchSelection(const EditContext& context, LanguageSupport& support,
                      const LanguageSupport::Match& match)
{
    Square selection;
    context.GetSelection(selection);
    if (match.partial) {
        LanguageSupport::Match outer;
        if (support.FindMatch(match.line[1], match.offset[1], outer)) {
            selection.start = FoundTokenStart(context, outer);
        }
    } else if (selection.is_empty()) {
        if (match.backward) {
            selection.end = StartTokenEnd(context, match);
        } else {
            selection.start = StartTokenStart(context, match);
        }
    }

    if (match.backward) {
        selection.start = FoundTokenStart(context, match);
    } else {
        selection.end = FoundTokenEnd(context, match);
    }
    return selection;
}

} // namespace

void EditContext::Sort(const SortCtx& sortCtx)
{
    Storage& storage = linkedStorage();

    Square sel;
    GetSelection(sel);

    const UndoGroup undoGroup(*this);
    PushInUndoStack(m_curPos);
    PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), sel);

    if (sel.is_empty()) {
        SetSelection(Square{Position{0, 0}, Position{0, GetLineCount()}});
    }

    ConvertSelectionToLines();
    GetSelection(sel);
    sel.normalize();
    MoveTo(sel.start);

    const int first = std::min(sel.start.line, GetLineCount());
    const LineWindow lines{first, std::min(sel.end.line, GetLineCount()) - first};

    const LineSorter sorter = SorterOf(sortCtx, GetTabSpacing());
    const std::vector<std::wstring> keys = SortKeysOf(storage, sorter, lines);

    ShowStatus("Sorting...");
    std::vector<int> order = sorter.Order(keys);
    std::transform(order.begin(), order.end(), order.begin(), [first](int line) { return line + first; });

    ShowStatus("Moving...");
    storage.Reorder(first, order);

    int removed = 0;
    if (sortCtx.mRemoveDuplicates) {
        ShowStatus("Removing duplicates (it may take more time than sorting)...");
        Storage::NotificationDisabler disabler(storage);
        removed = DeleteRepeatedLines(storage, lines);
        if (removed != 0) {
            sel.end.line -= removed;
            SetSelection(sel);
            disabler.Enable();
            storage.Notify_ChangedLinesQuantity(sel.start.line, -removed);
        }
    }

    PushInUndoStack(m_curPos);
    PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), sel);

    ShowStatus(SortReport(order, removed).c_str());
}

void EditContext::CopyBookmarkedLines(std::wstring& buff) const
{
    const Storage& storage = linkedStorage();

    std::vector<int> lines;
    storage.GetBookmarkedLines(lines, EBookmarkGroup::Group1);

    constexpr std::wstring_view lineBreak = L"\r\n";
    const std::size_t added = std::accumulate(
        lines.begin(), lines.end(), std::size_t{0}, [&storage, lineBreak](std::size_t sum, int line) {
            return sum + static_cast<std::size_t>(storage.GetLineLengthW(line)) + lineBreak.size();
        });
    buff.reserve(buff.size() + added);

    for (const int line : lines) {
        OEStringW text;
        storage.GetLineW(line, text);
        buff.append(TextOf(text));
        buff.append(lineBreak);
    }
}

void EditContext::DeleteBookmarkedLines()
{
    Storage& storage = linkedStorage();

    std::vector<int> lines;
    storage.GetBookmarkedLines(lines, EBookmarkGroup::Group1);

    const UndoGroup undoGroup(*this);
    Storage::NotificationDisabler disabler(storage);
    DeleteLines(storage, lines);

    if (lines.empty()) {
        return;
    }

    disabler.Enable();
    // Sent once for all the lines, so that the view scrolls once; Undo and Redo do not replay it.
    storage.Notify_ChangedLinesQuantity(lines.front(), -static_cast<int>(lines.size()));
    AdjustCaretPosition();
    ClearSelection(true);
}

void EditContext::RemoveBlankLines(bool excessiveOnly)
{
    Storage& storage = linkedStorage();

    Square blk;
    GetSelection(blk);
    blk.normalize();

    // A selection that starts inside a line leaves that line, and the line where it ends is never removed.
    const int first = blk.start.column > 0 ? blk.start.line + 1 : blk.start.line;
    const int end = std::min(blk.end.line, GetLineCount() - 1);
    const std::vector<int> lines = BlankLinesToRemove(storage, LineWindow{first, end - first}, excessiveOnly);
    if (lines.empty()) {
        return;
    }

    GetSelection(blk);

    const UndoGroup undoGroup(*this);
    PushInUndoStack(m_curPos);
    PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), blk);

    Storage::NotificationDisabler disabler(storage);
    DeleteLines(storage, lines);
    disabler.Enable();
    const int removed = static_cast<int>(lines.size());
    storage.Notify_ChangedLinesQuantity(lines.front(), -removed);

    // The end of the selection that is further down moves up by the removed lines.
    if (blk.start.line < blk.end.line) {
        blk.end.line -= removed;
    } else {
        blk.start.line -= removed;
    }
    SetSelection(blk);
    MoveTo(blk.end, true);

    PushInUndoStack(m_curPos);
    PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), blk);
}

int EditContext::AlignCodeFragment(const wchar_t* text, std::wstring& buff) const
{
    if (GetBlockMode() != EBlockMode::Stream) {
        return 0;
    }

    const Position cursor = GetPosition();
    OEStringW line;
    if (cursor.line < GetLineCount()) {
        GetLineW(cursor.line, line);
    }

    const CodeFragmentAligner aligner(TextOf(line), cursor.column, TabColumns(GetTabSpacing()));
    buff = aligner.Align(text);
    return aligner.Indent();
}

bool EditContext::ExpandTemplate(const TemplatePtr& tmpl, int index)
{
    Square word;
    std::wstring keyword;
    if (index == -1 && !GetBlockOrWordUnderCursor(keyword, word, false)) {
        return false;
    }

    std::string expansion;
    Position cursor;
    const bool expanded = index != -1 ? tmpl->ExpandKeyword(index, expansion, cursor)
                                      : tmpl->ExpandKeyword(Text::str(keyword), expansion, cursor);
    if (!expanded) {
        return false;
    }
    if (index != -1) {
        GetSelection(word);
    }

    const EBlockMode blockMode = GetBlockMode();
    if (blockMode != EBlockMode::Stream) {
        SetBlockMode(EBlockMode::Stream);
    }

    const UndoGroup undoGroup(*this);
    SetSelection(word);
    DeleteBlock(false);

    std::wstring text;
    const int indent = AlignCodeFragment(Text::wstr(expansion).c_str(), text);
    InsertBlock(text.c_str(), false, false);

    if (!GetTabExpand()) {
        ScanAndReplaceText(TabifyLeadingSpaces, false);
    }

    SetBlockMode(blockMode);
    ClearSelection(true);

    // The cursor of a template counts from its text: on the first line from the word it replaces, on the
    // others from the indent the text was aligned to.
    cursor.column += cursor.line == 0 ? word.start.column : indent;
    cursor.line += word.start.line;
    MoveTo(cursor);
    PushInUndoStack(cursor);
    return true;
}

bool EditContext::GetMatchInfo(Position pos, LanguageSupport::Match& match)
{
    const LanguageSupportPtr support = linkedStorage().GetLanguageSupport();
    // An empty document has no line 0: the language support would read past its lines.
    if (!support || pos.line >= GetLineCount()) {
        return false;
    }

    // A broken match (a bracket closed by another kind) is still reported, without its other end.
    const int offset = pos2inx(pos);
    bool found = support->FindMatch(pos.line, offset, match, true) || match.broken;
    if (!found && offset > 0) {
        // The cursor may stand just after the token: the one before it is tried.
        match.reset();
        found = support->FindMatch(pos.line, offset - 1, match, true) || match.broken;
    }
    if (!found) {
        return false;
    }

    match.offset[0] = InxToPos(match.line[0], match.offset[0]);
    if (!match.broken) {
        match.offset[1] = InxToPos(match.line[1], match.offset[1]);
    }
    return true;
}

void EditContext::FindMatch(bool select)
{
    const LanguageSupportPtr support = linkedStorage().GetLanguageSupport();
    if (!support) {
        return;
    }

    if (m_curPos.line >= GetLineCount()) {
        ShowStatus("Match not found.");
        return;
    }

    const int offset = pos2inx(m_curPos);
    LanguageSupport::Match match;
    support->FindMatch(m_curPos.line, offset, match);
    if (offset > 0 && (!match.found || match.partial)) {
        // The cursor may stand just after the token: the one before it wins if it pairs completely.
        LanguageSupport::Match before;
        support->FindMatch(m_curPos.line, offset - 1, before);
        if (before.found && !before.partial) {
            match = before;
        }
    }

    if (!match.found) {
        ShowStatus("Match not found.");
        return;
    }

    MoveTo(FoundTokenStart(*this, match));

    if (!select) {
        ClearSelection(true);
    } else if (!match.broken) {
        const Square selection = MatchSelection(*this, *support, match);
        SetSelection(selection);
        MoveTo(selection.end);
    }

    if (match.broken) {
        Beep();
    }
    ShowStatus(match.broken ? "Match broken." : "Match found.");
}

} // namespace OpenEditor
