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

#include <cstddef>
#include <string_view>

namespace Common::PlsSql {

// An identifier token reduced to the name Oracle resolves: a double-quoted one is taken as written,
// without its quotes, and an unquoted one is folded to upper case when compared.
struct IdentifierName {
    std::wstring_view text;
    bool quoted = false;

    static constexpr IdentifierName FromToken(std::wstring_view token)
    {
        if (token.size() >= 2 && token.front() == L'"' && token.back() == L'"') {
            return {token.substr(1, token.size() - 2), true};
        }
        return {token, false};
    }

    // Only ASCII letters are folded, as in the lexer's other case-insensitive comparisons.
    [[nodiscard]] constexpr wchar_t ResolvedAt(std::size_t pos) const
    {
        const wchar_t ch = text[pos];
        if (quoted || ch < L'a' || ch > L'z') {
            return ch;
        }
        return static_cast<wchar_t>(ch - L'a' + L'A');
    }
};

// Whether two identifier tokens, spelled as the editor's lexer sends them, name the same object for
// Oracle: Foo, FOO and "FOO" are one name, "Foo" is another. The editor compares an END label with the
// name its block declared, and the two are often written in different cases.
inline bool SameIdentifier(std::wstring_view first, std::wstring_view second)
{
    const IdentifierName left = IdentifierName::FromToken(first);
    const IdentifierName right = IdentifierName::FromToken(second);
    if (left.text.size() != right.text.size()) {
        return false;
    }
    for (std::size_t pos = 0; pos < left.text.size(); ++pos) {
        if (left.ResolvedAt(pos) != right.ResolvedAt(pos)) {
            return false;
        }
    }
    return true;
}

} // namespace Common::PlsSql
