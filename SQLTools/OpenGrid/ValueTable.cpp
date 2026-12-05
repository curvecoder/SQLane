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

// No precompiled header here, deliberately: this file is compiled both with and without one.

#include "ValueTable.h"

#include "CalcLines.h" // calc_lines: the one definition, shared verbatim with StringTable.cpp
#include "Containers/NVector.h"
#include "SqlValues/SqlArena.h"
#include "SqlValues/SqlFormat.h"
#include "SqlValues/SqlValue.h"
#include "SqlValues/ValueDict.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <numeric>
#include <string>
#include <string_view>

namespace OG2 {

using SqlValues::SqlArena;
using SqlValues::SqlValue;
using SqlValues::SqlValueHeader;
using SqlValues::SqlValueKind;

namespace {

// The text a caller passed, or an empty one with a real address when it passed none: StoreText
// copies from the pointer, so it must not be handed a null one even for zero bytes.
std::string_view TextOrEmpty(const char* utf8, std::size_t len)
{
    return nullptr == utf8 ? std::string_view("") : std::string_view(utf8, len);
}

std::ptrdiff_t Distance(std::size_t index)
{
    return static_cast<std::ptrdiff_t>(index);
}

} // namespace

std::size_t ValueTable::DefaultReserve()
{
#ifdef _WIN64
    return std::size_t{2} << 30U;
#else
    return std::size_t{256} << 20U;
#endif
}

bool ValueTable::Reserve(std::size_t bytes)
{
    if (m_arena.IsReserved() && m_arena.Reserved() >= bytes) {
        return true; // already big enough; the reservation is never shrunk
    }

    // A new region does not carry the payloads over, so every stored offset - the cells' and the
    // shared NULL marker's - would point past its end and later at whatever is stored there next.
    // An empty arena still counts Align bytes: offset 0 is kept back as NullOffset.
    if (m_arena.Used() > SqlArena::Align) {
        return false;
    }

    return m_arena.Reserve(bytes);
}

void ValueTable::Format(int ncols)
{
    m_columns = std::max(ncols, 0);
    m_precisions.assign(Columns(), SqlValues::FractionalPrecision());
    Clear();

    // SqlArena::Allocate hands back NullOffset until the region exists, so reserving here is what
    // makes the stores work. Failure is not fatal: every cell then reads back NULL.
    if (!m_arena.IsReserved()) {
        m_arena.Reserve(DefaultReserve());
    }
}

void ValueTable::SetColumnPrecision(int col, SqlValues::FractionalPrecision precision)
{
    if (col < 0 || col >= m_columns) {
        return;
    }
    m_precisions.at(static_cast<std::size_t>(col)) = precision;
}

void ValueTable::Clear()
{
    DeleteAll();

    // Both hold offsets into the arena DeleteAll() has just reset, so both go with the payloads. An
    // entry left behind would resolve to whatever the next fetch stores at the same offset.
    m_dict.Clear();
    m_samples.clear();
}

int ValueTable::Append()
{
    // New cells take m_nullPayload: the shared Null payload when SetNullText() has a marker,
    // NullOffset when it does not. A cell costs 4 bytes either way and no row ever allocates.
    const int row = GetRowCount();
    m_cells.resize(m_cells.size() + Columns(), m_nullPayload);
    m_images.push_back(-1);

    // A sort permutes exactly the rows that exist, so appending without extending the map would
    // put the new row on a display position another row already holds. A fetch cannot hit this.
    if (!m_rowMap.empty()) {
        m_rowMap.push_back(row);
    }
    return row;
}

void ValueTable::Insert(int row)
{
    if (row < 0 || row > GetRowCount()) {
        return;
    }

    // Translate before ClearSort() drops the map: callers number rows logically, the surgery is physical.
    const int physical = ToPhysical(row);

    // Row surgery moves every physical position at and below it, so a permutation over them means nothing.
    ClearSort();

    const auto cells = std::next(m_cells.begin(), Distance(CellIndex(physical, 0)));
    m_cells.insert(cells, Columns(), m_nullPayload);
    m_images.insert(std::next(m_images.begin(), physical), -1);
}

void ValueTable::Delete(int row)
{
    if (row < 0 || row >= GetRowCount()) {
        return;
    }

    const int physical = ToPhysical(row); // as Insert(): before the surgery can move anything

    // Unlike Insert, a delete changes no surviving row's sort key, so the order the sort produced
    // still describes the rows left. Only the deleted row's slot goes; the rest shift up by one.
    // Kept rather than ClearSort()'d: the header glyph stays truthful and the grid stays in the
    // order the user put it in, instead of jumping back to fetch order over an untouched sort.
    m_rowMap.erase(std::remove(m_rowMap.begin(), m_rowMap.end(), physical), m_rowMap.end());
    for (int& mapped : m_rowMap) {
        if (mapped > physical) {
            --mapped;
        }
    }

    // The deleted row's payloads are deliberately not reclaimed: the arena has no per-payload
    // free, and every other row's offsets must stay valid until Clear().
    const auto cells = std::next(m_cells.begin(), Distance(CellIndex(physical, 0)));
    m_cells.erase(cells, std::next(cells, m_columns));
    m_images.erase(std::next(m_images.begin(), physical));
}

void ValueTable::DeleteAll()
{
    m_cells.clear();
    m_images.clear();
    ClearSort(); // and the sort that described them: m_sortColumn must not outlive the map

    // Resetting here is what stops a delete-all/refetch cycle growing the arena without bound:
    // with no rows left, no offset into it can be live.
    m_arena.Reset();

    // Reset() drops every payload including the shared Null one, so the handle goes with them; a
    // stale one would let the next Append point cells at a slot the arena re-hands to a real value.
    m_nullPayload = SqlArena::NullOffset;
}

void ValueTable::ReserveMore(int nrows)
{
    if (nrows <= 0) {
        return;
    }

    // reserve() never shrinks, so asking for less than the capacity already there changes nothing.
    const auto moreRows = static_cast<std::size_t>(nrows);
    m_cells.reserve(m_cells.size() + (moreRows * Columns()));
    m_images.reserve(m_images.size() + moreRows);
}

bool ValueTable::InRange(int row, int col) const
{
    return row >= 0 && col >= 0 && col < m_columns && row < GetRowCount();
}

// At() is the single funnel every cell read goes through, so it is also the single place the row
// map is applied. InRange() validates the logical row; ToPhysical() then translates it.
ValueTable::CellOffset ValueTable::At(int row, int col) const
{
    // Two checks, deliberately: InRange supplies the documented non-throwing contract the grid
    // needs while painting, and .at() names the vector a logic error misindexed.
    if (!InRange(row, col)) {
        return SqlArena::NullOffset;
    }
    return m_cells.at(CellIndex(ToPhysical(row), col));
}

void ValueTable::SetCell(int row, int col, CellOffset off)
{
    if (!InRange(row, col)) {
        return; // a dropped publish means the caller mis-sized the table; see ReserveMore
    }
    m_cells.at(CellIndex(ToPhysical(row), col)) = off;
}

SqlValue ValueTable::GetValue(int row, int col) const
{
    // A NULL cell is either offset 0, which maps to kind Null, or the shared Null payload whose
    // header kind is already Null. Both arrive as IsNull(), so no special case is needed here.
    return SqlValue(m_arena.At(At(row, col)));
}

void ValueTable::GetText(int row, int col, std::string& out) const
{
    out.clear();

    // No IsNull() early return: a NULL cell holds the shared payload, so it falls through to the
    // marker SetNullText() parked there and reads back exactly the text that will be drawn.
    const SqlValue value = GetValue(row, col);
    const SqlValueHeader* header = value.Header();
    if (nullptr == header) {
        return; // no payload at all: out stays empty
    }

    if (SqlArena::NullOffset != header->textOffset) {
        const SqlValue text(m_arena.At(header->textOffset));
        std::size_t len = 0;
        const char* utf8 = text.Text(len);
        if (nullptr != utf8) {
            out.assign(utf8, len);
        }
        return;
    }

    // textOffset is NullOffset: nothing has been parked. With lazy rendering on the payload is
    // rendered on demand through the format context instead, which covers a NULL cell too. A
    // payload proves the cell is inside the table, so the column has a precision.
    if (m_lazyRender) {
        out = m_format.Render(value, m_precisions.at(static_cast<std::size_t>(col)));
    }
}

bool ValueTable::SetText(int row, int col, const char* utf8, std::size_t len)
{
    const CellOffset off = At(row, col);
    if (SqlArena::NullOffset == off) {
        return false; // NULL by design: nowhere to park the text
    }

    auto* header = static_cast<SqlValueHeader*>(m_arena.At(off));
    if (nullptr == header) {
        return false; // past the payloads, which Reserve() now refuses to bring about
    }

    // Refuse a NULL cell: its payload is the one every NULL cell in the table shares, so parking
    // text here would rewrite the marker for all of them. SetNullText() is the only writer allowed.
    if (SqlValueKind::Null == static_cast<SqlValueKind>(header->kind)) {
        return false;
    }
    if (SqlArena::NullOffset != header->textOffset) {
        return true; // already rendered, and text is write-once-read-many
    }

    const std::string_view text = TextOrEmpty(utf8, len);
    const CellOffset textOff = SqlValue::StoreText(m_arena, text.data(), text.size());
    if (SqlArena::NullOffset == textOff) {
        return false; // arena exhausted: the value stays readable, its text does not
    }
    header->textOffset = textOff;
    return true;
}

bool ValueTable::OverwriteText(int row, int col, const char* utf8, std::size_t len)
{
    if (!InRange(row, col)) {
        return false;
    }

    // A fresh evfNone payload, so the cell stops sharing whatever it pointed at: an interned
    // neighbour keeps its own text, and a NULL's shared marker is never written through.
    const std::string_view text = TextOrEmpty(utf8, len);
    const CellOffset off = SqlValue::StoreText(m_arena, text.data(), text.size());
    if (SqlArena::NullOffset == off) {
        return false; // arena exhausted: the old value stands, nothing half-written
    }

    // Store() leaves textOffset unset. Parking the same bytes as display text keeps the eager path
    // reading the new value back, where the lazy path would have rendered it from the payload.
    const CellOffset textOff = SqlValue::StoreText(m_arena, text.data(), text.size());
    if (SqlArena::NullOffset != textOff) {
        static_cast<SqlValueHeader*>(m_arena.At(off))->textOffset = textOff;
    }

    SetCell(row, col, off);
    return true;
}

bool ValueTable::EnsureNullPayload()
{
    if (SqlArena::NullOffset != m_nullPayload) {
        return true; // already made for this result set
    }

    // Deliberately does not reserve: Format() is the one place that commits address space, and a
    // table that was never formatted must keep failing every store so the misuse is heard about.
    m_nullPayload = SqlValue::StoreNull(m_arena);
    return SqlArena::NullOffset != m_nullPayload;
}

bool ValueTable::SetNullText(const std::string& utf8)
{
    if (!EnsureNullPayload()) {
        return false; // no arena: NULLs will render empty, which is degraded not corrupt
    }
    if (SqlValueHeader::MaxLen < utf8.size()) {
        return false; // not representable in a 16-bit length; refuse rather than truncate
    }

    auto* header = static_cast<SqlValueHeader*>(m_arena.At(m_nullPayload));
    if (nullptr == header) {
        return false; // past the payloads, which Reserve() now refuses to bring about
    }

    const CellOffset textOff = SqlValue::StoreText(m_arena, utf8.data(), utf8.size());
    if (SqlArena::NullOffset == textOff) {
        return false; // arena exhausted: leave any previous marker in place
    }

    // Write-once-read-many is waived here: this is the marker setter, and it has to work whether
    // it runs before or after the rows that point at the payload. Re-parking leaks bytes.
    header->textOffset = textOff;
    return true;
}

ValueTable::InternSample& ValueTable::Sample(unsigned col)
{
    if (m_samples.size() <= col) {
        m_samples.resize(std::size_t{col} + 1); // default-constructed: nothing sampled, nothing decided
    }
    return m_samples.at(col);
}

const ValueTable::InternSample* ValueTable::FindSample(int col) const
{
    if (col < 0 || static_cast<std::size_t>(col) >= m_samples.size()) {
        return nullptr; // a column never fetched is a column never decided
    }
    return &m_samples.at(static_cast<std::size_t>(col));
}

ValueTable::CellOffset ValueTable::InternCell(int col, SqlValues::ValueDict::FreshPayload fresh)
{
    // A NULL stores no payload, is already shared and is not worth sampling; a negative column
    // has no ordinal to key a dictionary entry on.
    if (SqlArena::NullOffset == fresh.offset || col < 0) {
        return fresh.offset;
    }

    const auto c = static_cast<unsigned>(col);
    BeginSampling(c);

    const CellOffset published = m_dict.InternStored(m_arena, c, fresh);

    // Comparing the two offsets is valid here and only here: both name m_arena, so equality means
    // the dictionary handed back the payload it was given and the cell kept one of its own.
    CountSample(c, published == fresh.offset);
    return published;
}

void ValueTable::BeginSampling(unsigned col)
{
    InternSample& sample = Sample(col);

    // Intern optimistically while sampling: distinctness can only be measured by probing, and a
    // miss costs one hash and one memcmp. The sampler is the one place the per-column policy lives.
    if (!sample.started) {
        sample.started = true;
        m_dict.BeginColumn(col, true);
    }
}

void ValueTable::CountSample(unsigned col, bool keptOwnPayload)
{
    InternSample& sample = Sample(col);
    if (sample.decided) {
        return;
    }

    ++sample.count.rows;
    if (keptOwnPayload) {
        ++sample.count.distinct; // a first sighting, or too long to probe
    }
    if (sample.count.rows < InternSampleRows) {
        return;
    }

    // Below InternDistinctPercent distinct the column repeats enough for probing to pay off; at or
    // above it probing is switched off for the fetch. Cross-multiplied to stay exact.
    const bool internable = (sample.count.distinct * 100U) < (sample.count.rows * InternDistinctPercent);
    m_dict.BeginColumn(col, internable);
    sample.decided = true;
}

ValueTable::CellOffset ValueTable::AdoptCell(int col, const SqlValues::SqlArena& scratch, CellOffset stored)
{
    if (SqlArena::NullOffset == stored) {
        return stored; // a NULL: the caller redirects this onto the shared Null payload
    }

    const SqlValue src(scratch.At(stored));
    const SqlValueHeader* header = src.Header();
    if (nullptr == header) {
        return SqlArena::NullOffset; // outside the scratch region: degrade, never copy a wild pointer
    }

    if (col < 0) {
        // No ordinal to key a dictionary entry on, so copy without interning. Flags travel with
        // the payload, so one the cursor marked stays marked rather than taking this table's default.
        return SqlValue::Store(m_arena, src.Kind(), SqlValues::SqlValueBody{src.Body(), header->len},
                               header->flags);
    }

    const auto c = static_cast<unsigned>(col);
    BeginSampling(c);

    // Hit or miss comes off the dictionary's own counter, not the offsets: the two name different
    // arenas, so equality between them would be coincidence. Read back to back on this thread.
    // Flags travel with the value: evfTruncated was set by the cursor, and Intern() keys on the bit
    // so a truncated cell is never handed a complete one's payload. Intern() strips evfInterned.
    const unsigned hits = m_dict.Hits();
    const CellOffset published =
        m_dict.Intern(m_arena, c, src.Body(), header->len, src.Kind(), header->flags);
    CountSample(c, m_dict.Hits() == hits);
    return published;
}

bool ValueTable::ColumnSampleDecided(int col) const
{
    const InternSample* sample = FindSample(col);
    return nullptr != sample && sample->decided;
}

bool ValueTable::ColumnInternable(int col) const
{
    if (col < 0) {
        return false;
    }

    // While the sample is still open the column IS being interned, optimistically, so this reports
    // what the dictionary will actually do next rather than only what a finished decision said.
    return m_dict.IsInternable(static_cast<unsigned>(col));
}

ValueTable::ColumnSampleCount ValueTable::ColumnSample(int col) const
{
    const InternSample* sample = FindSample(col);
    return nullptr == sample ? ColumnSampleCount{} : sample->count;
}

// The image index travels with its row, so it is keyed by logical row like every other public
// accessor. Reading it physically would leave a sorted grid showing icons on the wrong rows.
int ValueTable::GetImageIndex(int row) const
{
    if (row < 0 || row >= GetRowCount()) {
        return -1;
    }
    return m_images.at(static_cast<std::size_t>(ToPhysical(row)));
}

void ValueTable::SetImageIndex(int row, int image)
{
    if (row < 0 || row >= GetRowCount()) {
        return;
    }
    m_images.at(static_cast<std::size_t>(ToPhysical(row))) = image;
}

int ValueTable::ToPhysical(int row) const
{
    // Identity while no sort has been asked for, and for a stray row: callers bounds-check first,
    // this keeps a stray one inert.
    if (row < 0 || static_cast<std::size_t>(row) >= m_rowMap.size()) {
        return row;
    }
    return m_rowMap.at(static_cast<std::size_t>(row));
}

int ValueTable::ToLogical(int physicalRow) const
{
    if (m_rowMap.empty()) {
        return physicalRow; // identity: the two numberings are the same one
    }

    // Not in the permutation: a negative row, or one past the rows the map covers.
    const auto found = std::find(m_rowMap.begin(), m_rowMap.end(), physicalRow);
    return m_rowMap.end() == found ? -1 : static_cast<int>(std::distance(m_rowMap.begin(), found));
}

void ValueTable::ClearSort()
{
    m_rowMap.clear();
    MarkSortStale();
}

// ClearSort() minus the reorder: m_rowMap survives, so no row moves; only the column claim goes.
void ValueTable::MarkSortStale()
{
    m_sortColumn = -1;
    m_sortAscending = true;
}

// Permutes m_rowMap and nothing else: no payload moves and no offset is rewritten, so a sort costs
// one int vector and no value data at all.
bool ValueTable::Sort(int col, bool ascending)
{
    // GetRowCount() is the physical count and is independent of m_rowMap, so this reads the same
    // number whether or not a sort is active - which makes a second Sort() rebuild from identity.
    const int rows = GetRowCount();
    if (col < 0 || col >= m_columns || rows <= 0) {
        return false; // nothing changed: a caller cannot be left half-sorted
    }

    m_rowMap.resize(static_cast<std::size_t>(rows));
    std::iota(m_rowMap.begin(), m_rowMap.end(), 0);

    // std::sort, not stable_sort: ordering ties by physical row restores the determinism a grid
    // needs at none of stable_sort's allocation. The tie-break stays ascending in both directions.
    std::sort(m_rowMap.begin(), m_rowMap.end(), [this, col, ascending](int lhs, int rhs) {
        const int order = PhysicalValue(lhs, col).Compare(PhysicalValue(rhs, col));
        if (0 == order) {
            return lhs < rhs;
        }
        return ascending == (order < 0);
    });

    m_sortColumn = col;
    m_sortAscending = ascending;
    return true;
}

// The one read that must not go through ToPhysical: Sort()'s comparator is permuting physical row
// numbers, so routing back through the map would compare rows against unassigned positions.
SqlValue ValueTable::PhysicalValue(int physicalRow, int col) const
{
    return SqlValue(m_arena.At(m_cells.at(CellIndex(physicalRow, col))));
}

std::size_t ValueTable::BytesAllocated() const
{
    // Committed, not reserved: the arena reserves 2 GB of address space on x64 and commits it a
    // megabyte at a time. Capacity, not size, for the vectors - that is the memory actually held.
    return m_arena.Committed() + (m_cells.capacity() * sizeof(CellOffset)) +
           (m_images.capacity() * sizeof(int)) + (m_rowMap.capacity() * sizeof(int));
}

// The four layout metrics, written to produce the same numbers StringTable produces: drawn row
// height and exported column width both derive from them, so a one-character drift is a regression.
void ValueTable::GetMaxColumnWidthByFirstLine(Containers::nvector<std::size_t>& result, IndexSpan rows) const
{
    result.assign(Columns(), 0);

    // StringTable walked every row and tested from <= row && row <= to. Clamping both bounds to the
    // table selects the same rows.
    const int last = std::min(rows.last, GetRowCount() - 1);
    std::string text;
    for (int row = std::max(rows.first, 0); row <= last; ++row) {
        for (int col = 0; col < m_columns; ++col) {
            GetText(row, col, text);
            std::size_t& widest = result.at(static_cast<std::size_t>(col));
            widest = std::max(widest, std::min(text.size(), text.find_first_of("\n\r")));
        }
    }
}

// Asymmetry kept exactly as StringTable had it: despite the shared ByFirstLine name this measures
// the whole cell and never truncates at a newline. Unifying the two would re-width form exports.
void ValueTable::GetMaxRowWidthByFirstLine(Containers::nvector<std::size_t>& result, IndexSpan columns) const
{
    const int rows = GetRowCount();
    result.assign(static_cast<std::size_t>(rows), 0);

    const int last = std::min(columns.last, m_columns - 1); // no column: the loop stays empty
    std::string text;
    for (int col = std::max(columns.first, 0); col <= last; ++col) {
        for (int row = 0; row < rows; ++row) {
            GetText(row, col, text);
            std::size_t& widest = result.at(static_cast<std::size_t>(row));
            widest = std::max(widest, text.size());
        }
    }
}

int ValueTable::GetMaxLinesInColumn(int col, LineLimit limit) const
{
    if (col < 0 || col >= m_columns) {
        return 1;
    }

    int nlines = 1;
    std::string text;
    for (int row = 0; row < GetRowCount(); ++row) {
        GetText(row, col, text);
        nlines = std::max(nlines, calc_lines(text, limit.lines));
    }
    return nlines;
}

int ValueTable::GetMaxLinesInRow(int row, LineLimit limit) const
{
    if (row < 0 || row >= GetRowCount()) {
        return 1;
    }

    int nlines = 1;
    std::string text;
    for (int col = 0; col < m_columns; ++col) {
        GetText(row, col, text);
        nlines = std::max(nlines, calc_lines(text, limit.lines));
    }
    return nlines;
}

} // namespace OG2
