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

// 23.09.2002 improvement/performance tuning, undo has been reimplemented
// 06.12.2002 bug fix, in find dialog count and mark change "modified" status

#pragma once

#include "Common/OEString.h"
#include "OpenEditor/BlockMode.h"
#include "OpenEditor/DelimitersMap.h"
#include "OpenEditor/OESettings.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/SequenceId.h"
#include "OpenEditor/Square.h"
#include "OpenEditor/StorageString.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace OpenEditor {

class Storage;

// What an undone or redone group leaves to the view: the cursor, the selection with its modes, and whether
// only the storage changed (file format, code page), in which case the view keeps its cursor.
struct UndoContext {
    EBlockMode m_selMode = EBlockMode::Undefined;
    bool m_altColumnarMode = false;
    Position m_position;
    Square m_selection;
    bool m_onlyStorageAffected = false;
    // Set by UndoStack before each item it replays: the item was recorded after the saved position. An undo
    // then gives a line back the status it had, and a redo marks it changed since the save.
    bool m_aboveSaved = true;
};

// The statuses of two lines: the one an item changes and the next one.
using LineStatusPair = std::array<ELineStatus, 2>;

// A setting of the storage before and after a change.
template <class Value> struct SettingChange {
    Value before;
    Value after;
};

// The text an overwrite removed, and the text it put in its place.
struct TextReplacement {
    std::wstring_view removed;
    std::wstring_view inserted;
};

// One change recorded by the storage, owned and replayed by UndoStack.
class UndoBase {
public:
    UndoBase() = default;
    virtual ~UndoBase() = default;
    UndoBase(const UndoBase&) = delete;
    UndoBase& operator=(const UndoBase&) = delete;
    UndoBase(UndoBase&&) = delete;
    UndoBase& operator=(UndoBase&&) = delete;

    virtual void Undo(Storage& storage, UndoContext& context) const = 0;
    virtual void Redo(Storage& storage, UndoContext& context) const = 0;
    // False for what changes only the view (cursor, selection, notifications): the text stays the saved one.
    [[nodiscard]] virtual bool Modifying() const { return true; }
    [[nodiscard]] virtual unsigned GetMemUsage() const = 0;
    // Typing: takes a character typed at `at` into the item, and says whether it did.
    virtual bool Append(Position /*at*/, wchar_t /*character*/, const DelimitersMap& /*delimiters*/)
    {
        return false;
    }
};

// The changes recorded by a storage, in groups: an undo or a redo replays a whole group. The oldest groups
// are dropped beyond a count of groups or a size in memory.
class UndoStack {
public:
    [[nodiscard]] unsigned GetCountLimit() const { return m_countLimit; }
    void SetCountLimit(unsigned limit) { m_countLimit = limit; }
    [[nodiscard]] unsigned GetMemLimit() const { return m_memLimit; }
    void SetMemLimit(unsigned limit) { m_memLimit = limit; }

    void SetSavedPos();
    void SetUnconditionallyModified();
    [[nodiscard]] bool IsDataModified() const;

    [[nodiscard]] bool IsEmpty() const { return m_entries.empty(); }
    void Clear();

    void NextUndoGroup() { ++m_groupSeq; }
    void Push(std::unique_ptr<UndoBase> item);

    [[nodiscard]] bool CanUndo() const { return m_applied > 0; }
    [[nodiscard]] bool CanRedo() const { return m_applied < m_entries.size(); }
    bool Undo(Storage& storage, UndoContext& context);
    bool Redo(Storage& storage, UndoContext& context);

    [[nodiscard]] unsigned GetMemUsage() const { return m_memUsage + static_cast<unsigned>(sizeof(*this)); }

    // Typing: a single character joins the newest item when it is done, is not the saved one, and takes it.
    bool AppendOnInsert(Position at, std::wstring_view text, const DelimitersMap& delimiters);

private:
    class ReplayScope;

    struct Entry {
        std::unique_ptr<UndoBase> item;
        SequenceId group;
        // Numbers the items in the order they are pushed, from 1; never given twice.
        std::uint64_t serial = 0;
    };

