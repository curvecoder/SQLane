/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2004 Aleksey
 * Kochetov

    This program is free software; you can redistribute it and/or modify
    it under the terms
 * of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the
 * License, or
    (at your option) any later version.

    This program is distributed in the hope that it
 * will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should
 * have received a copy of the GNU General Public License
    along with this program; if not, write to the
 * Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#pragma once

#include "Common/NVector.h"
#include "Common/SqlArena.h"
#include "Common/SqlFormat.h"
#include "Common/SqlValue.h"
#include "Common/ValueDict.h"

#include <cstddef>
#include <string>
#include <vector>

namespace OG2 /* OG = OpenGrid */ {

// Arena-backed cell storage: a cell is a 32-bit offset into one contiguous arena rather than a
// std::string, and a NULL cell points at one shared payload whose kind is SqlValueKind::Null.
class ValueTable {
public:
    using CellOffset = Common::SqlArena::CellOffset;

    // An inclusive range of rows or of columns for the layout metrics. Either bound may lie outside
    // the table: it is clamped, and callers pass INT_MAX as `last` for "the lot".
    struct IndexSpan {
        int first = 0;
        int last = 0;
    };

    // The most display lines a cell is counted for; 1 or less short-circuits to 1 (calc_lines).
    struct LineLimit {
        int lines = 1;
    };

    // One column's share of the interning decision: the cells sampled, NULLs excluded, and those
    // that kept a payload of their own.
    struct ColumnSampleCount {
        unsigned rows = 0;
        unsigned distinct = 0;
    };

    // How many rows a column is sampled over, and the distinct ratio below which interning pays.
    // Public because a caller has to drive exactly this many cells to see a decision get made.
    static constexpr unsigned InternSampleRows = 100000;
    static constexpr unsigned InternDistinctPercent = 10;

    ValueTable() = default;
    ~ValueTable() = default;

    // Owns the arena its cells point into: neither copyable nor movable.
    ValueTable(const ValueTable&) = delete;
    ValueTable& operator=(const ValueTable&) = delete;
    ValueTable(ValueTable&&) = delete;
    ValueTable& operator=(ValueTable&&) = delete;

    // Column count is fixed for the life of a result set; a negative count formats no column. Rows
    // are dropped, not preallocated (see ReserveMore). Reserves the arena, without which stores fail.
    void Format(int ncols);

    // Address space to reserve up front, and so the ceiling on total payload bytes. 2 GB on x64;
    // 256 MB elsewhere, where a larger reservation would fail and drag the heap fallback with it.
    [[nodiscard]] static std::size_t DefaultReserve();

    // Override the default before the first Format(). Returns false if neither the reservation nor
    // the heap fallback could be had, in which case every cell reads back NULL.
    bool Reserve(std::size_t bytes);

    // Discards every payload but keeps the arena reservation for the next fetch, which is what
    // makes a refetch cheap. Column count survives, as StringTable::Clear() did.
    void Clear();

    int Append(); // returns the new row's index

    // Logical rows, like every accessor above; each translates before dropping the sort.
    void Insert(int row);

    // Inert, not undefined, for a row outside the table: a grid that has just been refetched can
    // legitimately be asked to delete a row that no longer exists.
    void Delete(int row);
    void DeleteAll();

    // Reserves cells for nrows more rows.
    void ReserveMore(int nrows);

    [[nodiscard]] int GetRowCount() const { return static_cast<int>(m_images.size()); }
    [[nodiscard]] int GetColumnCount() const { return m_columns; }
    [[nodiscard]] bool IsEmpty() const { return 0 == m_columns && 0 == GetRowCount(); }

    // The raw cell offset, and no longer a NULL test: a NULL cell holds the shared payload's
    // non-zero offset. NullOffset here means "no payload at all". Use IsNullCell().
    [[nodiscard]] CellOffset At(int row, int col) const;
    void SetCell(int row, int col, CellOffset off);

    // The shared Null payload every NULL cell points at, or NullOffset until SetNullText() creates
    // it. Redirecting a cursor's NullOffset onto this is what makes a NULL both render and measure.
    [[nodiscard]] CellOffset NullPayload() const { return m_nullPayload; }

    // True for a cell holding no payload at all and for one holding the shared Null payload. The
    // test is kind-aware, so an empty VARCHAR2 - a Text payload of length 0 - never reads as NULL.
    [[nodiscard]] bool IsNullCell(int row, int col) const { return GetValue(row, col).IsNull(); }

