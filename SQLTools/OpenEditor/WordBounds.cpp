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

#include "OpenEditor/WordBounds.h"

#include "OpenEditor/DelimitersMap.h"

#include <cstddef>
#include <cwctype>
#include <functional>
#include <optional>
#include <string_view>

namespace OpenEditor {

namespace {

// The blanks that the editor's delimiter sets always hold; the run of blanks around a click is made of them.
constexpr std::wstring_view RunBlanks = L" \t\n\r";

bool IsBlank(wchar_t ch)
{
    return std::iswspace(static_cast<std::wint_t>(ch)) != 0;
}

} // namespace

WordBounds::WordBounds(std::wstring_view line, const DelimitersMap& delimiters)
    : m_line(line), m_delimiters(delimiters)
{
}

int WordBounds::AfterBlanks(int from) const
{
    return SkipRight(from, IsBlank);
}

int WordBounds::NextWordStart(int from, DelimiterRun run) const
{
    const int afterBlanks = AfterBlanks(from);
    if (afterBlanks != from) {
        return afterBlanks;
    }
    const int afterSymbols = run == DelimiterRun::Whole
                                 ? SkipRight(from, IsSymbolOf())
                                 : from + (from < Length() && IsSymbolAt(from) ? 1 : 0);
    if (afterSymbols != from) {
        return AfterBlanks(afterSymbols);
    }
    return AfterBlanks(SkipRight(from, IsLetterOf()));
}

int WordBounds::PreviousWordStart(int from, DelimiterRun run) const
{
    const int beforeBlanks = SkipLeft(from, IsBlank);
    const int beforeSymbols = run == DelimiterRun::Whole
                                  ? SkipLeft(beforeBlanks, IsSymbolOf())
                                  : beforeBlanks - (beforeBlanks >= 0 && IsSymbolAt(beforeBlanks) ? 1 : 0);
    if (beforeSymbols != beforeBlanks) {
        return beforeSymbols + 1;
    }
    return SkipLeft(beforeBlanks, IsLetterOf()) + 1;
}

std::optional<IndexSpan> WordBounds::WordAt(int index) const
{
    if (m_line.empty()) {
        return std::nullopt;
    }
    const bool blankHere = IsBlank(At(index));
    const bool blankBefore = index > 0 && IsBlank(At(index - 1));
    const bool amongBlanks = blankHere && (index == 0 || blankBefore);
    if (amongBlanks || (index == Length() && blankBefore)) {
        return std::nullopt;
    }
    // Right after a word, on a blank or at the end of the line, the word is the one before.
    const int at = index == Length() || blankHere ? index - 1 : index;
    if (IsDelimiterAt(at)) {
        return IndexSpan{at, at + 1};
    }
    return IndexSpan{SkipLeft(at, IsLetterOf()) + 1, SkipRight(at, IsLetterOf())};
}

std::optional<IndexSpan> WordBounds::RunAroundDelimiter(int index) const
{
    if (m_line.empty()) {
        return std::nullopt;
    }
    const int at = index >= Length() && IsBlank(m_line.back()) ? Length() - 1 : index;
    if (at >= Length() || !IsDelimiterAt(at)) {
        return std::nullopt;
    }
    const bool onBlank = IsBlank(At(at));
    if (onBlank && at > 0 && !IsDelimiterAt(at - 1)) {
        return std::nullopt;
    }
    const auto inRun = [onBlank](wchar_t ch) {
        return (RunBlanks.find(ch) != std::wstring_view::npos) == onBlank;
    };
    return IndexSpan{SkipLeft(at, inRun) + 1, SkipRight(at, inRun)};
}

int WordBounds::Length() const
{
    return static_cast<int>(m_line.size());
}

wchar_t WordBounds::At(int index) const
{
    // The editor's line buffers end with a null character, which the word steps have always read.
    return index >= 0 && index < Length() ? m_line.at(static_cast<std::size_t>(index)) : L'\0';
}

bool WordBounds::IsDelimiterAt(int index) const
{
    return m_delimiters.get().Contains(static_cast<unsigned int>(At(index)));
}

bool WordBounds::IsSymbolAt(int index) const
{
    return !IsBlank(At(index)) && IsDelimiterAt(index);
}

std::function<bool(wchar_t)> WordBounds::IsSymbolOf() const
{
    return [this](wchar_t ch) {
        return !IsBlank(ch) && m_delimiters.get().Contains(static_cast<unsigned int>(ch));
    };
}

std::function<bool(wchar_t)> WordBounds::IsLetterOf() const
{
    return [this](wchar_t ch) { return !m_delimiters.get().Contains(static_cast<unsigned int>(ch)); };
}

int WordBounds::SkipRight(int from, const std::function<bool(wchar_t)>& inRun) const
{
    int index = from;
    while (index < Length() && inRun(At(index))) {
        ++index;
    }
    return index;
}

int WordBounds::SkipLeft(int from, const std::function<bool(wchar_t)>& inRun) const
{
    int index = from;
    while (index >= 0 && inRun(At(index))) {
        --index;
    }
    return index;
}

} // namespace OpenEditor