    void dropUndone();
    void dropOldestGroups();
    [[nodiscard]] bool exceedsLimits() const;
    [[nodiscard]] std::uint64_t currentSerial() const;
    [[nodiscard]] std::optional<std::size_t> savedIndex() const;
    [[nodiscard]] bool isAboveSaved(std::size_t index, std::optional<std::size_t> saved) const;
    [[nodiscard]] bool hasModifyingBetweenSavedAndCurrent() const;

    // From the oldest item to the newest.
    std::deque<Entry> m_entries;
    // The items done, from the oldest: an undo replays m_entries[m_applied - 1] first.
    std::size_t m_applied = 0;
    std::uint64_t m_lastSerial = 0;
    // The item that was the last one done when the text was saved, 0 when none was. Once dropped, its serial
    // is found no more, and no later item can be taken for it.
    std::uint64_t m_savedSerial = 0;

    unsigned m_countLimit = 1000;
    unsigned m_memUsage = 0;
    unsigned m_memLimit = 1024U * 1024U;

    Sequence m_actionSeq;
    Sequence m_groupSeq;

    mutable SequenceId m_cachedActionId;
    mutable bool m_cachedDataModified = false;

    // The saved item was dropped, but it might be a cursor position or a selection.
    bool m_savedIsGone = false;
    // A modifying item was dropped with the saved one or below it: undo can no longer bring back the saved
    // text.
    bool m_completeUndoImpossible = false;
};

class UndoInsert : public UndoBase {
public:
    UndoInsert(Position at, std::wstring_view text, ELineStatus status);
    void Undo(Storage& storage, UndoContext& context) const override;
    void Redo(Storage& storage, UndoContext& context) const override;
    [[nodiscard]] unsigned GetMemUsage() const override;
    bool Append(Position at, wchar_t character, const DelimitersMap& delimiters) override;

private:
    Position m_position;
    Common::OEStringW m_str;
    ELineStatus m_status;
};

class UndoOverwrite : public UndoBase {
public:
    UndoOverwrite(Position at, TextReplacement replacement, ELineStatus status);
    void Undo(Storage& storage, UndoContext& context) const override;
    void Redo(Storage& storage, UndoContext& context) const override;
    [[nodiscard]] unsigned GetMemUsage() const override;

private:
    Position m_position;
    Common::OEStringW m_orgStr;
    Common::OEStringW m_newStr;
    ELineStatus m_status;
};

class UndoConvertLine : public UndoBase {
public:
    UndoConvertLine(int line, Common::OEStringW text, ELineStatus status);
    void Undo(Storage& storage, UndoContext& context) const override;
    void Redo(Storage& storage, UndoContext& context) const override;
    [[nodiscard]] unsigned GetMemUsage() const override;

private:
    int m_line;
    Common::OEStringW m_str;
    ELineStatus m_status;
};

class UndoDelete : public UndoBase {
public:
    UndoDelete(Position at, std::wstring_view text, ELineStatus status);
    void Undo(Storage& storage, UndoContext& context) const override;
    void Redo(Storage& storage, UndoContext& context) const override;
    [[nodiscard]] unsigned GetMemUsage() const override;

private:
    Position m_position;
    Common::OEStringW m_str;
    ELineStatus m_status;
};

class UndoDeleteLine : public UndoBase {
public:
    UndoDeleteLine(int line, std::wstring_view text, LineStatusPair statuses);
    void Undo(Storage& storage, UndoContext& context) const override;
    void Redo(Storage& storage, UndoContext& context) const override;
    [[nodiscard]] unsigned GetMemUsage() const override;

private:
    int m_line;
    Common::OEStringW m_str;
    LineStatusPair m_statuses;
};

class UndoSplitLine : public UndoBase {
public:
    UndoSplitLine(Position at, ELineStatus status);
    void Undo(Storage& storage, UndoContext& context) const override;
    void Redo(Storage& storage, UndoContext& context) const override;
    [[nodiscard]] unsigned GetMemUsage() const override;

private:
    Position m_position;
    ELineStatus m_status;
};

