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

// No precompiled header here, deliberately: this file is compiled both with and without one, so
// it has to stay self-contained.

#include "Text/MarkdownTableWriter.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Text {

namespace {

constexpr std::string_view kLineBreak = "<br>";

void WriteDelimiter(std::ostream& out, MarkdownAlignment alignment)
{
    out << (MarkdownAlignment::Right == alignment ? " ---: |" : " --- |");
}

} // namespace

std::string EscapeMarkdownCell(std::string_view utf8)
{
    std::string escaped;
    escaped.reserve(utf8.size());

    // Every byte tested is ASCII, and no byte of a UTF-8 multibyte sequence is, so the text is
    // scanned byte by byte without decoding it.
    for (std::size_t i = 0; i < utf8.size(); ++i) {
        const char c = utf8.at(i);
        switch (c) {
        case '\\':
        case '|':
            escaped += '\\';
            escaped += c;
            break;
        case '\r':
            escaped += kLineBreak;
            if (i + 1 < utf8.size() && '\n' == utf8.at(i + 1)) {
                ++i;
            }
            break;
        case '\n':
            escaped += kLineBreak;
            break;
        default:
            escaped += c;
            break;
        }
    }
    return escaped;
}

MarkdownTableWriter::MarkdownTableWriter(std::ostream& out, std::vector<MarkdownColumn> columns)
    : m_out(out), m_columns(std::move(columns))
{
}

void MarkdownTableWriter::WriteHeader()
{
    if (m_columns.empty()) {
        return;
    }

    std::vector<std::string> headers;
    headers.reserve(m_columns.size());
    std::transform(m_columns.begin(), m_columns.end(), std::back_inserter(headers),
                   [](const MarkdownColumn& column) { return EscapeMarkdownCell(column.header); });
    WriteMarkdownRow(headers);

    m_out << '|';
    for (const MarkdownColumn& column : m_columns) {
        WriteDelimiter(m_out, column.alignment);
    }
    m_out << '\n';
}

void MarkdownTableWriter::WriteRow(const std::vector<std::string>& cells)
{
    std::vector<std::string> escaped;
    escaped.reserve(cells.size());
    std::transform(cells.begin(), cells.end(), std::back_inserter(escaped),
                   [](const std::string& cell) { return EscapeMarkdownCell(cell); });
    WriteMarkdownRow(escaped);
}

void MarkdownTableWriter::WriteMarkdownRow(const std::vector<std::string>& markdownCells)
{
    if (m_columns.empty()) {
        return;
    }

    m_out << '|';
    for (std::size_t col = 0; col < m_columns.size(); ++col) {
        m_out << ' ';
        if (col < markdownCells.size()) {
            m_out << markdownCells.at(col);
        }
        m_out << " |";
    }
    m_out << '\n';
}

} // namespace Text
