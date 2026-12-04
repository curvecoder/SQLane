/*
    Copyright (C) 2002-2016 Aleksey Kochetov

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

// The edits of the storage: characters, parts of lines, whole lines, their order, the trailing spaces and the
// code page of the bytes. Each one records its undo and tells the views which lines changed. Columns are
// character indexes of the line, never byte offsets: a character of the code page can take several bytes.

// The legacy headers included by OEStorage.h expect the precompiled header first.
#include "stdafx.h"

#include "OpenEditor/MultilineQuotesScanner.h"
#include "OpenEditor/OESettings.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/OEUndo.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/StorageString.h"
#include "OpenEditor/WordBounds.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace OpenEditor {

namespace {

int LengthOf(std::size_t size)
{
    return static_cast<int>(size);
}

std::size_t IndexOf(int index)
{
    return static_cast<std::size_t>(index);
}

// The code page CP_ACP and CP_OEMCP stand for: converting between one and the code page it stands for leaves
// the bytes as they are.
int ActualCodepage(int codepage)
{
    if (codepage == static_cast<int>(CP_ACP)) {
        return static_cast<int>(GetACP());
    }
    if (codepage == static_cast<int>(CP_OEMCP)) {
        return static_cast<int>(GetOEMCP());
    }
    return codepage;
}

// The characters of a line up to its trailing blanks, as OEString::truncate counts them.
std::size_t LengthWithoutTrailingSpaces(std::wstring_view text)
{
    OEStringW trimmed;
    trimmed.assign(text.data(), text.size());
    trimmed.truncate();
    return trimmed.length();
}

} // namespace

// The views redraw the edited line, or every line after it when the edit opens or closes a multiline quote
// (a q-literal delimiter included: see md/Oracle alternative quoting (q-quote).md, section 7.2).
std::optional<Storage::QuoteBalance> Storage::quoteBalanceBefore(int line, std::wstring_view text) const
{
    if (m_notificationsDisabled) {
        return std::nullopt;
    }
    const QuoteState before = m_scanner.StateBefore(line);
    return QuoteBalance{before, m_scanner.StateAfter(text, before)};
}

void Storage::notifyLineEdited(int line, std::wstring_view text, const std::optional<QuoteBalance>& balance)
{
    if (m_notificationsDisabled || !balance) {
        return;
    }
    const bool quotesChanged = m_scanner.StateAfter(text, balance->before) != balance->after;
    Notify_ChangedLines(line, quotesChanged ? GetLineCount() : line);
}

void Storage::dropBookmarksOf(const Tag& tag)
{
    for (std::size_t group = 0; group < m_bookmarkCounts.size(); ++group) {
        if ((tag.bmkmask & (1U << group)) != 0) {
            --m_bookmarkCounts.at(group);
        }
    }
}

void Storage::Insert(wchar_t ch, int line, int pos)
{
    throwIfLocked();
    ++m_actionSeq;

    if (ch != L'\r') {
        InsertLinePart(Position{pos, line}, std::wstring_view(&ch, 1));
        return;
    }
    if (m_lines.size() == 0) {
        m_lines.append();
    }
    SplitLine(Position{pos, line});
}

void Storage::Overwrite(wchar_t ch, int line, int pos)
{
    throwIfLocked();
    assert(ch != L'\r' && "a line break is inserted, not overwritten");
    if (ch == L'\r') {
        return;
    }
    ++m_actionSeq;

    std::wstring text = wideLine(line);
    const std::optional<QuoteBalance> balance = quoteBalanceBefore(line, text);
    const wchar_t replaced = text.at(IndexOf(pos));
    text[IndexOf(pos)] = ch;
    storeLine(line, text);

    StorageStringA& stored = lineAt(line);
    const ELineStatus statusBefore = stored.get_status();
    stored.set_status(ELineStatus::Updated);

    record<UndoOverwrite>(Position{pos, line},
                          TextReplacement{std::wstring_view(&replaced, 1), std::wstring_view(&ch, 1)},
                          statusBefore);
    notifyLineEdited(line, text, balance);
}

void Storage::Delete(int line, int pos)
{
    throwIfLocked();
    assert(line < GetLineCount());
    if (line >= GetLineCount()) {
        return;
    }
    ++m_actionSeq;

    if (pos == GetLineLengthW(line)) {
        MergeLines(line);
    } else {
        DeleteLinePart(line, IndexSpan{pos, pos + 1});
    }
}

// Replays the undo of DeleteLine only: it records nothing.
void Storage::InsertLine(int line, std::wstring_view text, LineStatusPair statuses)
{
    throwIfLocked();
    ++m_actionSeq;

    StorageStringA inserted;
    giveNewId(inserted.tag);
    inserted.set_status(statuses[0]);
    const std::string bytes = encode(text);
    inserted.assign(bytes.data(), bytes.size());

    // 2018-12-15: the line after the last one has no status to take.
    if (line < GetLineCount()) {
        lineAt(line).set_status(statuses[1]);
    }
    m_lines.insert(inserted, IndexOf(line));

    Notify_ChangedLinesQuantity(line, 1);
    Notify_ChangedLines(line, GetLineCount());
}

void Storage::InsertLines(int line, const StringArrayW& lines, ELineStatus lineStatus,
                          const std::vector<ELineStatus>* statuses)
{
    assert(statuses == nullptr || statuses->size() == lines.size());
    throwIfLocked();
    ++m_actionSeq;

    ELineStatus statusBefore = ELineStatus::Nothing;
    if (line < GetLineCount()) {
        statusBefore = lineAt(line).get_status();
        lineAt(line).set_status(lineStatus);
    }

    StringArrayA encoded(lines.size());
    for (std::size_t index = 0; index < lines.size(); ++index) {
        StorageStringA& bytes = encoded.append();
        bytes.tag = lines[index].tag;
        const std::string converted = encode(std::wstring_view(lines[index].data(), lines[index].length()));
        bytes.assign(converted.data(), converted.size());
    }
    m_lines.insert(encoded, IndexOf(line));

    for (std::size_t index = 0; index < lines.size(); ++index) {
        StorageStringA& stored = m_lines[IndexOf(line) + index];
        giveNewId(stored.tag);
        stored.set_status(statuses != nullptr && index < statuses->size() ? (*statuses)[index]
                                                                          : ELineStatus::Updated);
    }

    record<UndoInsertLines>(line, lines, statusBefore);

    Notify_ChangedLinesQuantity(line, LengthOf(lines.size()));
    Notify_ChangedLines(line, GetLineCount());
}

void Storage::InsertLinePart(Position at, std::wstring_view text, ELineStatus status)
{
    throwIfLocked();
    ++m_actionSeq;

    std::wstring updated = wideLine(at.line);
    const std::optional<QuoteBalance> balance = quoteBalanceBefore(at.line, updated);
    updated.insert(IndexOf(at.column), text);
    storeLine(at.line, updated);

    StorageStringA& stored = lineAt(at.line);
    const ELineStatus statusBefore = stored.get_status();
    stored.set_status(status);

    // A character typed after the previous one joins its undo instead of recording one of its own.
    if (recordsUndo() && !m_undoStack.AppendOnInsert(at, text, m_delimitersMap)) {
        record<UndoInsert>(at, text, statusBefore);
    }
    notifyLineEdited(at.line, updated, balance);
}

// 01.06.2004: an empty line can be replaced from its start. Otherwise the span must start inside the line;
// it ends at the end of the line at most.
void Storage::ReplaceLinePart(int line, IndexSpan span, std::wstring_view text, ELineStatus status)
{
    throwIfLocked();
    assert(span.end >= span.start);
    if (line >= GetLineCount()) {
        return;
    }
    const std::wstring before = wideLine(line);
    const int length = LengthOf(before.size());
    if (span.start >= length && (span.start != 0 || length != 0)) {
        return;
    }
    ++m_actionSeq;

    const std::optional<QuoteBalance> balance = quoteBalanceBefore(line, before);
    const int end = (std::max)(span.start, (std::min)(span.end, length));
    const std::size_t removedLength = IndexOf(end - span.start);
    std::wstring after = before;
    after.replace(IndexOf(span.start), removedLength, text);

    StorageStringA& stored = lineAt(line);
    const ELineStatus statusBefore = stored.get_status();
    stored.set_status(status);
    storeLine(line, after);

    record<UndoOverwrite>(
        Position{span.start, line},
        TextReplacement{std::wstring_view(before).substr(IndexOf(span.start), removedLength), text},
        statusBefore);
    notifyLineEdited(line, after, balance);
}

void Storage::DeleteLine(int line, ELineStatus nextLineStatus)
{
    throwIfLocked();
    if (line >= GetLineCount()) {
        return;
    }
    ++m_actionSeq;

    const StorageStringA& removed = lineAt(line);
    dropBookmarksOf(removed.tag);

    LineStatusPair statusesBefore{removed.get_status(), ELineStatus::Nothing};
    if (line + 1 < GetLineCount()) {
        statusesBefore[1] = lineAt(line + 1).get_status();
        lineAt(line + 1).set_status(nextLineStatus);
    }

    const std::wstring text = wideLine(line);
    m_lines.erase(IndexOf(line));

    record<UndoDeleteLine>(line, text, statusesBefore);

    Notify_ChangedLinesQuantity((std::max)(0, line - 1), -1);
    Notify_ChangedLines(line, GetLineCount());
}

// 2011.09.22: lines beyond the end of the text are not deleted (a selection extended beyond it).
void Storage::DeleteLines(int line, int count, ELineStatus status)
{
    throwIfLocked();
    if (line >= GetLineCount()) {
        return;
    }
    ++m_actionSeq;

    const int deleted = (std::min)(count, GetLineCount() - line);

    StringArrayW removed(IndexOf(deleted));
    for (int index = line; index < line + deleted; ++index) {
        const StorageStringA& bytes = lineAt(index);
        const std::wstring text = wideLine(index);
        StorageStringW& copy = removed.append();
        copy.assign(text.data(), text.size());
        copy.set_status(bytes.get_status());
        dropBookmarksOf(bytes.tag);
    }

    ELineStatus statusBefore = ELineStatus::Nothing;
    if (line + deleted < GetLineCount()) {
        statusBefore = lineAt(line + deleted).get_status();
        lineAt(line + deleted).set_status(status);
    }

    m_lines.erase(IndexOf(line), IndexOf(deleted));

    record<UndoDeleteLines>(line, removed, statusBefore);

    Notify_ChangedLinesQuantity((std::max)(0, line - 1), -deleted);
    Notify_ChangedLines(line, GetLineCount());
}

// The lines move with their ids and bookmarks. Without statuses they are all marked updated; statuses fewer
// than the lines leave the last lines with the status they had.
void Storage::Reorder(int top, const std::vector<int>& order, const std::vector<ELineStatus>* statuses)
{
    throwIfLocked();
    const int count = LengthOf(order.size());
    assert(top < GetLineCount() && top + count <= GetLineCount());
    if (top >= GetLineCount() || top + count > GetLineCount()) {
        return;
    }
    ++m_actionSeq;

    StringArrayA reordered(order.size());
    std::vector<ELineStatus> statusesBefore;
    statusesBefore.reserve(order.size());
    for (int index = 0; index < count; ++index) {
        reordered.append(lineAt(order[IndexOf(index)]));
        statusesBefore.push_back(lineAt(top + index).get_status());
    }

    for (int index = 0; index < count; ++index) {
        StorageStringA& moved = lineAt(top + index);
        moved = reordered[IndexOf(index)];
        if (statuses == nullptr) {
            moved.set_status(ELineStatus::Updated);
        } else if (IndexOf(index) < statuses->size()) {
            moved.set_status((*statuses)[IndexOf(index)]);
        }
    }

    record<UndoReorder>(top, order, statusesBefore);

    Notify_ChangedLines(top, top + count - 1);
}

void Storage::DeleteLinePart(int line, IndexSpan span, ELineStatus status)
{
    throwIfLocked();
    assert(span.end >= span.start);
    if (line >= GetLineCount() || span.end < span.start) {
        return;
    }
    const std::wstring before = wideLine(line);
    const int length = LengthOf(before.size());
    if (span.start >= length) {
        return;
    }
    ++m_actionSeq;

    const std::optional<QuoteBalance> balance = quoteBalanceBefore(line, before);
    const std::size_t removedLength = IndexOf((std::min)(span.end, length) - span.start);
    std::wstring after = before;
    after.erase(IndexOf(span.start), removedLength);

    StorageStringA& stored = lineAt(line);
    const ELineStatus statusBefore = stored.get_status();
    storeLine(line, after);
    stored.set_status(status);

    record<UndoDelete>(Position{span.start, line},
                       std::wstring_view(before).substr(IndexOf(span.start), removedLength), statusBefore);
    notifyLineEdited(line, after, balance);
}

// The first status goes to the line before the split, the second to the line after it. 13.10.2003: split at
// its start, a line keeps its bookmarks and moves down after a new empty line.
void Storage::SplitLine(Position at, LineStatusPair statuses)
{
    throwIfLocked();
    assert(at.line < GetLineCount());
    if (at.line >= GetLineCount()) {
        return;
    }
    ++m_actionSeq;

    std::wstring text = wideLine(at.line);
    const ELineStatus statusBefore = lineAt(at.line).get_status();
    const int column = (std::min)(at.column, LengthOf(text.size()));

    StorageStringA added;
    giveNewId(added.tag);

    if (column == 0) {
        lineAt(at.line).set_status(statuses[1]);
        added.set_status(statuses[0]);
        m_lines.insert(added, IndexOf(at.line));
    } else {
        const std::string tail = encode(std::wstring_view(text).substr(IndexOf(column)));
        added.assign(tail.data(), tail.size());
        added.set_status(statuses[1]);
        m_lines.insert(added, IndexOf(at.line) + 1);

        if (IndexOf(column) < text.size()) {
            text.erase(IndexOf(column));
            storeLine(at.line, text);
        }
        lineAt(at.line).set_status(statuses[0]);
    }

    record<UndoSplitLine>(Position{column, at.line}, statusBefore);

    Notify_ChangedLinesQuantity(at.line, 1);
    Notify_ChangedLines(at.line, GetLineCount());
}

// ALTERNATIVE BOOKMARKS HANDLING:
// the result line has to have bookmark if at least one of lines has it
// the first line has higher priority if both lines have random bookmarks
// the result line should get the second line id if the first line empty and
// its id less then second line id - OR - the second line has ERROR MARK!
void Storage::MergeLines(int line, ELineStatus status)
{
    throwIfLocked();
    if (line + 1 >= GetLineCount()) {
        return;
    }
    ++m_actionSeq;

    const LineStatusPair statusesBefore{lineAt(line).get_status(), lineAt(line + 1).get_status()};
    // The undo splits the line again after the characters of the first line, not after its bytes.
    const int column = GetLineLengthW(line);
    const Tag second = lineAt(line + 1).tag;

    // Both lines are in the same code page: their bytes join as they are.
    StorageStringA& merged = lineAt(line);
    merged.append(lineAt(line + 1));
    merged.set_status(status);
    m_lines.erase(IndexOf(line) + 1);

    record<UndoMergeLine>(Position{column, line}, statusesBefore);

    if (second.bmkmask != 0) {
        if (column == 0 && lineAt(line).tag.bmkmask == 0) {
            lineAt(line).tag = second;
        } else {
            dropBookmarksOf(second);
        }
    }

    Notify_ChangedLinesQuantity(line, -1);
    Notify_ChangedLines(line, GetLineCount());
}

void Storage::ExpandLinesTo(int line)
{
    throwIfLocked();
    if (line < GetLineCount()) {
        return;
    }
    ++m_actionSeq;

    const int lineCount = GetLineCount();
    const std::size_t added = IndexOf(line + 1 - lineCount);
    Notify_ChangedLines(lineCount, lineCount);
    m_lines.expand(IndexOf(line) + 1);

    StringArrayW addedLines(added);
    addedLines.expand(added);
    for (std::size_t index = 0; index < added; ++index) {
        StorageStringA& stored = m_lines.at(IndexOf(lineCount) + index);
        giveNewId(stored.tag);
        stored.set_status(ELineStatus::Updated);
        addedLines.at(index).tag.id = stored.tag.id;
        addedLines.at(index).set_status(ELineStatus::Updated);
    }

    record<UndoInsertLines>(lineCount, addedLines, ELineStatus::Nothing);

    Notify_ChangedLines(lineCount, GetLineCount());
}

// The views are not told: the document truncates before it saves, and redraws after.
void Storage::TruncateSpaces(bool force)
{
    throwIfLocked();
    if (!force && !GetSettings().GetTruncateSpaces()) {
        return;
    }
    ++m_actionSeq;

    const UndoGroup undoGroup(*this);
    for (int line = 0; line < GetLineCount(); ++line) {
        const std::wstring text = wideLine(line);
        const std::size_t kept = LengthWithoutTrailingSpaces(text);
        if (kept == text.size()) {
            continue;
        }
        const ELineStatus statusBefore = lineAt(line).get_status();
        record<UndoDelete>(Position{LengthOf(kept), line}, std::wstring_view(text).substr(kept),
                           statusBefore);
        storeLine(line, std::wstring_view(text).substr(0, kept));
        lineAt(line).set_status(ELineStatus::Updated);
    }
}

// Two UndoSetCodepage are recorded around the lines, and neither is redundant: undo replays from the last, so
// the code page is set back before the lines are decoded back with it; redo replays from the first, so the
// new code page is set before the lines are encoded again in it.
void Storage::ConvertToCodepage(int codepage)
{
    throwIfLocked();
    if (codepage == m_codepage) {
        return;
    }

    const UndoGroup undoGroup(*this);
    const int codepageBefore = m_codepage;
    record<UndoSetCodepage>(SettingChange<int>{codepageBefore, codepage});

    if (ActualCodepage(codepageBefore) != ActualCodepage(codepage)) {
        ++m_actionSeq;
        for (int line = 0; line < GetLineCount(); ++line) {
            OEStringW text;
            GetLineW(line, text, codepageBefore);
            const std::string converted = encode(std::wstring_view(text.data(), text.length()), codepage);
            if (converted == GetLineA(line)) {
                continue;
            }
            StorageStringA& stored = lineAt(line);
            record<UndoConvertLine>(line, text, stored.get_status());
            stored.assign(converted.data(), converted.size());
            stored.set_status(ELineStatus::Updated);
        }
    }

    SetCodepage(codepage, true);
}

} // namespace OpenEditor