    // Did the fetch stop at the column's length limit rather than at the end of the value? How much
    // is missing is not recoverable here: the payload is already clamped by the time it exists.
    [[nodiscard]] bool IsTruncatedCell(int row, int col) const { return GetValue(row, col).IsTruncated(); }

    // A non-owning handle onto the cell's payload; IsNull() when the cell is NULL.
    [[nodiscard]] Common::SqlValue GetValue(int row, int col) const;

    // The rendered display text parked on the payload's textOffset: the shared marker for a NULL,
    // empty when nothing has been parked. Filled by the fetch worker unless rendering is lazy.
    void GetText(int row, int col, std::string& out) const;

    // Parks UTF-8 display text and returns false, changing nothing, when the cell is NULL or the
    // arena is exhausted. The NULL refusal is load-bearing: every NULL cell shares one payload.
    bool SetText(int row, int col, const char* utf8, std::size_t len);
    bool SetText(int row, int col, const std::string& utf8)
    {
        return SetText(row, col, utf8.data(), utf8.size());
    }

    // Replaces the cell's payload with a fresh Text one carrying `utf8`, which SetText cannot do: it
    // only parks text on a payload that has none yet, so it is a no-op on a cell already displaying.
    bool OverwriteText(int row, int col, const char* utf8, std::size_t len);
    bool OverwriteText(int row, int col, const std::string& utf8)
    {
        return OverwriteText(row, col, utf8.data(), utf8.size());
    }

    // Parks the marker every NULL cell renders, on one shared Null payload this call creates. Call
    // it after Format() and before appending rows, or earlier cells keep offset 0 and measure 0.
    bool SetNullText(const std::string& utf8);

    // The format context lazy rendering reads, by reference so the fetch layer can push every
    // option without a setter each. Defaults render canonical text plus the empty NULL marker.
    Common::SqlFormat& Format() { return m_format; }
    [[nodiscard]] const Common::SqlFormat& Format() const { return m_format; }

    // The fractional seconds precision of a TIMESTAMP column, as the cursor describes it, which a bare
    // FF renders. Nine digits until set; Format() forgets every column's. Inert outside the table.
    void SetColumnPrecision(int col, Common::FractionalPrecision precision);

    // Lazy rendering's on/off. Off, the fetch worker renders eagerly and GetText only reads the
    // parked textOffset; on, GetText renders an unrendered value through Format().
    void SetLazyRender(bool on) { m_lazyRender = on; }
    [[nodiscard]] bool LazyRender() const { return m_lazyRender; }

    // Layout metrics, answering the same four questions StringTable answers and with the same
    // numbers, or row heights and exported column widths shift. Out-of-range is inert, not thrown.
    void GetMaxColumnWidthByFirstLine(Common::nvector<std::size_t>& result, IndexSpan rows) const;
    void GetMaxRowWidthByFirstLine(Common::nvector<std::size_t>& result, IndexSpan columns) const;

    [[nodiscard]] int GetMaxLinesInColumn(int col, LineLimit limit) const;
    [[nodiscard]] int GetMaxLinesInRow(int row, LineLimit limit) const;

    // Per-row image index, as StringRow::m_ImageIndex was. -1 means none.
    [[nodiscard]] int GetImageIndex(int row) const;
    void SetImageIndex(int row, int image);

    // Row map: identity while m_rowMap is empty, so an unsorted result pays for no indirection. A
    // logical row is what every caller sees; a physical row is a position in m_cells.
    [[nodiscard]] int ToPhysical(int row) const;

    // Sort() permutes m_rowMap and nothing else, so a sort moves ints and no value data. Only legal
    // once every row is fetched; Append() extends the permutation and Insert() drops it.
    bool Sort(int col, bool ascending);
    void ClearSort();

    // Keeps m_rowMap and withdraws the column claim, so rows stay put and the glyph goes.
    void MarkSortStale();

    [[nodiscard]] bool IsSorted() const { return !m_rowMap.empty(); }
    [[nodiscard]] int GetSortColumn() const { return m_sortColumn; }
    [[nodiscard]] bool GetSortAscending() const { return m_sortAscending; }

    // Inverse of ToPhysical, and O(n) - for remapping a selection anchor or the focused cell after
    // a sort, never for per-cell work. Identity while unsorted; -1 for a row the map lacks.
    [[nodiscard]] int ToLogical(int physicalRow) const;

