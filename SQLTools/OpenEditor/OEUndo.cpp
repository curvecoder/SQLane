/*
    Copyright (C) 2002,2016 Aleksey Kochetov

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
    23.09.2002 improvement/performance tuning, undo has been reimplemented
    06.12.2002 bug fix, in find dialog count and mark change "modified" status
    13.01.2003 bug fix, losing modification status if undo stack overflows
    2016.06.12 improvement, Highlighting for changed lines
    2016.06.14 improvement, Alternative Columnar selection mode
    2016.06.28 improvement, added Undo for SetFileFormat
*/

// The legacy header OEStorage.h expects the precompiled header first.
#include "stdafx.h"

#include "OpenEditor/OEUndo.h"

#include "Common/OEString.h"
#include "OpenEditor/BlockMode.h"
#include "OpenEditor/DelimitersMap.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/SequenceId.h"
#include "OpenEditor/Square.h"
#include "OpenEditor/StorageString.h"

#include <algorithm>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace OpenEditor {

namespace {

// The status an undo gives back to a line: the one it had before the change when the change came after the
// save, otherwise the mark of a line brought back to what it was before the save.
ELineStatus StatusOnUndo(const UndoContext& context, ELineStatus before)
{
    return context.m_aboveSaved ? before : ELineStatus::RevertedBeforeSaved;
}

// The status a redo gives to a line: changed since the save, or changed in the saved text.
ELineStatus StatusOnRedo(const UndoContext& context)
{
    return context.m_aboveSaved ? ELineStatus::Updated : ELineStatus::UpdatedSaved;
}

int LengthOf(const Common::OEStringW& text)
{
    return static_cast<int>(text.length());
}

int CountOf(const StringArrayW& lines)
{
    return static_cast<int>(lines.size());
}

unsigned MemoryOf(const StringArrayW& lines)
{
    unsigned usage = 0;
    for (unsigned i = 0; i < lines.size(); ++i) {
        usage += static_cast<unsigned>(lines[i].length());
    }
    return usage;
}

} // namespace

///////////////////////////////////////////////////////////////////////////////

// Storage::m_bUndoRedoProcess for the time of a replay, reset when an item throws: the storage records
// nothing it does on behalf of the stack.
class UndoStack::ReplayScope {
public:
    explicit ReplayScope(Storage& storage) : m_storage(&storage) { m_storage->m_bUndoRedoProcess = true; }
    ~ReplayScope() { m_storage->m_bUndoRedoProcess = false; }
    ReplayScope(const ReplayScope&) = delete;
    ReplayScope& operator=(const ReplayScope&) = delete;
    ReplayScope(ReplayScope&&) = delete;
    ReplayScope& operator=(ReplayScope&&) = delete;

private:
    Storage* m_storage;
};

void UndoStack::SetSavedPos()
{
    m_savedSerial = currentSerial();
    m_savedIsGone = false;
    m_completeUndoImpossible = false;
}

void UndoStack::SetUnconditionallyModified()
{
    m_savedSerial = 0;
    m_savedIsGone = true;
    m_completeUndoImpossible = true;
}

void UndoStack::Clear()
{
    m_entries.clear();
    m_applied = 0;
    m_savedSerial = 0;

    // The limits of count and memory are kept.
    m_memUsage = 0;

    m_cachedDataModified = false;
    m_savedIsGone = false;
    m_completeUndoImpossible = false;

    m_actionSeq.Reset();
    m_cachedActionId = m_actionSeq;
}

void UndoStack::Push(std::unique_ptr<UndoBase> item)
{
    ++m_actionSeq;

    if (CanRedo()) {
        dropUndone();
    }

    m_memUsage += item->GetMemUsage();
    m_entries.push_back(Entry{std::move(item), m_groupSeq, ++m_lastSerial});
    m_applied = m_entries.size();

    if (m_entries.front().group != m_entries.back().group && exceedsLimits()) {
        dropOldestGroups();
    }
}

