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

#include "OpenEditor/LineTransforms.h"

#include <algorithm>
#include <cstddef>
#include <cwctype>
#include <string>
#include <string_view>

namespace OpenEditor {

namespace {

constexpr std::wstring_view Blanks = L" \t";
// Centring trims the characters Common::trim_symmetric trimmed for it.
constexpr std::wstring_view CentringTrim = L" \t\n\r";

wchar_t Lower(wchar_t ch)
{
    return static_cast<wchar_t>(std::towlower(static_cast<std::wint_t>(ch)));
}

wchar_t Upper(wchar_t ch)
{
    return static_cast<wchar_t>(std::towupper(static_cast<std::wint_t>(ch)));
}

bool IsLetter(wchar_t ch)
{
    return std::iswalpha(static_cast<std::wint_t>(ch)) != 0;
}

bool IsSpace(wchar_t ch)
{
    return std::iswspace(static_cast<std::wint_t>(ch)) != 0;
}

wchar_t SwapCase(wchar_t ch)
{
    if (std::iswlower(static_cast<std::wint_t>(ch)) != 0) {
        return Upper(ch);
    }
    if (std::iswupper(static_cast<std::wint_t>(ch)) != 0) {
        return Lower(ch);
    }
    return ch;
}

std::wstring Transformed(std::wstring_view text, wchar_t (*transform)(wchar_t))
{
    std::wstring result(text);
    std::transform(result.begin(), result.end(), result.begin(), transform);
    return result;
}

} // namespace

std::wstring ToLowerCase(std::wstring_view text)
{
    return Transformed(text, Lower);
}

std::wstring ToUpperCase(std::wstring_view text)
{
    return Transformed(text, Upper);
}

std::wstring Capitalize(std::wstring_view text)
{
    std::wstring result(text);
    bool afterLetter = false;
    for (wchar_t& ch : result) {
        ch = afterLetter ? Lower(ch) : Upper(ch);
        afterLetter = IsLetter(ch);
    }
    return result;
}

std::wstring InvertCase(std::wstring_view text)
{
    return Transformed(text, SwapCase);
}

std::wstring JustifyLeft(std::wstring_view text)
{
    const std::size_t first = text.find_first_not_of(Blanks);
    if (first == std::wstring_view::npos) {
        return std::wstring(text);
    }
    std::wstring result(text.substr(first));
    result.resize(text.size(), L' ');
    return result;
}

std::wstring JustifyCenter(std::wstring_view text, std::size_t width)
{
    std::wstring_view content = text;
    const std::size_t first = text.find_first_not_of(CentringTrim);
    if (first != std::wstring_view::npos) {
        content = text.substr(first, text.find_last_not_of(CentringTrim) - first + 1);
    }
    if (content.size() >= width) {
        return std::wstring(content);
    }
    std::wstring result((width - content.size()) / 2, L' ');
    result += content;
    result.resize(width, L' ');
    return result;
}

std::wstring JustifyRight(std::wstring_view text, std::size_t width)
{
    const std::size_t last = text.find_last_not_of(Blanks);
    const std::wstring_view content = last == std::wstring_view::npos ? text : text.substr(0, last + 1);
    std::wstring result(std::max(text.size(), width) - content.size(), L' ');
    result += content;
    return result;
}

std::wstring TrimLeadingBlanks(std::wstring_view text)
{
    const std::size_t first = text.find_first_not_of(Blanks);
    return first == std::wstring_view::npos ? std::wstring() : std::wstring(text.substr(first));
}

std::wstring TrimTrailingBlanks(std::wstring_view text)
{
    const std::size_t last = text.find_last_not_of(Blanks);
    return last == std::wstring_view::npos ? std::wstring() : std::wstring(text.substr(0, last + 1));
}

std::wstring CollapseSpaces(std::wstring_view text)
{
    std::wstring result = TrimTrailingBlanks(text);
    const auto inner = std::find_if_not(result.begin(), result.end(), IsSpace);
    const auto bothSpaces = [](wchar_t kept, wchar_t next) { return IsSpace(kept) && IsSpace(next); };
    result.erase(std::unique(inner, result.end(), bothSpaces), result.end());
    return result;
}

} // namespace OpenEditor