class UndoMergeLine : public UndoBase {
public:
    UndoMergeLine(Position at, LineStatusPair statuses);
    void Undo(Storage& storage, UndoContext& context) const override;
    void Redo(Storage& storage, UndoContext& context) const override;
    [[nodiscard]] unsigned GetMemUsage() const override;

private:
    Position m_position;
    LineStatusPair m_statuses;
};

class UndoInsertLines : public UndoBase {
public:
    UndoInsertLines(int line, StringArrayW lines, ELineStatus status);
    void Undo(Storage& storage, UndoContext& context) const override;
    void Redo(Storage& storage, UndoContext& context) const override;
    [[nodiscard]] unsigned GetMemUsage() const override;

private:
    int m_line;
    StringArrayW m_lines;
    // The status of the line the lines were inserted before.
    ELineStatus m_status;
};

class UndoDeleteLines : public UndoBase {
public:
    UndoDeleteLines(int line, StringArrayW lines, ELineStatus status);
    void Undo(Storage& storage, UndoContext& context) const override;
    void Redo(Storage& storage, UndoContext& context) const override;
    [[nodiscard]] unsigned GetMemUsage() const override;

private:
    int m_line;
    StringArrayW m_lines;
    // The status of the line after the deleted ones.
    ELineStatus m_status;
};

class UndoReorder : public UndoBase {
public:
    UndoReorder(int top, std::vector<int> order, std::vector<ELineStatus> statuses);
    void Undo(Storage& storage, UndoContext& context) const override;
    void Redo(Storage& storage, UndoContext& context) const override;
    [[nodiscard]] unsigned GetMemUsage() const override;

private:
    int m_top;
    std::vector<int> m_order;
    std::vector<ELineStatus> m_statuses;
};

class UndoSetFileFormat : public UndoBase {
public:
    explicit UndoSetFileFormat(SettingChange<EFileFormat> change);
    void Undo(Storage& storage, UndoContext& context) const override;
    void Redo(Storage& storage, UndoContext& context) const override;
    [[nodiscard]] unsigned GetMemUsage() const override;

private:
    SettingChange<EFileFormat> m_change;
};

class UndoSetCodepage : public UndoBase {
public:
    explicit UndoSetCodepage(SettingChange<int> change);
    void Undo(Storage& storage, UndoContext& context) const override;
    void Redo(Storage& storage, UndoContext& context) const override;
    [[nodiscard]] unsigned GetMemUsage() const override;

private:
    SettingChange<int> m_change;
};

class UndoCursorPosition : public UndoBase {
public:
    explicit UndoCursorPosition(Position position);
    void Undo(Storage& storage, UndoContext& context) const override;
    void Redo(Storage& storage, UndoContext& context) const override;
    [[nodiscard]] bool Modifying() const override { return false; }
    [[nodiscard]] unsigned GetMemUsage() const override;

private:
    Position m_position;
};

class UndoSelection : public UndoBase {
public:
    UndoSelection(EBlockMode selMode, bool altColumnarMode, const Square& selection);
    void Undo(Storage& storage, UndoContext& context) const override;
    void Redo(Storage& storage, UndoContext& context) const override;
    [[nodiscard]] bool Modifying() const override { return false; }
    [[nodiscard]] unsigned GetMemUsage() const override;

private:
    Square m_selection;
    EBlockMode m_selMode;
    bool m_altColumnarMode;
};

class UndoNotification : public UndoBase {
public:
    explicit UndoNotification(bool disabled);
    void Undo(Storage& storage, UndoContext& context) const override;
    void Redo(Storage& storage, UndoContext& context) const override;
    [[nodiscard]] bool Modifying() const override { return false; }
    [[nodiscard]] unsigned GetMemUsage() const override;

private:
    static void notifyWholeText(Storage& storage);

    bool m_disabled;
};

} // namespace OpenEditor
