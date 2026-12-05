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

#include "SqlArena.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <new>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace SqlValues {
namespace {

// Offsets are 32-bit, so the region has to fit below 4 GB.
constexpr std::size_t MaxReserve = 0xFFFFFF00U;

constexpr std::size_t RoundUp(std::size_t bytes, std::size_t unit)
{
    return (bytes + (unit - 1)) & ~(unit - 1);
}

} // namespace

void ArenaRegionRelease::operator()(char* region) const noexcept
{
#ifdef _WIN32
    if (virtualMemory) {
        VirtualFree(region, 0, MEM_RELEASE);
        return;
    }
#endif
    std::allocator<char>().deallocate(region, bytes);
}

SqlArena::Region SqlArena::ReserveRegion(std::size_t bytes)
{
#ifdef _WIN32
    if (void* address = VirtualAlloc(nullptr, bytes, MEM_RESERVE, PAGE_READWRITE)) {
        return Region(static_cast<char*>(address), ArenaRegionRelease{bytes, true});
    }
#endif
    // No address space for the reservation, or no VirtualAlloc at all (the Linux build of the tests):
    // stay contiguous with one heap block instead. std::allocator leaves it uninitialized, as malloc
    // did, so the fallback does not touch every page of a region the size of the grid's arena.
    try {
        return Region(std::allocator<char>().allocate(bytes), ArenaRegionRelease{bytes, false});
    } catch (const std::bad_alloc&) {
        // Not fatal: Reserve reports false, and every store then fails to NullOffset, which the grid
        // draws as NULL - the same answer as when the reservation itself is refused.
        return Region(nullptr, ArenaRegionRelease{bytes, false});
    }
}

bool SqlArena::Reserve(std::size_t bytes)
{
    Free();

    if (Align >= bytes || MaxReserve < bytes) {
        return false;
    }
    m_region = ReserveRegion(bytes);
    if (!m_region) {
        return false;
    }
    m_reserved = bytes;
    m_committed = IsFallback() ? bytes : 0;

    // Offset 0 is NullOffset, so the first payload starts one alignment unit in.
    m_used = Align;
    return true;
}

SqlArena::CellOffset SqlArena::Allocate(std::size_t bytes)
{
    // A payload larger than the whole reservation can never fit; refusing it before rounding also
    // keeps RoundUp from wrapping a size near SIZE_MAX round to a small one.
    if (!m_region || m_reserved < bytes) {
        return NullOffset;
    }
    const std::size_t size = std::max(RoundUp(bytes, Align), Align);
    const auto offset = static_cast<CellOffset>(m_used);
    const std::size_t end = m_used + size;
    if (end < m_used || m_reserved < end) {
        return NullOffset;
    }
    if (m_committed < end && !Grow(end)) {
        return NullOffset;
    }
    m_used = end;
    return offset;
}

bool SqlArena::Grow(std::size_t needed)
{
    if (IsFallback()) {
        m_committed = m_reserved;
        return true;
    }
#ifdef _WIN32
    const std::size_t commit = std::min(RoundUp(needed, BlockSize), m_reserved);
    if (nullptr == VirtualAlloc(m_region.get(), commit, MEM_COMMIT, PAGE_READWRITE)) {
        return false;
    }
    m_committed = commit;
    return true;
#else
    static_cast<void>(needed);
    return false; // unreachable: without VirtualAlloc every arena is a fallback one
#endif
}

bool SqlArena::Holds(CellOffset offset) const
{
    return m_region && NullOffset != offset && offset < m_used;
}

const void* SqlArena::At(CellOffset offset) const
{
    return Holds(offset) ? std::next(m_region.get(), offset) : nullptr;
}

void* SqlArena::At(CellOffset offset)
{
    return Holds(offset) ? std::next(m_region.get(), offset) : nullptr;
}

void SqlArena::Reset()
{
    if (m_region) {
        m_used = Align;
    }
}

void SqlArena::Retract(std::size_t mark)
{
    // A mark at or above m_used means the arena was Reset() or Free()d since it was taken, or that
    // the caller passed a mark belonging to a different arena. Doing nothing is the only safe
    // answer in either case: raising m_used would expose bytes nobody has written, and the caller's
    // payload below the mark stays valid whichever way this goes.
    // A mark below Align was taken before the reservation: honouring it would hand out offset 0,
    // which every reader takes for NullOffset.
    if (m_region && Align <= mark && mark < m_used) {
        m_used = mark;
    }
}

void SqlArena::Free()
{
    m_region.reset();
    m_reserved = 0;
    m_committed = 0;
    m_used = 0;
}

} // namespace SqlValues
