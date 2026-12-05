/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2004 Aleksey Kochetov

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

#pragma once

#include "SqlArena.h"
#include "SqlValue.h"

#include <cstddef>
#include <string_view>
#include <vector>

namespace SqlValues {

// Worker-private intern table (D9), freed at AllRowsFetched. Resolution never needs it - a
// cell is an arena offset - and entries hold {hash, offset} only, the key being re-read from
// the arena payload on a hash match so an entry stays 8 bytes.
class ValueDict {
public:
    static constexpr std::size_t MaxInternLen = 64; // longer values rarely repeat; probing them is pure cost
    static constexpr std::size_t InitialSlots = std::size_t{1} << 10U;
    static constexpr std::size_t MaxSlots =
        std::size_t{1} << 22U; // 4 M entries = 32 MB, still far cheaper than the payloads

    // `maxSlots` caps the table's growth. Only the tests lower it, to reach the cap without
    // filling 4 M entries.
    explicit ValueDict(std::size_t maxSlots = MaxSlots) : m_maxSlots(maxSlots) {}

    // A payload the fetch path has just stored, and arena.Mark() taken immediately before it.
    struct FreshPayload {
        SqlArena::CellOffset offset = SqlArena::NullOffset;
        std::size_t mark = 0;
    };

    // Per-column switch, decided once and never revised. Turning it off later stops the
    // probing but keeps the entries already made: they stay valid, they simply stop growing.
    void BeginColumn(unsigned col, bool internable);
    [[nodiscard]] bool IsInternable(unsigned col) const;

    // The offset of an existing payload with the same (col, kind, bytes, truncated), or of a new
    // one carrying `flags`. Returns NullOffset only when the arena is exhausted or kind is Null.
    //
    // evfTruncated is part of that key and evfInterned is not. Truncation is known before the probe
    // and belongs to the value, so leaving it out would let a cut value and a complete one holding
    // the same bytes settle on one payload and both report the wrong flag. evfInterned is decided
    // by the probe's outcome, so it is written after the key is computed and must stay out of it.
    SqlArena::CellOffset Intern(SqlArena& arena, unsigned col, const void* bytes, std::size_t len,
                                SqlValueKind kind, unsigned flags = evfNone);

    // The fetch path's entry point, and the reason the arena grew a watermark. A cursor has to
    // materialise a value before anybody can tell whether it is a repeat, so the payload at
    // `fresh.offset` already exists and `fresh.mark` was taken immediately before it was stored.
    // On a hit that payload is a duplicate and is given back - arena.Retract(mark) - and the offset
    // already in the table is returned, so a repeat costs no arena at all. On a miss the payload is
    // entered in the table, flagged evfInterned to match what Intern() would have produced, and
    // its offset returned unchanged.
    //
    // NullOffset passes straight through: a NULL stores no payload, every NULL cell already shares
    // the table's one Null payload, and there is nothing to probe or to retract.
    SqlArena::CellOffset InternStored(SqlArena& arena, unsigned col, FreshPayload fresh);

    void Clear(); // AllRowsFetched: drop the table, the offsets it produced stay valid

    [[nodiscard]] std::size_t Entries() const { return m_count; }
    [[nodiscard]] std::size_t Slots() const { return m_table.size(); }
    [[nodiscard]] unsigned Hits() const { return m_hits; }
    [[nodiscard]] unsigned Misses() const { return m_misses; }
    [[nodiscard]] unsigned Stored() const { return m_stored; }

private:
    struct Entry {
        unsigned hash = 0;
        SqlArena::CellOffset offset = SqlArena::NullOffset; // NullOffset == slot is empty
    };

    // What two payloads must share to be one: the column, the kind, the truncated bit and the bytes.
    struct Key {
        unsigned col = 0;
        SqlValueKind kind = SqlValueKind::Null;
        bool truncated = false;
        std::string_view bytes;
    };

    [[nodiscard]] bool Admits(unsigned col, SqlValueKind kind, std::size_t len) const;
    bool EnsureTable();
    [[nodiscard]] SqlArena::CellOffset Find(const SqlArena& arena, const Key& key, unsigned hash) const;
    [[nodiscard]] bool IsAtLoadLimit() const;
    bool HasRoomForOneMore();
    void Record(unsigned hash, SqlArena::CellOffset offset);
    void Grow();
    SqlArena::CellOffset StoreAlone(SqlArena& arena, SqlValueKind kind, SqlValueBody body, unsigned flags);

    static bool Allocate(std::vector<Entry>& table, std::size_t slots);
    static std::size_t FreeSlot(const std::vector<Entry>& table, unsigned hash);
    static unsigned HashOf(const Key& key);
    static bool Matches(const SqlArena& arena, SqlArena::CellOffset offset, const Key& key);

    std::size_t m_maxSlots = MaxSlots;
    std::vector<Entry> m_table; // size always a power of two, empty == not allocated yet
    std::size_t m_count = 0;
    std::vector<unsigned char> m_internable; // one byte per column, index is the column ordinal
    unsigned m_hits = 0;
    unsigned m_misses = 0;
    unsigned m_stored = 0;
};

} // namespace SqlValues
