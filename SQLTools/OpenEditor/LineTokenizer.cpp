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

#include "OpenEditor/LineTokenizer.h"

#include "OpenEditor/DelimitersMap.h"

#include <algorithm>
#include <cstddef>
#include <cwctype>
#include <iterator>
#include <string_view>
#include <utility>

namespace OpenEditor {

namespace {

// The marks of visible whitespace: a plain space pads a tab to its stop, a middle dot shows a space and a
// right guillemet a tab. With whitespace hidden, all three are plain spaces.
constexpr wchar_t SpaceMark = 32;
constexpr wchar_t VirtualSpaceMark = 183;
constexpr wchar_t TabMark = 187;

bool IsBlank(wchar_t ch)
{
    return std::iswspace(static_cast<std::wint_t>(ch)) != 0;
}

} // namespace

LineTokenizer::LineTokenizer(bool showWhiteSpace, int tabSpacing, DelimitersMap delimiters)
    : m_delimiters(std::move(delimiters)), m_tabSpacing(tabSpacing), m_showWhiteSpace(showWhiteSpace),
      m_virtSpaceChar(showWhiteSpace ? VirtualSpaceMark : SpaceMark),
      m_tabChar(showWhiteSpace ? TabMark : SpaceMark)
{
}

void LineTokenizer::EnableProcessSpaces(bool enable)
{
    m_processSpaces = enable;
}

bool LineTokenizer::HidesBlanks() const
{
    return !(m_showWhiteSpace || m_processSpaces);
}

bool LineTokenizer::IsDelimiter(wchar_t ch) const
{
    return m_delimiters.Contains(static_cast<unsigned int>(ch));
}

int LineTokenizer::NextTabStop(int position) const
{
    return ((position / m_tabSpacing) + 1) * m_tabSpacing;
}

bool LineTokenizer::Eol() const
{
    return m_offset == m_line.size();
}

bool LineTokenizer::IsSpace() const
{
    return !Eol() && IsBlank(m_line.at(m_offset));
}

void LineTokenizer::SkipBlanks()
{
    for (; m_offset < m_line.size() && IsBlank(m_line.at(m_offset)); ++m_offset) {
        m_position = m_line.at(m_offset) == L'\t' ? NextTabStop(m_position) : m_position + 1;
    }
}

void LineTokenizer::StartScan(const wchar_t* str, int len)
{
    m_line = std::wstring_view(str, static_cast<std::size_t>(std::max(len, 0)));
    m_offset = 0;
    m_position = 0;
    if (HidesBlanks()) {
        SkipBlanks();
    }
}

bool LineTokenizer::Next()
{
    if (Eol()) {
        return false;
    }

    const bool isSpace = IsSpace();
    if (!isSpace) {
        const std::size_t start = m_offset;
        if (IsDelimiter(m_line.at(m_offset))) {
            ++m_offset;
        } else {
            while (m_offset < m_line.size() && !IsDelimiter(m_line.at(m_offset))) {
                ++m_offset;
            }
        }
        m_position += static_cast<int>(m_offset - start);
    }
    if (isSpace || HidesBlanks()) {
        SkipBlanks();
    }
    return !Eol();
}

LineTokenizer::Piece LineTokenizer::GetCurrentWord() const
{
    const std::wstring_view rest = m_line.substr(m_offset);
    if (rest.empty()) {
        return Piece{rest, m_position};
    }
    if (!IsBlank(rest.front())) {
        const std::size_t length =
            IsDelimiter(rest.front())
                ? 1
                : static_cast<std::size_t>(
                      std::distance(rest.begin(), std::find_if(rest.begin(), rest.end(), [this](wchar_t ch) {
                                        return IsDelimiter(ch);
                                    })));
        return Piece{rest.substr(0, length), m_position};
    }

    m_whitespaces.clear();
    int position = m_position;
    for (std::size_t offset = 0; offset < rest.size() && IsBlank(rest.at(offset)); ++offset) {
        if (rest.at(offset) == L'\t') {
            position = NextTabStop(position);
            m_whitespaces += m_tabChar;
            m_whitespaces.resize(static_cast<std::size_t>(position - m_position), SpaceMark);
        } else {
            ++position;
            m_whitespaces += m_virtSpaceChar;
        }
    }
    return Piece{m_whitespaces, m_position};
}

} // namespace OpenEditor