// Drops the items undone. The saved item among them is gone, and with it the saved text if a modifying item
// is dropped with it or below it: the scan runs from the newest item down, the oldest dropped one included.
void UndoStack::dropUndone()
{
    ++m_actionSeq;

    if (!m_savedIsGone && !m_completeUndoImpossible) {
        for (auto entry = m_entries.rbegin();
             entry != m_entries.rend() - static_cast<std::ptrdiff_t>(m_applied); ++entry) {
            m_savedIsGone = m_savedIsGone || entry->serial == m_savedSerial;
            m_completeUndoImpossible = m_savedIsGone && entry->item->Modifying();
            if (m_completeUndoImpossible) {
                break;
            }
        }
    }

    while (m_entries.size() > m_applied) {
        m_memUsage -= m_entries.back().item->GetMemUsage();
        m_entries.pop_back();
    }
}

// Drops the oldest groups beyond the limits, a group always whole. Nothing done before them can be undone any
// more: the saved text is gone with them when it was the text before them or their saved item.
void UndoStack::dropOldestGroups()
{
    SequenceId droppedGroup;

    while (!m_entries.empty() && (exceedsLimits() || m_entries.front().group == droppedGroup)) {
        const Entry& oldest = m_entries.front();
        m_savedIsGone = m_savedIsGone || m_savedSerial == 0 || oldest.serial == m_savedSerial;
        m_completeUndoImpossible = m_completeUndoImpossible || (m_savedIsGone && oldest.item->Modifying());

        m_memUsage -= oldest.item->GetMemUsage();
        droppedGroup = oldest.group;
        m_entries.pop_front();
        m_applied = m_applied > 0 ? m_applied - 1 : 0;
    }
}

bool UndoStack::exceedsLimits() const
{
    return m_memUsage > m_memLimit || (m_entries.back().group - m_entries.front().group) > m_countLimit;
}

std::uint64_t UndoStack::currentSerial() const
{
    return m_applied > 0 ? m_entries[m_applied - 1].serial : 0;
}

// The index of the saved item, none when nothing was done at the save or when the item is gone. The serials
// grow from the oldest item to the newest.
std::optional<std::size_t> UndoStack::savedIndex() const
{
    const auto found =
        std::lower_bound(m_entries.begin(), m_entries.end(), m_savedSerial,
                         [](const Entry& entry, std::uint64_t serial) { return entry.serial < serial; });
    if (m_savedSerial == 0 || found == m_entries.end() || found->serial != m_savedSerial) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(std::distance(m_entries.begin(), found));
}

// Whether the item at `index` was recorded after the saved one. Every item is when nothing was done at the
// save; none is once the saved item is gone.
bool UndoStack::isAboveSaved(std::size_t index, std::optional<std::size_t> saved) const
{
    return m_savedSerial == 0 || (saved.has_value() && index > *saved);
}

bool UndoStack::Undo(Storage& storage, UndoContext& context)
{
    ++m_actionSeq;

    if (!CanUndo()) {
        return false;
    }

    const ReplayScope replay(storage);
    const std::optional<std::size_t> saved = savedIndex();
    const SequenceId group = m_entries[m_applied - 1].group;

    while (m_applied > 0 && m_entries[m_applied - 1].group == group) {
        const std::size_t index = m_applied - 1;
        context.m_aboveSaved = isAboveSaved(index, saved);
        m_entries[index].item->Undo(storage, context);
        m_applied = index;
    }
    return true;
}

bool UndoStack::Redo(Storage& storage, UndoContext& context)
{
    ++m_actionSeq;

    if (!CanRedo()) {
        return false;
    }

    const ReplayScope replay(storage);
    const std::optional<std::size_t> saved = savedIndex();
    const SequenceId group = m_entries[m_applied].group;

    while (m_applied < m_entries.size() && m_entries[m_applied].group == group) {
        context.m_aboveSaved = isAboveSaved(m_applied, saved);
        m_entries[m_applied].item->Redo(storage, context);
        ++m_applied;
    }
    return true;
}

