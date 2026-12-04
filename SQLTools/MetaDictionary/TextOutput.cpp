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

/*
    13.03.2003 bug fix, file writing error on export schema
    06.04.2003 bug fix, DDL reengendering fails if reserved words used as object/column name
*/

#include "MetaDictionary/TextOutput.h"

#include "OpenEditor/OELanguage.h"

#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstddef>
#include <cstdio>
#include <iterator>
#include <list>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace OraMetaDict {

namespace {

// The keywords of the PL/SQL language of the editor, and the rank of its "SQL Keywords" group: a name
// found in that group is quoted. The group is found by its name, the "Operators" group coming first.
class SqlKeywords {
public:
    SqlKeywords() : m_keywords(OpenEditor::LanguagesCollection::Find("PL/SQL")->GetLanguageKeywordMap())
    {
        const std::vector<std::string>& groups =
            OpenEditor::LanguagesCollection::Find("PL/SQL")->GetKeywordGroups();
        const auto group = std::find(groups.begin(), groups.end(), "SQL Keywords");
        m_group = group == groups.end() ? -1 : static_cast<int>(std::distance(groups.begin(), group));
    }

    // A name that passed isRegularName is plain ASCII: widened character by character.
    [[nodiscard]] bool Contains(std::string_view name) const
    {
        const auto keyword = m_keywords->find(std::wstring(name.begin(), name.end()));
        return keyword != m_keywords->end() && keyword->second.groupIndex == m_group;
    }

private:
    OpenEditor::LanguageKeywordMapPtr m_keywords;
    int m_group = -1;
};

// Taken on the first stream, then kept: the language definitions are loaded once, at startup. A stream
// created before them throws, and the next one tries again.
const SqlKeywords& sqlKeywords()
{
    static const SqlKeywords keywords;
    return keywords;
}

// "\n\r" ends one line, as the editor reads it (the Mac line end of OpenEditor::Storage).
int countLines(std::string_view text)
{
    int count = 0;
    std::size_t index = 0;
    while (index < text.size()) {
        const char character = text[index];
        ++index;
        if (character != '\n' && character != '\r') {
            continue;
        }
        if (character == '\n' && index < text.size() && text[index] == '\r') {
            ++index;
        }
        ++count;
    }
    return count;
}

bool isRegularCharacter(char character)
{
    return (character >= 'A' && character <= 'Z') || (character >= '0' && character <= '9') ||
           character == '_' || character == '$' || character == '#';
}

// Oracle stores an unquoted name in upper case: one that starts otherwise needs its quotes.
bool isRegularName(std::string_view name)
{
    return !name.empty() && name.front() >= 'A' && name.front() <= 'Z' &&
           std::all_of(name.begin(), name.end(), isRegularCharacter);
}

std::string toLower(std::string_view name)
{
    std::string lower;
    lower.reserve(name.size());
    std::transform(name.begin(), name.end(), std::back_inserter(lower),
                   [](char character) { return static_cast<char>(std::tolower(character)); });
    return lower;
}

} // namespace

TextOutput::TextOutput(bool lowerDBName) : m_lowerDBName(lowerDBName)
{
    static_cast<void>(sqlKeywords());
}

void TextOutput::SetLike(const TextOutput& other)
{
    m_lowerDBName = other.m_lowerDBName;
    m_indent = other.m_indent;
}

void TextOutput::EnableLineCounter(bool enable)
{
    m_enableLineCounter = enable;
    m_lineCounter = 0;
}

int TextOutput::SetIndent(int indent)
{
    assert(indent > 0);
    const int previous = static_cast<int>(m_indent.size());
    m_indent.resize(static_cast<std::size_t>(indent), ' ');
    return previous;
}

int TextOutput::MoveIndent(int offset)
{
    const int previous = static_cast<int>(m_indent.size());
    const int indent = previous + offset;
    assert(indent >= 0);
    m_indent.resize(static_cast<std::size_t>(indent), ' ');
    return previous;
}

void TextOutput::putCounted(std::string_view text)
{
    if (m_enableLineCounter) {
        m_lineCounter += countLines(text);
    }
    write(text);
}

void TextOutput::PutIndent()
{
    write(m_indent);
}

void TextOutput::NewLine()
{
    putCounted("\n");
}

void TextOutput::Put(const std::string& text)
{
    putCounted(text);
}

void TextOutput::Put(const char* text)
{
    putCounted(text);
}

