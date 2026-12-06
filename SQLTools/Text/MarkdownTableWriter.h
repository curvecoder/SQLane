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

#include <ostream>
#include <string>
#include <string_view>
#include <vector>

namespace Text {

// GitHub Flavored Markdown has no left/right default: a column without a colon is left-aligned by
// every renderer, which is why Left writes "---" and only Right carries one.
enum class MarkdownAlignment : unsigned char { Left, Right };

struct MarkdownColumn {
    std::string header;
    MarkdownAlignment alignment = MarkdownAlignment::Left;
};

// One cell's text made safe for a GFM table row: a pipe would end the cell and a line break the
// row, so "|" becomes "\|" and each CRLF, LF or CR becomes "<br>". The backslash is doubled too,
// or a value ending in one would escape the pipe written after it. Nothing else is touched: the
// rest of Markdown's punctuation stays meaningful, as decided for E.1.
[[nodiscard]] std::string EscapeMarkdownCell(std::string_view utf8);

// Writes one GFM table: a header row, the delimiter row that carries the alignment, then the data
// rows. Free of MFC so the grid and the explain plan share it and tests/ checks it offline.
class MarkdownTableWriter {
public:
    // Holds a reference to the stream, so it must not outlive it.
    MarkdownTableWriter(std::ostream& out, std::vector<MarkdownColumn> columns);
    ~MarkdownTableWriter() = default;

    MarkdownTableWriter(const MarkdownTableWriter&) = delete;
    MarkdownTableWriter& operator=(const MarkdownTableWriter&) = delete;
    MarkdownTableWriter(MarkdownTableWriter&&) = delete;
    MarkdownTableWriter& operator=(MarkdownTableWriter&&) = delete;

    // GFM has no table without a header row, so this is not optional. Nothing at all is written
    // for a table without a column: "||" is not read as a table.
    void WriteHeader();

    // Escapes every cell, then writes them as WriteMarkdownRow does.
    void WriteRow(const std::vector<std::string>& cells);

    // Cells that are Markdown already, such as an indented plan operation, which escaping again
    // would print as "&amp;nbsp;". Exactly one cell per column: a short row is padded with empty
    // cells and a long one cut, so a ragged source cannot shift the columns that follow.
    void WriteMarkdownRow(const std::vector<std::string>& markdownCells);

private:
    std::ostream& m_out;
    std::vector<MarkdownColumn> m_columns;
};

} // namespace Text