bool UndoStack::AppendOnInsert(Position at, std::wstring_view text, const DelimitersMap& delimiters)
{
    // A character taken into the saved item would change the text and leave it at the saved position.
    if (text.size() != 1 || IsEmpty() || CanRedo() || m_entries.back().serial == m_savedSerial) {
        return false;
    }

    UndoBase& newest = *m_entries.back().item;
    const unsigned memUsage = newest.GetMemUsage();
    if (!newest.Append(at, text.front(), delimiters)) {
        return false;
    }

    ++m_actionSeq;
    m_memUsage += newest.GetMemUsage() - memUsage;
    return true;
}

// The stack holds cursor positions and selections besides the changes of the text: being away from the saved
// position is not enough, a modifying item must lie between the two.
bool UndoStack::IsDataModified() const
{
    if (m_completeUndoImpossible) {
        return true;
    }
    if (currentSerial() == m_savedSerial) {
        return false;
    }
    if (m_cachedActionId == m_actionSeq) {
        return m_cachedDataModified;
    }

    m_cachedActionId = m_actionSeq;
    m_cachedDataModified = hasModifyingBetweenSavedAndCurrent();
    return m_cachedDataModified;
}

// A saved item that is gone counts as the start of the stack: the items it was above are gone with it, and a
// modifying one among them already made undo unable to bring back the saved text.
bool UndoStack::hasModifyingBetweenSavedAndCurrent() const
{
    const std::optional<std::size_t> saved = savedIndex();
    const std::size_t savedDone = saved.has_value() ? *saved + 1 : 0;
    const auto first = static_cast<std::ptrdiff_t>(std::min(savedDone, m_applied));
    const auto last = static_cast<std::ptrdiff_t>(std::max(savedDone, m_applied));
    return std::any_of(m_entries.begin() + first, m_entries.begin() + last,
                       [](const Entry& entry) { return entry.item->Modifying(); });
}

///////////////////////////////////////////////////////////////////////////////

UndoInsert::UndoInsert(Position at, std::wstring_view text, ELineStatus status)
    : m_position(at), m_str(text.data(), text.size()), m_status(status)
{
}

unsigned UndoInsert::GetMemUsage() const
{
    return static_cast<unsigned>(sizeof(*this) + m_str.length());
}

bool UndoInsert::Append(Position at, wchar_t character, const DelimitersMap& delimiters)
{
    if (m_position.line != at.line || m_position.column + LengthOf(m_str) != at.column ||
        delimiters[static_cast<unsigned>(m_str.last())] != delimiters[static_cast<unsigned>(character)]) {
        return false;
    }
    m_str.append(&character, 1);
    return true;
}

void UndoInsert::Undo(Storage& storage, UndoContext& context) const
{
    context.m_position = m_position;
    storage.DeleteLinePart(m_position.line, m_position.column, m_position.column + LengthOf(m_str),
                           StatusOnUndo(context, m_status));
}

void UndoInsert::Redo(Storage& storage, UndoContext& context) const
{
    storage.InsertLinePart(m_position.line, m_position.column, m_str.data(), LengthOf(m_str),
                           StatusOnRedo(context));
    context.m_position = Position{m_position.column + LengthOf(m_str), m_position.line};
}

UndoOverwrite::UndoOverwrite(Position at, TextReplacement replacement, ELineStatus status)
    : m_position(at), m_orgStr(replacement.removed.data(), replacement.removed.size()),
      m_newStr(replacement.inserted.data(), replacement.inserted.size()), m_status(status)
{
}

unsigned UndoOverwrite::GetMemUsage() const
{
    return static_cast<unsigned>(sizeof(*this) + m_orgStr.length() + m_newStr.length());
}

