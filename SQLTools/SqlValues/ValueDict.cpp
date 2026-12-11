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

#include "ValueDict.h"

#include "SqlArena.h"
#include "SqlValue.h"

#include <cstddef>
#include <new>
#include <numeric>
#include <string_view>
#include <utility>
#include <vector>

namespace SqlValues {

namespace {

// 32-bit FNV-1a.
constexpr unsigned FnvPrime = 16777619U;
constexpr unsigned FnvOffset = 2166136261U;

constexpr unsigned Mix(unsigned hash, unsigned char byte)
{
    return (hash ^ byte) * FnvPrime;
}

std::string_view BytesOf(const void* bytes, std::size_t len)
{
    return {static_cast<const char*>(bytes), len};
}

} // namespace

void ValueDict::BeginColumn(unsigned col, bool internable)
{
    if (m_internable.size() <= col) {
        m_internable.resize(std::size_t{col} + 1, 0);
    }
    m_internable.at(col) = internable ? 1 : 0;
}

bool ValueDict::IsInternable(unsigned col) const
{
    return col < m_internable.size() && 0 != m_internable.at(col);
}

// The table dies; the payloads it pointed at do not. Every offset already published into a cell
// stays resolvable, because resolution is base + offset with no dictionary.
void ValueDict::Clear()
{
    *this = ValueDict(m_maxSlots);
}

// The three refusals: the Null kind stores no payload, a column switched off is one payload per cell
// by decision, and past MaxInternLen the probe costs more than the payload it might save.
bool ValueDict::Admits(unsigned col, SqlValueKind kind, std::size_t len) const
{
    return SqlValueKind::Null != kind && IsInternable(col) && len <= MaxInternLen;
}

bool ValueDict::EnsureTable()
{
    return !m_table.empty() || Allocate(m_table, InitialSlots);
}

// A table that cannot be allocated is not a fetch error: without one, or with the smaller one
// already there, every value is still stored, only interned less. The caller degrades to that.
bool ValueDict::Allocate(std::vector<Entry>& table, std::size_t slots)
{
    try {
        table.assign(slots, Entry{});
        return true;
    } catch (const std::bad_alloc&) {
        return false;
    }
}

// Linear probing; the caller guarantees a free slot exists.
std::size_t ValueDict::FreeSlot(const std::vector<Entry>& table, unsigned hash)
{
    const std::size_t mask = table.size() - 1;
    std::size_t slot = hash & mask;
    while (SqlArena::NullOffset != table.at(slot).offset) {
        slot = (slot + 1) & mask;
    }
    return slot;
}

void ValueDict::Grow()
{
    if (m_maxSlots <= m_table.size()) {
        return;
    }
    std::vector<Entry> table;
    if (!Allocate(table, m_table.size() * 2)) {
        return; // keep the old table: HasRoomForOneMore() then stops filling it at its load limit
    }
    for (const Entry& entry : m_table) {
        if (SqlArena::NullOffset != entry.offset) {
            table.at(FreeSlot(table, entry.hash)) = entry;
        }
    }
    m_table = std::move(table);
}

unsigned ValueDict::HashOf(const Key& key)
{
    unsigned hash = FnvOffset;
    // The column's four bytes in little-endian order, as the original byte-wise read of the
    // unsigned gave them on every platform SQLTools builds for.
    for (unsigned shift = 0; shift < 32; shift += 8) {
        hash = Mix(hash, static_cast<unsigned char>(key.col >> shift));
    }
    hash = Mix(hash, static_cast<unsigned char>(key.kind));

    // The truncated bit joins the key up here, beside col and kind and ahead of the bytes, because
    // it is known before the probe and a value cut down to N bytes must not collide with a genuine
    // N-byte one. evfInterned stays out: it is decided by this probe's own outcome.
    hash = Mix(hash, static_cast<unsigned char>(key.truncated ? evfTruncated : evfNone));

    // Content-addressed, not column-kind-addressed: a NaN among floats and an Unsupported
    // among named types hash on their own bytes and need no special case.
    return std::accumulate(key.bytes.begin(), key.bytes.end(), hash, [](unsigned partial, char byte) {
        return Mix(partial, static_cast<unsigned char>(byte));
    });
}

// The column is not in the payload, so it enters the key through the hash only: two columns holding
// the same value share a payload only if their hashes collide.
bool ValueDict::Matches(const SqlArena& arena, SqlArena::CellOffset offset, const Key& key)
{
    const SqlValue candidate(arena.At(offset));
    if (candidate.Kind() != key.kind || candidate.IsTruncated() != key.truncated) {
        return false;
    }
    // The key's kind is never Null (see Admits), so a matching candidate has a header.
    return BytesOf(candidate.Body(), candidate.Header()->len) == key.bytes;
}

SqlArena::CellOffset ValueDict::Find(const SqlArena& arena, const Key& key, unsigned hash) const
{
    const std::size_t mask = m_table.size() - 1;
    for (std::size_t slot = hash & mask; SqlArena::NullOffset != m_table.at(slot).offset;
         slot = (slot + 1) & mask) {
        const Entry& entry = m_table.at(slot);
        if (entry.hash == hash && Matches(arena, entry.offset, key)) {
            return entry.offset;
        }
    }
    return SqlArena::NullOffset;
}

bool ValueDict::IsAtLoadLimit() const
{
    return (m_count + 1) * 4 >= m_table.size() * 3;
}

// The table may take one more entry only while that entry keeps it under three quarters full, so a
// table that has stopped growing - at its cap, or because the larger one could not be allocated -
// stops taking entries at the load it would have doubled at. Two reasons for that limit rather
// than the last free slot: Find() and FreeSlot() stop only on an empty slot, so a full table makes
// every probe for an absent value endless; and linear probing slows down sharply past three
// quarters, so filling the remaining quarter would make each miss crawl long before the last slot
// went. A value refused here is still stored, alone, exactly as a column switched off would store it.
bool ValueDict::HasRoomForOneMore()
{
    if (IsAtLoadLimit()) {
        Grow();
    }
    return !IsAtLoadLimit();
}

// A first sighting, for which HasRoomForOneMore() has already made room. The slot is found here,
// after any growth, since growing moves every entry.
void ValueDict::Record(unsigned hash, SqlArena::CellOffset offset)
{
    ++m_stored;
    ++m_misses;
    m_table.at(FreeSlot(m_table, hash)) = Entry{hash, offset};
    ++m_count;
}

// One payload per cell. The layout is identical, so the resolve side cannot tell the difference
// and nothing above the arena has to know which policy was used.
SqlArena::CellOffset ValueDict::StoreAlone(SqlArena& arena, SqlValueKind kind, SqlValueBody body,
                                           unsigned flags)
{
    const SqlArena::CellOffset offset = SqlValue::Store(arena, kind, body, flags);
    if (SqlArena::NullOffset != offset) {
        ++m_stored;
    }
    return offset;
}

SqlArena::CellOffset ValueDict::Intern(SqlArena& arena, unsigned col, const void* bytes, std::size_t len,
                                       SqlValueKind kind, unsigned flags)
{
    // evfInterned is this dictionary's bit to set and no caller's to pass in: it asserts that
    // several cells of `arena` share the payload, which only the probe below can establish. A
    // caller forwarding the flags of a payload that lives in some other arena - AdoptCell() does
    // exactly that with the worker's scratch - could otherwise have the bit copied onto a payload
    // here that nothing else points at. That is not cosmetic: SetText() refuses an interned
    // payload, so the cell would become unrenderable. Stripped once, up front, so every path below
    // stores value properties only and the interned path below is the sole writer of the bit.
    const unsigned valueFlags = flags & ~evfInterned;
    const SqlValueBody body{bytes, len};

    // The caller's flags travel with a payload stored alone too: a value too long to intern is
    // exactly the value most likely to have been cut by a fetch limit.
    if (!Admits(col, kind, len) || !EnsureTable()) {
        return StoreAlone(arena, kind, body, valueFlags);
    }

    const Key key{col, kind, 0 != (flags & evfTruncated), BytesOf(bytes, len)};
    const unsigned hash = HashOf(key);
    const SqlArena::CellOffset found = Find(arena, key, hash);
    if (SqlArena::NullOffset != found) {
        ++m_hits;
        return found;
    }

    if (!HasRoomForOneMore()) {
        return StoreAlone(arena, kind, body, valueFlags);
    }
    const SqlArena::CellOffset offset = SqlValue::Store(arena, kind, body, valueFlags | evfInterned);
    if (SqlArena::NullOffset != offset) {
        Record(hash, offset);
    }
    return offset;
}

SqlArena::CellOffset ValueDict::InternStored(SqlArena& arena, unsigned col, FreshPayload fresh)
{
    if (SqlArena::NullOffset == fresh.offset) {
        return fresh.offset; // a NULL: nothing was stored, so there is nothing to probe or give back
    }
    auto* header = static_cast<SqlValueHeader*>(arena.At(fresh.offset));
    if (nullptr == header) {
        return fresh.offset; // not a payload this arena handed out; leave the caller's offset alone
    }

    // The same refusals Intern() makes, for the same reasons. In every case the caller keeps
    // exactly what it stored, so the resolve side cannot tell which policy ran.
    const SqlValue value(header);
    if (!Admits(col, value.Kind(), header->len) || !EnsureTable()) {
        ++m_stored;
        return fresh.offset;
    }

    // The fetch layer wrote the truncated bit before it stored the payload, so it arrives already
    // set and has to join the probe. Left out, a hit could hand back a table payload whose bit
    // disagrees with the one this cell just stored, and both cells would then display whichever
    // flag the shared payload happens to carry.
    const Key key{col, value.Kind(), value.IsTruncated(), BytesOf(value.Body(), header->len)};
    const unsigned hash = HashOf(key);
    const SqlArena::CellOffset found = Find(arena, key, hash);
    if (SqlArena::NullOffset != found) {
        ++m_hits;
        arena.Retract(fresh.mark); // the duplicate goes back before anything else can allocate over it
        return found;
    }

    // No room: the payload stays exactly as stored, unflagged, since no later cell can reach it.
    if (!HasRoomForOneMore()) {
        ++m_stored;
        return fresh.offset;
    }

    // Unlike Intern() there is nothing left to store - the payload is already in the arena - only
    // to flag, so a payload reached either way reads the same to everybody who cares that it is
    // shared by several cells. evfInterned is not part of the key, which is what makes setting it
    // here safe: no later probe can miss on account of a flag written after its own key was computed.
    header->flags = static_cast<unsigned char>(header->flags | evfInterned);
    Record(hash, fresh.offset);
    return fresh.offset;
}

} // namespace SqlValues
