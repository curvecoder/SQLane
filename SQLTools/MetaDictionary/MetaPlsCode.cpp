/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2015,2017 Aleksey Kochetov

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

// 20.11.01 fix: a pakage body text is corrupted if a pakage body header has more
//               then one space between "package" and "body".
// 17.09.02 bug fix: better SQLPlus compatibility

#include "MetaDictionary/MetaPlsCode.h"

#include "MetaDictionary/DdlText.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/TextOutput.h"

#include <cctype>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>

namespace OraMetaDict {

namespace {

// The text from where the word that get_word_SP found in it starts. get_word_SP skips only blanks and
// punctuation before the word, which starts with neither: its first occurrence is the word.
std::string_view FromWord(std::string_view text, std::string_view word)
{
    return word.empty() ? text.substr(text.size()) : text.substr(text.find(word));
}

std::string_view AfterSpaceAndComments(std::string_view text)
{
    return text.substr(skip_space_and_comments(text));
}

bool StartsWithBlank(std::string_view text)
{
    return !text.empty() && std::isspace(static_cast<unsigned char>(text.front())) != 0;
}

// Whether the text starts with the keyword, whatever its case, followed by a blank.
bool StartsWithKeyword(std::string_view text, std::string_view keyword)
{
    return starts_with_ignoring_case(text, keyword) && StartsWithBlank(text.substr(keyword.size()));
}

// Writes the type of the code as the source spells it and returns the source that follows it. The two words
// of a body header keep what separates them in the source ("package   body").
std::string_view WriteSourceType(TextOutput& out, const std::string& type, std::string_view source)
{
    const std::string_view text = AfterSpaceAndComments(source);
    const std::string_view header = FromWord(text, get_word_SP(text));
    if (starts_with_ignoring_case(header, type)) {
        out.Put(std::string(header.substr(0, type.size())));
        return header.substr(type.size());
    }

    const std::string_view first = get_word_SP(header);
    const std::string_view afterFirst = AfterSpaceAndComments(header.substr(first.size()));
    const std::string_view second = get_word_SP(afterFirst);
    const std::string_view fromSecond = FromWord(afterFirst, second);
    const bool isBody = type == "PACKAGE BODY" || type == "TYPE BODY";
    const bool bodyHeader =
        (starts_with_ignoring_case(header, "PACKAGE") || starts_with_ignoring_case(header, "TYPE")) &&
        starts_with_ignoring_case(fromSecond, "BODY");
    if (!isBody || !bodyHeader) {
        throw std::runtime_error("Loading Error: a body header is invalid!");
    }
    const std::size_t length = header.size() - fromSecond.size() + second.size();
    out.Put(std::string(header.substr(0, length)));
    return header.substr(length);
}

// The source of a type after its header "TYPE name AS" or "TYPE name IS".
std::string_view AfterTypeHeader(std::string_view source)
{
    const std::string_view text = AfterSpaceAndComments(source);
    if (!StartsWithKeyword(text, "TYPE")) {
        throw std::runtime_error("Type parsing error: invalid header!");
    }
    const std::string_view name = AfterSpaceAndComments(text.substr(std::string_view("TYPE").size()));
    const std::string_view afterName = name.substr(skip_db_name(name));
    if (!StartsWithBlank(afterName)) {
        throw std::runtime_error("Type parsing error: invalid header!");
    }
    const std::string_view keyword = AfterSpaceAndComments(afterName);
    if (!StartsWithKeyword(keyword, "AS") && !StartsWithKeyword(keyword, "IS")) {
        throw std::runtime_error("Type parsing error: invalid header!");
    }
    return AfterSpaceAndComments(keyword.substr(std::string_view("AS").size()));
}

} // namespace

int PlsCode::Write(TextOutput& out, const WriteSettings& settings) const
{
    int lines = 0;
    if (settings.m_GeneratePrompts) {
        out.PutIndent();
        out.Put("PROMPT CREATE OR REPLACE ");
        out.Put(m_strType);
        out.Put(" ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
        out.NewLine();
        ++lines;
    }
    out.PutIndent();
    out.Put("CREATE OR REPLACE");
    lines += write_header_break(out, settings.m_SQLPlusCompatibility);

    const std::string_view afterType = WriteSourceType(out, m_strType, m_strText);
    out.Put(" ");
    out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
    write_text_block(out, afterType.substr(skip_db_name(afterType)), settings.m_SQLPlusCompatibility, false);
    out.PutLine("/");
    out.NewLine();
    return lines;
}

void Type::WriteAsIncomplete(TextOutput& out, const WriteSettings& settings) const
{
    // A nested table type cannot be declared incomplete before it is created.
    if (StartsWithKeyword(AfterTypeHeader(m_strText), "TABLE")) {
        return;
    }
    out.PutIndent();
    out.Put("CREATE OR REPLACE TYPE ");
    out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
    out.Put(";");
    out.NewLine();
    out.PutLine("/");
}

int JavaSource::Write(TextOutput& out, const WriteSettings& settings) const
{
    int lines = 0;
    if (settings.m_GeneratePrompts) {
        out.PutIndent();
        out.Put("PROMPT CREATE OR REPLACE JAVA SOURCE ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
        out.NewLine();
        ++lines;
    }
    out.PutIndent();
    out.Put("CREATE OR REPLACE AND COMPILE");
    lines += write_header_break(out, settings.m_SQLPlusCompatibility);
    out.Put("JAVA SOURCE NAMED ");
    out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
    out.Put(" AS ");
    out.NewLine();
    write_text_block(out, m_strText, settings.m_SQLPlusCompatibility, false);
    out.PutLine("/");
    out.NewLine();
    return lines;
}

} // namespace OraMetaDict
