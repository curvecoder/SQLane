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

#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>

namespace OpenEditor {

// How many delimiters in a row a word step crosses: one, or all of them.
enum class DelimiterRun : std::uint8_t { Single, Whole };

// A range of character indexes of a line, end excluded.
struct IndexSpan {
    int start = 0;
    int end = 0;
};

// Finds where words start and end on one line of the editor, by character index; the editor converts the
// indexes to columns. A word is a run of characters that are not delimiters; blanks are delimiters too.
class WordBounds {
public:
    WordBounds(std::wstring_view line, const DelimitersMap& delimiters);

    // The index after the blanks that start at from.
    [[nodiscard]] int AfterBlanks(int from) const;
    // Where the cursor lands on a step to the next word, from the index from.
    [[nodiscard]] int NextWordStart(int from, DelimiterRun run) const;
    // Where the cursor lands on a step to the previous word, the search starting on the character at from.
    // from may be the length of the line: the step then reads the null character that ends the editor's
    // line buffers, as a letter.
    [[nodiscard]] int PreviousWordStart(int from, DelimiterRun run) const;

    // The word, or the single delimiter, at index (the length of the line counts as its last character);
    // nothing on an empty line or among blanks.
    [[nodiscard]] std::optional<IndexSpan> WordAt(int index) const;
    // Around a delimiter at index (an index past the end of a line ending with blanks counts as its last
    // character): the run of blanks if it is a blank, else the run of characters that are not blanks.
    // Nothing on a blank right after a word, or if index is not on a delimiter: the caller then looks for
    // the word.
    [[nodiscard]] std::optional<IndexSpan> RunAroundDelimiter(int index) const;

private:
    [[nodiscard]] int Length() const;
    [[nodiscard]] wchar_t At(int index) const;
    [[nodiscard]] bool IsDelimiterAt(int index) const;
    [[nodiscard]] bool IsSymbolAt(int index) const;
    // Predicates on a character: a delimiter that is not a blank, and a character that is not a delimiter.
    [[nodiscard]] std::function<bool(wchar_t)> IsSymbolOf() const;
    [[nodiscard]] std::function<bool(wchar_t)> IsLetterOf() const;
    // The first index from from, rightwards or leftwards, whose character is not in the run: the length of
    // the line or -1 at the most.
    [[nodiscard]] int SkipRight(int from, const std::function<bool(wchar_t)>& inRun) const;
    [[nodiscard]] int SkipLeft(int from, const std::function<bool(wchar_t)>& inRun) const;

    std::wstring_view m_line;
    std::reference_wrapper<const DelimitersMap> m_delimiters;
};

} // namespace OpenEditor