void UndoOverwrite::Undo(Storage& storage, UndoContext& context) const
{
    context.m_position = m_position;
    storage.ReplaceLinePart(m_position.line, m_position.column, m_position.column + LengthOf(m_newStr),
                            m_orgStr.data(), LengthOf(m_orgStr), StatusOnUndo(context, m_status));
}

void UndoOverwrite::Redo(Storage& storage, UndoContext& context) const
{
    storage.ReplaceLinePart(m_position.line, m_position.column, m_position.column + LengthOf(m_orgStr),
                            m_newStr.data(), LengthOf(m_newStr), StatusOnRedo(context));
    context.m_position = Position{m_position.column + LengthOf(m_newStr), m_position.line};
}

UndoConvertLine::UndoConvertLine(int line, Common::OEStringW text, ELineStatus status)
    : m_line(line), m_str(std::move(text)), m_status(status)
{
}

unsigned UndoConvertLine::GetMemUsage() const
{
    return static_cast<unsigned>(sizeof(*this) + m_str.length());
}

void UndoConvertLine::Undo(Storage& storage, UndoContext& context) const
{
    context.m_onlyStorageAffected = true;
    storage.ReplaceLinePart(m_line, 0, INT_MAX, m_str.data(), LengthOf(m_str),
                            StatusOnUndo(context, m_status));
}

void UndoConvertLine::Redo(Storage& storage, UndoContext& context) const
{
    context.m_onlyStorageAffected = true;
    storage.ReplaceLinePart(m_line, 0, INT_MAX, m_str.data(), LengthOf(m_str), StatusOnRedo(context));
}

UndoDelete::UndoDelete(Position at, std::wstring_view text, ELineStatus status)
    : m_position(at), m_str(text.data(), text.size()), m_status(status)
{
}

unsigned UndoDelete::GetMemUsage() const
{
    return static_cast<unsigned>(sizeof(*this) + m_str.length());
}

void UndoDelete::Undo(Storage& storage, UndoContext& context) const
{
    storage.InsertLinePart(m_position.line, m_position.column, m_str.data(), LengthOf(m_str),
                           StatusOnUndo(context, m_status));
    context.m_position = Position{m_position.column + LengthOf(m_str), m_position.line};
}

void UndoDelete::Redo(Storage& storage, UndoContext& context) const
{
    context.m_position = m_position;
    storage.DeleteLinePart(m_position.line, m_position.column, m_position.column + LengthOf(m_str),
                           StatusOnRedo(context));
}

UndoDeleteLine::UndoDeleteLine(int line, std::wstring_view text, LineStatusPair statuses)
    : m_line(line), m_str(text.data(), text.size()), m_statuses(statuses)
{
}

unsigned UndoDeleteLine::GetMemUsage() const
{
    return static_cast<unsigned>(sizeof(*this) + m_str.length());
}

void UndoDeleteLine::Undo(Storage& storage, UndoContext& context) const
{
    LineStatusPair statuses{StatusOnUndo(context, m_statuses[0]), StatusOnUndo(context, m_statuses[1])};
    context.m_position = Position{0, m_line};
    storage.InsertLine(m_line, m_str.data(), LengthOf(m_str), statuses.data());
}

void UndoDeleteLine::Redo(Storage& storage, UndoContext& context) const
{
    context.m_position = Position{0, m_line};
    storage.DeleteLine(m_line, StatusOnRedo(context));
}

UndoSplitLine::UndoSplitLine(Position at, ELineStatus status) : m_position(at), m_status(status) {}

unsigned UndoSplitLine::GetMemUsage() const
{
    return static_cast<unsigned>(sizeof(*this));
}

void UndoSplitLine::Undo(Storage& storage, UndoContext& context) const
{
    context.m_position = m_position;
    storage.MergeLines(m_position.line, StatusOnUndo(context, m_status));
}

