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

// 31.08.99 fix: a serious error in skip_back_space
// 18.05.00 fix: a failure in skip_db_name

#include "MetaDictionary/DdlText.h"

#include "MetaDictionary/TextOutput.h"

#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace OraMetaDict {

namespace {

// The classification functions take an unsigned char: a negative char (a non-ASCII byte) is undefined.
bool IsBlank(char ch)
{
    return std::isspace(static_cast<unsigned char>(ch)) != 0;
}

bool IsWordEnd(char ch)
{
    return IsBlank(ch) || std::ispunct(static_cast<unsigned char>(ch)) != 0;
}

bool IsIdentifierChar(char ch)
{
    return std::isalnum(static_cast<unsigned char>(ch)) != 0 || ch == '_' || ch == '$' || ch == '#';
}

// Where a comment that starts at the offset ends, or npos if no comment starts there. A comment left open
// ends with the text.
std::size_t CommentEnd(std::string_view text, std::size_t offset)
{
    const std::string_view start = text.substr(offset, 2);
    if (start == "--") {
        const std::size_t lineFeed = text.find('\n', offset + 2);
        return lineFeed == std::string_view::npos ? text.size() : lineFeed + 1;
    }
    if (start == "/*") {
        const std::size_t close = text.find("*/", offset + 2);
        return close == std::string_view::npos ? text.size() : close + 2;
    }
    return std::string_view::npos;
}

std::size_t QuotedNameLength(std::string_view text)
{
    const std::size_t close = text.find('"', 1);
    return close == std::string_view::npos ? text.size() : close + 1;
}

struct Span {
    std::size_t offset;
    std::size_t length;
};

// The identifier that follows the leading blanks and comments, as an offset and a length in the text.
Span FindIdentifier(std::string_view text)
{
    const std::size_t start = skip_space_and_comments(text);
    const std::string_view rest = text.substr(start);
    if (!rest.empty() && rest.front() == '"') {
        return {start, QuotedNameLength(rest)};
    }
    std::size_t length = 0;
    while (length < rest.size() && IsIdentifierChar(rest[length])) {
        ++length;
    }
    return {start, length};
}

std::size_t IdentifierEnd(std::string_view text)
{
    const Span identifier = FindIdentifier(text);
    return identifier.offset + identifier.length;
}

} // namespace

std::size_t skip_back_space(std::string_view text)
{
    std::size_t length = text.size();
    while (length > 0 && IsBlank(text[length - 1])) {
        --length;
    }
    return length;
}

std::string_view get_word_SP(std::string_view text)
{
    std::size_t start = 0;
    while (start < text.size() && IsWordEnd(text[start])) {
        ++start;
    }
    std::size_t end = start;
    while (end < text.size() && !IsWordEnd(text[end])) {
        ++end;
    }
    return text.substr(start, end - start);
}

std::size_t skip_space_and_comments(std::string_view text)
{
    std::size_t offset = 0;
    while (offset < text.size()) {
        if (IsBlank(text[offset])) {
            ++offset;
            continue;
        }
        const std::size_t commentEnd = CommentEnd(text, offset);
        if (commentEnd == std::string_view::npos) {
            break;
        }
        offset = commentEnd;
    }
    return offset;
}

std::string_view get_word_ID(std::string_view text)
{
    const Span identifier = FindIdentifier(text);
    return text.substr(identifier.offset, identifier.length);
}

std::size_t skip_db_name(std::string_view text)
{
    const std::size_t nameEnd = IdentifierEnd(text);
    const std::size_t dot = nameEnd + skip_space_and_comments(text.substr(nameEnd));
    if (dot < text.size() && text[dot] == '.') {
        return dot + 1 + IdentifierEnd(text.substr(dot + 1));
    }
    return nameEnd;
}

int count_lines(std::string_view text)
{
    return static_cast<int>(std::count(text.begin(), text.end(), '\n'));
}

namespace {

enum class LastLine : std::uint8_t { Ended, Open };

void WriteBlockLine(TextOutput& out, std::string_view line, LastLine end)
{
    if (end == LastLine::Ended) {
        out.PutLine(std::string(line));
    } else {
        out.Put(std::string(line));
    }
}

void WriteTextBlock(TextOutput& out, std::string_view text, bool truncate, bool strip, LastLine lastLine)
{
    assert(truncate || !strip);

    // The trailing blanks go before the split into lines: no empty line is written at the end of the block.
    const std::string_view block = text.substr(0, skip_back_space(text));
    if (!truncate) {
        WriteBlockLine(out, block, lastLine);
        return;
    }
    std::size_t start = 0;
    while (start < block.size()) {
        const std::size_t lineFeed = block.find('\n', start);
        const std::size_t end = lineFeed == std::string_view::npos ? block.size() : lineFeed;
        const std::string_view line = block.substr(start, end - start);
        const std::size_t length = skip_back_space(line);
        if (!strip || length > 0) {
            WriteBlockLine(out, line.substr(0, length), end < block.size() ? LastLine::Ended : lastLine);
        }
        start = end + 1;
    }
}

} // namespace

void write_text_block(TextOutput& out, std::string_view text, bool truncate, bool strip)
{
    WriteTextBlock(out, text, truncate, strip, LastLine::Ended);
}

void write_open_text_block(TextOutput& out, std::string_view text, bool truncate, bool strip)
{
    WriteTextBlock(out, text, truncate, strip, LastLine::Open);
}

void write_substituted_clause(TextOutput& out, std::string_view name)
{
    constexpr std::string_view suffix = "_st";
    // 30: the longest identifier before Oracle 12.2, which an SQL*Plus variable name is held to as well.
    constexpr std::size_t room = 30 - suffix.size();

    std::string variable(name.substr(0, room));
    std::transform(variable.begin(), variable.end(), variable.begin(), [](char ch) {
        const auto byte = static_cast<unsigned char>(ch);
        return std::isalnum(byte) != 0 ? static_cast<char>(std::tolower(byte)) : '_';
    });

    out.PutIndent();
    out.Put("&");
    out.Put(variable);
    out.Put(std::string(suffix));
    out.NewLine();
}

bool starts_with_ignoring_case(std::string_view text, std::string_view prefix)
{
    return text.size() >= prefix.size() &&
           std::equal(prefix.begin(), prefix.end(), text.begin(), [](char left, char right) {
               return std::toupper(static_cast<unsigned char>(left)) ==
                      std::toupper(static_cast<unsigned char>(right));
           });
}

bool equals_ignoring_case(std::string_view text, std::string_view other)
{
    return text.size() == other.size() && starts_with_ignoring_case(text, other);
}

int write_header_break(TextOutput& out, bool oneLine)
{
    if (oneLine) {
        out.Put(" ");
        return 0;
    }
    out.NewLine();
    out.PutIndent();
    return 1;
}

void write_remark(TextOutput& out, std::string_view comment)
{
    std::string line;
    line.reserve(comment.size());
    for (std::size_t position = 0; position < comment.size(); ++position) {
        const char character = comment[position];
        if (character == '\r' && position + 1 < comment.size() && comment[position + 1] == '\n') {
            continue;
        }
        line += character == '\r' || character == '\n' ? ' ' : character;
    }
    out.Put("-- ");
    out.Put(line);
}

} // namespace OraMetaDict