void TextOutput::Put(const char* text, int length)
{
    assert(length >= 0);
    putCounted(std::string_view(text, static_cast<std::size_t>(length)));
}

void TextOutput::PutLine(const std::string& text)
{
    PutIndent();
    Put(text);
    NewLine();
}

void TextOutput::PutLine(const char* text)
{
    PutIndent();
    Put(text);
    NewLine();
}

void TextOutput::PutLine(const char* text, int length)
{
    PutIndent();
    Put(text, length);
    NewLine();
}

void TextOutput::PutOwnerAndName(const char* owner, const char* name, bool putOwner)
{
    if (putOwner && owner != nullptr && *owner != '\0') {
        SafeWriteDBName(owner);
        Put(".");
    }
    SafeWriteDBName(name);
}

template <class Columns>
void TextOutput::writeColumnList(const Columns& columns, int indent, bool safeWriteDBName)
{
    MoveIndent(indent);
    std::size_t rank = 0;
    for (const std::string& column : columns) {
        PutIndent();
        if (safeWriteDBName) {
            SafeWriteDBName(column);
        } else {
            Put(column);
        }
        if (++rank < columns.size()) {
            Put(",");
        }
        NewLine();
    }
    MoveIndent(-indent);
}

void TextOutput::WriteColumns(const std::vector<std::string>& columns, int indent, bool safeWriteDBName)
{
    writeColumnList(columns, indent, safeWriteDBName);
}

void TextOutput::WriteColumns(const std::list<std::string>& columns, int indent, bool safeWriteDBName)
{
    writeColumnList(columns, indent, safeWriteDBName);
}

void TextOutput::WriteColumns(const std::map<int, std::string>& columns, int indent,
                              const std::map<int, bool>& safeWriteDBName)
{
    MoveIndent(indent);
    int rank = 0;
    for (const auto& column : columns) {
        PutIndent();
        const auto safe = safeWriteDBName.find(rank);
        if (safe == safeWriteDBName.end() || safe->second) {
            SafeWriteDBName(column.second);
        } else {
            Put(column.second);
        }
        if (++rank < static_cast<int>(columns.size())) {
            Put(",");
        }
        NewLine();
    }
    MoveIndent(-indent);
}

void TextOutput::SafeWriteDBName(const char* name)
{
    assert(name != nullptr);
    const std::string_view text(name);
    if (!isRegularName(text)) {
        Put("\"" + std::string(text) + "\"");
        return;
    }
    if (sqlKeywords().Contains(text)) {
        // PUBLIC, the grantee of a public grant or the owner of a public synonym, is written as such.
        Put(text == "PUBLIC" ? std::string(text) : "\"" + std::string(text) + "\"");
        return;
    }
    Put(m_lowerDBName ? toLower(text) : std::string(text));
}

void TextOutput::WriteSQLString(const std::string& text)
{
    std::string quoted;
    quoted.reserve(text.size() + 2);
    quoted += '\'';
    for (const char character : text) {
        if (character == '\'') {
            quoted += '\'';
        }
        quoted += character;
    }
    quoted += '\'';
    Put(quoted);
}

TextOutputInFILE::TextOutputInFILE(std::FILE* file, bool lowerDBName) : TextOutput(lowerDBName), m_file(file)
{
    assert(file != nullptr);
}

int TextOutputInFILE::GetPosition() const
{
    const long position = std::ftell(m_file);
    if (position == -1) {
        throw std::runtime_error("File operation error");
    }
    return static_cast<int>(position);
}

void TextOutputInFILE::write(std::string_view text)
{
    if (std::fwrite(text.data(), 1, text.size(), m_file) < text.size()) {
        throw std::runtime_error("File writing error");
    }
}

TextOutputInMEM::TextOutputInMEM() : TextOutput(true) {}

TextOutputInMEM::TextOutputInMEM(bool lowerDBName, int size) : TextOutput(lowerDBName)
{
    m_text.reserve(static_cast<std::size_t>(size));
}

void TextOutputInMEM::TrimRight(const char* charset)
{
    const std::size_t last = m_text.find_last_not_of(charset);
    m_text.erase(last == std::string::npos ? 0 : last + 1);
}

int TextOutputInMEM::CountLines() const
{
    return countLines(m_text);
}

std::size_t WrittenDBNameLength(const std::string& name)
{
    TextOutputInMEM probe(false, static_cast<int>(name.size()) + 2);
    probe.SafeWriteDBName(name);
    return static_cast<std::size_t>(probe.GetLength());
}

} // namespace OraMetaDict