void UndoSplitLine::Redo(Storage& storage, UndoContext& context) const
{
    const ELineStatus status = StatusOnRedo(context);
    context.m_position = m_position;
    storage.SplitLine(m_position.line, m_position.column, status, status);
}

UndoMergeLine::UndoMergeLine(Position at, LineStatusPair statuses) : m_position(at), m_statuses(statuses) {}

unsigned UndoMergeLine::GetMemUsage() const
{
    return static_cast<unsigned>(sizeof(*this));
}

void UndoMergeLine::Undo(Storage& storage, UndoContext& context) const
{
    context.m_position = m_position;
    storage.SplitLine(m_position.line, m_position.column, StatusOnUndo(context, m_statuses[0]),
                      StatusOnUndo(context, m_statuses[1]));
}

void UndoMergeLine::Redo(Storage& storage, UndoContext& context) const
{
    context.m_position = m_position;
    storage.MergeLines(m_position.line, StatusOnRedo(context));
}

UndoInsertLines::UndoInsertLines(int line, StringArrayW lines, ELineStatus status)
    : m_line(line), m_lines(std::move(lines)), m_status(status)
{
}

unsigned UndoInsertLines::GetMemUsage() const
{
    return static_cast<unsigned>(sizeof(*this)) + MemoryOf(m_lines);
}

void UndoInsertLines::Undo(Storage& storage, UndoContext& context) const
{
    context.m_position = Position{0, m_line};
    storage.DeleteLines(m_line, CountOf(m_lines), StatusOnUndo(context, m_status));
}

void UndoInsertLines::Redo(Storage& storage, UndoContext& context) const
{
    const ELineStatus status = StatusOnRedo(context);
    const std::vector<ELineStatus> statuses(m_lines.size(), status);
    context.m_position = Position{0, m_line};
    storage.InsertLines(m_line, m_lines, status, &statuses);
}

UndoDeleteLines::UndoDeleteLines(int line, StringArrayW lines, ELineStatus status)
    : m_line(line), m_lines(std::move(lines)), m_status(status)
{
}

unsigned UndoDeleteLines::GetMemUsage() const
{
    return static_cast<unsigned>(sizeof(*this)) + MemoryOf(m_lines);
}

void UndoDeleteLines::Undo(Storage& storage, UndoContext& context) const
{
    std::vector<ELineStatus> statuses;
    statuses.reserve(m_lines.size());
    for (unsigned i = 0; i < m_lines.size(); ++i) {
        statuses.push_back(StatusOnUndo(context, m_lines[i].get_status()));
    }
    context.m_position = Position{0, m_line};
    storage.InsertLines(m_line, m_lines, StatusOnUndo(context, m_status), &statuses);
}

void UndoDeleteLines::Redo(Storage& storage, UndoContext& context) const
{
    context.m_position = Position{0, m_line};
    storage.DeleteLines(m_line, CountOf(m_lines), StatusOnRedo(context));
}

UndoReorder::UndoReorder(int top, std::vector<int> order, std::vector<ELineStatus> statuses)
    : m_top(top), m_order(std::move(order)), m_statuses(std::move(statuses))
{
}

unsigned UndoReorder::GetMemUsage() const
{
    return static_cast<unsigned>(sizeof(*this) + (sizeof(int) * m_order.capacity()));
}

// The order that puts the lines back: the line moved to `top + i` came from m_order[i].
void UndoReorder::Undo(Storage& storage, UndoContext& context) const
{
    std::vector<ELineStatus> statuses(m_statuses.size());
    std::transform(m_statuses.cbegin(), m_statuses.cend(), statuses.begin(),
                   [&context](const ELineStatus status) { return StatusOnUndo(context, status); });

    std::vector<int> reversed(m_order.size());
    for (std::size_t i = 0; i < m_order.size(); ++i) {
        reversed.at(static_cast<std::size_t>(m_order[i] - m_top)) = static_cast<int>(i) + m_top;
    }

    context.m_position = Position{0, m_top};
    storage.Reorder(m_top, reversed, &statuses);
}

