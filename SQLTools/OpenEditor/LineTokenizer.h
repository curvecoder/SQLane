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

#pragma once

#include "OpenEditor/DelimitersMap.h"

#include <cstddef>
#include <string>
#include <string_view>

namespace OpenEditor {

// Splits a line into the pieces the editor draws or measures: words, single delimiters and blank runs,
// each with its display column (tabs expanded). Blank runs are handed out only when whitespace is shown
// or EnableProcessSpaces is on; otherwise they are skipped.
class LineTokenizer {
public:
    LineTokenizer(bool showWhiteSpace, int tabSpacing, DelimitersMap delimiters);

    // The line must outlive the scan.
    void StartScan(const wchar_t* str, int len);
    bool Next();
    [[nodiscard]] bool IsSpace() const;
    [[nodiscard]] bool Eol() const;

    struct Piece {
        std::wstring_view text;
        int column = 0;
    };

    // At the end of the line, an empty piece at the current column. The text of a blank run is held by the
    // tokenizer until the next call.
    [[nodiscard]] Piece GetCurrentWord() const;

    void EnableProcessSpaces(bool enable);

private:
    [[nodiscard]] bool HidesBlanks() const;
    [[nodiscard]] bool IsDelimiter(wchar_t ch) const;
    [[nodiscard]] int NextTabStop(int position) const;
    void SkipBlanks();

    DelimitersMap m_delimiters;
    std::wstring_view m_line;
    std::size_t m_offset = 0;
    int m_position = 0;
    int m_tabSpacing;
    bool m_showWhiteSpace;
    bool m_processSpaces = false;
    wchar_t m_virtSpaceChar;
    wchar_t m_tabChar;
    mutable std::wstring m_whitespaces;
};

} // namespace OpenEditor