    // Exact, not a sizeof(std::string) heuristic: committed arena bytes plus what the three index
    // vectors actually hold.
    [[nodiscard]] std::size_t BytesAllocated() const;

    // Arena() is the raw region payloads are stored into, and it belongs to the UI thread: a fetch
    // worker has a scratch arena of its own and hands payloads over through AdoptCell().
    Common::SqlArena& Arena() { return m_arena; }
    [[nodiscard]] const Common::SqlArena& Arena() const { return m_arena; }

    // Per-column deduplication driven from the fetch loop: returns the offset to publish, the fresh
    // one on a first sighting and an existing payload's offset on a hit. NullOffset passes through.
    CellOffset InternCell(int col, Common::ValueDict::FreshPayload fresh);

    // Copies a payload from a fetch worker's scratch arena into this one on a dictionary miss, or
    // returns the payload already here on a hit. UI thread only, so this arena has one writer.
    CellOffset AdoptCell(int col, const Common::SqlArena& scratch, CellOffset stored);

    // The dictionary itself, for reporting. Its lifetime is this table's: it is dropped by Clear()
    // along with the payloads, because every entry is an offset into them.
    [[nodiscard]] const Common::ValueDict& Dict() const { return m_dict; }

    // The per-column decision, so a measurement can say why a column was or was not interned.
    // Undecided while the sample is taken, during which the column is interned optimistically.
    [[nodiscard]] bool ColumnSampleDecided(int col) const;
    [[nodiscard]] bool ColumnInternable(int col) const;
    [[nodiscard]] ColumnSampleCount ColumnSample(int col) const;

private:
    // decided is sticky, never revisited; started records the optimistic BeginColumn(col, true).
    struct InternSample {
        ColumnSampleCount count;
        bool decided = false;
        bool started = false;
    };

    [[nodiscard]] std::size_t Columns() const { return static_cast<std::size_t>(m_columns); }
    [[nodiscard]] bool InRange(int row, int col) const;
    [[nodiscard]] std::size_t CellIndex(int row, int col) const
    {
        return (static_cast<std::size_t>(row) * Columns()) + static_cast<std::size_t>(col);
    }

    // Value read by physical row, bypassing ToPhysical. Only Sort()'s comparator may use this, as
    // it is writing the map; every public read maps, through At().
    [[nodiscard]] Common::SqlValue PhysicalValue(int physicalRow, int col) const;

    // Creates the shared Null payload on first need; false when the arena cannot hold it.
    // Idempotent within one result set. Clear() drops it, because Reset() invalidates every offset.
    bool EnsureNullPayload();

    InternSample& Sample(unsigned col); // grows m_samples to cover col
    [[nodiscard]] const InternSample* FindSample(int col) const;

    // The per-column policy, factored out so InternCell() and AdoptCell() cannot disagree about it.
    // Both doors bracket their one dictionary call with this pair.
    void BeginSampling(unsigned col);

    // `keptOwnPayload` is the distinctness signal: a first sighting, or a value too long to probe,
    // keeps its own payload. Passed in, as the two doors cannot derive it the same way.
    void CountSample(unsigned col, bool keptOwnPayload);

    Common::SqlArena m_arena;                                   // owns every payload (D7)
    Common::nvector<CellOffset> m_cells{"ValueTable::m_cells"}; // row-major, contiguous, reserve()-able (D4)
    Common::nvector<int> m_images{"ValueTable::m_images"};      // one per row
    Common::nvector<int> m_rowMap{"ValueTable::m_rowMap"};      // empty == identity; Sort() fills it
    CellOffset m_nullPayload = Common::SqlArena::NullOffset; // shared by every NULL cell; NullOffset == none
    int m_columns = 0;

    // What m_rowMap currently means, so the column header can draw its glyph after a repaint and a
    // second click can reverse the direction. -1 when m_rowMap is empty or MarkSortStale() ran.
    int m_sortColumn = -1;
    bool m_sortAscending = true;
    Common::SqlFormat m_format;                            // lazy render's format context
    std::vector<Common::FractionalPrecision> m_precisions; // one per column; Format() resets them
    bool m_lazyRender = false;                             // false == eager path

    // Owned here, not by a fetch worker: a fetch runs in portions, so a task-local dictionary would
    // only deduplicate within its own rows, and its entries are offsets into the arena Clear() resets.
    Common::ValueDict m_dict;
    std::vector<InternSample> m_samples;
};

} // namespace OG2