void UndoReorder::Redo(Storage& storage, UndoContext& context) const
{
    const std::vector<ELineStatus> statuses(m_order.size(), StatusOnRedo(context));
    context.m_position = Position{0, m_top};
    storage.Reorder(m_top, m_order, &statuses);
}

UndoSetFileFormat::UndoSetFileFormat(SettingChange<EFileFormat> change) : m_change(change) {}

unsigned UndoSetFileFormat::GetMemUsage() const
{
    return static_cast<unsigned>(sizeof(*this));
}

void UndoSetFileFormat::Undo(Storage& storage, UndoContext& context) const
{
    context.m_onlyStorageAffected = true;
    storage.SetFileFormat(m_change.before);
}

void UndoSetFileFormat::Redo(Storage& storage, UndoContext& context) const
{
    context.m_onlyStorageAffected = true;
    storage.SetFileFormat(m_change.after);
}

UndoSetCodepage::UndoSetCodepage(SettingChange<int> change) : m_change(change) {}

unsigned UndoSetCodepage::GetMemUsage() const
{
    return static_cast<unsigned>(sizeof(*this));
}

void UndoSetCodepage::Undo(Storage& storage, UndoContext& context) const
{
    context.m_onlyStorageAffected = true;
    storage.SetCodepage(m_change.before, true);
}

void UndoSetCodepage::Redo(Storage& storage, UndoContext& context) const
{
    context.m_onlyStorageAffected = true;
    storage.SetCodepage(m_change.after, true);
}

UndoCursorPosition::UndoCursorPosition(Position position) : m_position(position) {}

unsigned UndoCursorPosition::GetMemUsage() const
{
    return static_cast<unsigned>(sizeof(*this));
}

void UndoCursorPosition::Undo(Storage& /*storage*/, UndoContext& context) const
{
    context.m_position = m_position;
}

void UndoCursorPosition::Redo(Storage& /*storage*/, UndoContext& context) const
{
    context.m_position = m_position;
}

UndoSelection::UndoSelection(EBlockMode selMode, bool altColumnarMode, const Square& selection)
    : m_selection(selection), m_selMode(selMode), m_altColumnarMode(altColumnarMode)
{
}

unsigned UndoSelection::GetMemUsage() const
{
    return static_cast<unsigned>(sizeof(*this));
}

void UndoSelection::Undo(Storage& /*storage*/, UndoContext& context) const
{
    context.m_selMode = m_selMode;
    context.m_altColumnarMode = m_altColumnarMode;
    context.m_selection = m_selection;
}

void UndoSelection::Redo(Storage& /*storage*/, UndoContext& context) const
{
    context.m_selMode = m_selMode;
    context.m_altColumnarMode = m_altColumnarMode;
    context.m_selection = m_selection;
}

UndoNotification::UndoNotification(bool disabled) : m_disabled(disabled) {}

unsigned UndoNotification::GetMemUsage() const
{
    return static_cast<unsigned>(sizeof(*this));
}

// The whole text is drawn again around a switch of the notifications: the lines changed while they were off
// were not.
void UndoNotification::notifyWholeText(Storage& storage)
{
    if (!storage.m_bDisableNotifications) {
        storage.Notify_ChangedLines(0, storage.GetLineCount() + 1);
        storage.Notify_ChangedLinesQuantity(0, 0);
    }
}

void UndoNotification::Undo(Storage& storage, UndoContext& /*context*/) const
{
    notifyWholeText(storage);
    storage.m_bDisableNotifications = !m_disabled;
    notifyWholeText(storage);
}

void UndoNotification::Redo(Storage& storage, UndoContext& /*context*/) const
{
    notifyWholeText(storage);
    storage.m_bDisableNotifications = m_disabled;
    notifyWholeText(storage);
}

} // namespace OpenEditor
