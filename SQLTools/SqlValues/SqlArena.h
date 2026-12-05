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

#include <cstddef>
#include <memory>

namespace SqlValues {

// Gives an arena's region back the way it was obtained: VirtualFree for a reservation, the heap otherwise.
// Outside SqlArena so that it is a complete type, default-constructible, where std::unique_ptr needs it.
struct ArenaRegionRelease {
    std::size_t bytes = 0;
    bool virtualMemory = false;
    void operator()(char* region) const noexcept;
};

// Bulk storage for grid payloads: one contiguous region, bump-allocated, freed wholesale.
// Offsets are 32-bit because the region is contiguous; NullOffset means "no payload".
class SqlArena {
public:
    using CellOffset = unsigned;

    static constexpr CellOffset NullOffset = 0;
    static constexpr std::size_t Align = 8;
    static constexpr std::size_t BlockSize = std::size_t{1} << 20U;

    SqlArena() = default;
    ~SqlArena() = default;

    // Owns its region, and payload offsets only mean something inside it: neither copied nor moved.
    SqlArena(const SqlArena&) = delete;
    SqlArena& operator=(const SqlArena&) = delete;
    SqlArena(SqlArena&&) = delete;
    SqlArena& operator=(SqlArena&&) = delete;

    // Reserves address space and commits it lazily, BlockSize at a time. Falls back to one
    // contiguous heap block when the reservation fails, which costs eager commit but nothing else.
    bool Reserve(std::size_t bytes);

    // NullOffset when the arena is not reserved or is exhausted.
    CellOffset Allocate(std::size_t bytes);

    // nullptr for NullOffset and for any offset outside the allocated range.
    [[nodiscard]] const void* At(CellOffset offset) const;
    [[nodiscard]] void* At(CellOffset offset);

    void Reset(); // discard every payload, keep the reservation for the next fetch
    void Free();  // release the region

    // A bump watermark, and the only undo this arena has. Take Mark() immediately before a store
    // whose usefulness is not yet known; if it turns out to be a duplicate, Retract(mark) hands the
    // bytes back. Correct only while nothing allocated after `mark` is still referenced, which is
    // why it exists for the fetch path's intern probe - store, probe, retract on a hit, all inside
    // one cell, with no other allocation in between - and not as a general-purpose facility.
    //
    // Retract does not decommit: Committed() never shrinks, so the block stays mapped and the next
    // allocation reuses it without another VirtualAlloc. That is the point - a duplicate costs no
    // arena at all rather than costing one and getting it back later.
    [[nodiscard]] std::size_t Mark() const { return m_used; }
    void Retract(std::size_t mark);

    [[nodiscard]] std::size_t Reserved() const { return m_reserved; }
    [[nodiscard]] std::size_t Committed() const { return m_committed; }
    [[nodiscard]] std::size_t Used() const { return m_used; }
    [[nodiscard]] bool IsReserved() const { return nullptr != m_region; }
    [[nodiscard]] bool IsFallback() const { return IsReserved() && !m_region.get_deleter().virtualMemory; }

private:
    using Region = std::unique_ptr<char, ArenaRegionRelease>;

    // An empty region when neither the reservation nor the heap block could be had.
    static Region ReserveRegion(std::size_t bytes);

    [[nodiscard]] bool Holds(CellOffset offset) const;
    bool Grow(std::size_t needed);

    Region m_region;
    std::size_t m_reserved = 0;
    std::size_t m_committed = 0;
    std::size_t m_used = 0;
};

} // namespace SqlValues
