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

#include "Text/PasswordClauseMasker.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace Text {

namespace {

bool IsWordChar(char c)
{
    const auto byte = static_cast<unsigned char>(c);
    return std::isalnum(byte) != 0 || c == '_' || c == '$' || c == '#';
}

// keyword is upper case; the word matches it in any case.
bool SameWord(std::string_view word, std::string_view keyword)
{
    return word.size() == keyword.size() &&
           std::equal(word.begin(), word.end(), keyword.begin(), [](char wordChar, char keywordChar) {
               return std::toupper(static_cast<unsigned char>(wordChar)) ==
                      static_cast<unsigned char>(keywordChar);
           });
}

// Walks the statement once, copying it, and puts the marker in place of each password it meets.
class Scanner {
public:
    explicit Scanner(std::string sql) : m_sql(std::move(sql)) {}

    std::string Run()
    {
        while (m_pos < m_sql.size()) {
            const char c = m_sql.at(m_pos);
            if (c == '\'' || c == '"') {
                CopyTo(QuotedEnd(m_pos));
            } else if (IsWordChar(c)) {
                const std::size_t end = WordEnd(m_pos);
                const bool identified = SameWord(m_sql.substr(m_pos, end - m_pos), "IDENTIFIED");
                CopyTo(end);
                if (identified) {
                    MaskIdentifiedBy();
                }
            } else {
                CopyTo(m_pos + 1);
            }
        }
        return m_out;
    }

private:
    [[nodiscard]] std::size_t WordEnd(std::size_t pos) const
    {
        while (pos < m_sql.size() && IsWordChar(m_sql.at(pos))) {
            ++pos;
        }
        return pos;
    }

    [[nodiscard]] std::size_t SpaceEnd(std::size_t pos) const
    {
        while (pos < m_sql.size() && std::isspace(static_cast<unsigned char>(m_sql.at(pos))) != 0) {
            ++pos;
        }
        return pos;
    }

    // The end of the literal or quoted name starting at pos; '' and "" inside it are its own quotes.
    [[nodiscard]] std::size_t QuotedEnd(std::size_t pos) const
    {
        const char quote = m_sql.at(pos);
        for (++pos; pos < m_sql.size(); ++pos) {
            if (m_sql.at(pos) != quote) {
                continue;
            }
            if (pos + 1 < m_sql.size() && m_sql.at(pos + 1) == quote) {
                ++pos;
                continue;
            }
            return pos + 1;
        }
        return pos;
    }

    // The end of the password at pos: quoted, or up to a space or a character that ends a clause.
    [[nodiscard]] std::size_t PasswordEnd(std::size_t pos) const
    {
        if (pos < m_sql.size() && (m_sql.at(pos) == '"' || m_sql.at(pos) == '\'')) {
            return QuotedEnd(pos);
        }
        while (pos < m_sql.size() && std::isspace(static_cast<unsigned char>(m_sql.at(pos))) == 0 &&
               m_sql.at(pos) != ';' && m_sql.at(pos) != ',' && m_sql.at(pos) != ')') {
            ++pos;
        }
        return pos;
    }

    // The end of the keyword after the spaces at pos, or npos when the next word is another one.
    [[nodiscard]] std::size_t KeywordEnd(std::size_t pos, const char* keyword) const
    {
        const std::size_t start = SpaceEnd(pos);
        const std::size_t end = WordEnd(start);
        return SameWord(m_sql.substr(start, end - start), keyword) ? end : std::string::npos;
    }

    // Copies the spaces at m_pos and masks the password after them; false when there is none.
    bool MaskPasswordAt()
    {
        const std::size_t start = SpaceEnd(m_pos);
        const std::size_t end = PasswordEnd(start);
        if (end == start) {
            return false;
        }
        CopyTo(start);
        m_out += PasswordMarker;
        m_pos = end;
        return true;
    }

    // Called after IDENTIFIED: "BY [VALUES] <password> [REPLACE <password>]".
    void MaskIdentifiedBy()
    {
        const std::size_t by = KeywordEnd(m_pos, "BY");
        if (by == std::string::npos) {
            return;
        }
        CopyTo(by);
        const std::size_t values = KeywordEnd(m_pos, "VALUES");
        if (values != std::string::npos) {
            CopyTo(values);
        }
        if (!MaskPasswordAt()) {
            return;
        }
        const std::size_t replace = KeywordEnd(m_pos, "REPLACE");
        if (replace != std::string::npos) {
            CopyTo(replace);
            MaskPasswordAt();
        }
    }

    void CopyTo(std::size_t end)
    {
        m_out.append(m_sql, m_pos, end - m_pos);
        m_pos = end;
    }

    std::string m_sql;
    std::string m_out;
    std::size_t m_pos = 0;
};

} // namespace

std::string MaskPasswordClauses(const std::string& sql)
{
    return Scanner(sql).Run();
}

} // namespace Text
