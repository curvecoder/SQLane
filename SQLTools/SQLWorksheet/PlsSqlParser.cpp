/*
        SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2015 Aleksey Kochetov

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
    16.03.2003 bug fix, plsql match sometimes fails after some edit operations
    13.06.2014 bug fix, prompt with ' is not handled properly
*/

#include "SQLWorksheet/PlsSqlParser.h"

#include "Common/AlternativeQuote.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace {

// The characters that end a word, each read as a one-character token. They are those the lexer gave the
// editor's DelimitersMap, plus '\r' and '\n', which DelimitersMap always adds.
constexpr std::string_view Delimiters = " \t\r\n'\"\\()[]{}+-*/.,!?;:=><%|@&^";

// The blanks of isspace in the C locale. A byte >= 0x80 (UTF-8) is never a blank: the lexer used to pass
// it to isspace as a negative char, which is undefined.
constexpr std::string_view Blanks = " \t\n\v\f\r";

int ToInt(std::size_t value)
{
    return static_cast<int>(value);
}

std::size_t ToSize(int value)
{
    return static_cast<std::size_t>(value);
}

bool IsBlank(std::string_view text)
{
    return text.find_first_not_of(Blanks) == std::string_view::npos;
}

// Only the ASCII letters: the lines are UTF-8, whose bytes toupper would map through the current locale.
char ToUpperAscii(char letter)
{
    return letter >= 'a' && letter <= 'z' ? static_cast<char>(letter - 'a' + 'A') : letter;
}

// Reads the word, or the single delimiter, that starts at offset (not a blank) into token.
std::size_t ReadWord(std::string_view text, std::size_t offset, Token& token)
{
    const std::size_t end = Delimiters.find(text[offset]) != std::string_view::npos
                                ? offset + 1
                                : std::min(text.find_first_of(Delimiters, offset), text.size());

    token.offset = ToInt(offset);
    token.length = ToInt(end - offset);
    token.value.assign(text.substr(offset, end - offset));
    std::transform(token.value.begin(), token.value.end(), token.value.begin(), ToUpperAscii);
    return end;
}

bool Follows(std::string_view text, std::size_t offset, char expected)
{
    return offset < text.size() && text[offset] == expected;
}

} // namespace

SimplePlsSqlParser::SimplePlsSqlParser(SyntaxAnalyser* analyzer, TokenMapPtr tokenMap)
    : m_analyzer(analyzer), m_tokenMap(std::move(tokenMap))
{
}

void SimplePlsSqlParser::Clear()
{
    m_sequenceOf = SequenceOf::None;
    m_qClose = '\0';
}

void SimplePlsSqlParser::SetTokenMap(TokenMapPtr tokenMap)
{
    m_tokenMap = std::move(tokenMap);
}

void SimplePlsSqlParser::SetAnalyzer(SyntaxAnalyser* analyzer)
{
    m_analyzer = analyzer;
    m_analyzer->Clear();
}

void SimplePlsSqlParser::PutEOF(int line)
{
    Token token;
    token.token = EToken::etEOF;
    token.line = line;
    m_analyzer->PutToken(token);
}

bool SimplePlsSqlParser::PutLine(int line, const char* str, int length)
{
    const std::string_view text(str, ToSize(length));

    // The end of line is the last token read retyped, so it keeps that token's length and value
    // (anomaly 26): no analyser reads them, and the behaviour is kept as it was.
    Token token;
    for (std::size_t offset = 0; offset < text.size();) {
        token.token = EToken::etUNKNOWN;
        token.line = line;
        token.offset = ToInt(offset);
        token.length = 0;
        token.value.clear();

        if (m_sequenceOf != SequenceOf::None) {
            offset = ContinueSequence(text, offset, token);
        } else {
            offset = std::min(text.find_first_not_of(Blanks, offset), text.size());
            if (offset == text.size()) {
                break;
            }
            offset = OpenWordSequence(text, ReadWord(text, offset, token), token);
        }

        if (m_sequenceOf == SequenceOf::None) {
            SendToken(text, token);
        }
    }

    // A line comment ends with its line, even when it is empty and was never continued.
    if (m_sequenceOf == SequenceOf::EndLineComment) {
        m_sequenceOf = SequenceOf::None;
    }

    // Sent even while a string is open: a PROMPT whose text holds a single quote must still end there.
    token.token = EToken::etEOL;
    token.line = line;
    token.offset = length;
    m_analyzer->PutToken(token);
    return true;
}

// Classifies the word just read, and opens the string or comment it starts. Returns where reading goes on.
std::size_t SimplePlsSqlParser::OpenWordSequence(std::string_view text, std::size_t offset, Token& token)
{
    if (OpenAlternativeQuote(text, offset, token)) {
        return offset + 2;
    }

    const auto found = m_tokenMap->find(token.value);
    if (found == m_tokenMap->end()) {
        return offset;
    }

    token.token = found->second;
    switch (token.token) {
    case EToken::etQUOTE:
        OpenSequence(SequenceOf::QuotedString, EToken::etQUOTED_STRING, token, "'", 1);
        return offset;
    case EToken::etDOUBLE_QUOTE:
        OpenSequence(SequenceOf::DblQuotedString, EToken::etDOUBLE_QUOTED_STRING, token, "\"", 1);
        return offset;
    case EToken::etMINUS:
        if (!Follows(text, offset, '-')) {
            return offset;
        }
        OpenSequence(SequenceOf::EndLineComment, EToken::etCOMMENT, token, {}, 2);
        return offset + 1;
    case EToken::etSLASH:
        if (!Follows(text, offset, '*')) {
            return offset;
        }
        OpenSequence(SequenceOf::Comment, EToken::etCOMMENT, token, {}, 2);
        return offset + 1;
    default:
        return offset;
    }
}

// Oracle alternative quoting, q'X...X' and nq'X...X'. The word read stops at the delimiter "'", so it is
// complete and offset sits on that quote. Comparing the whole word supplies the identifier boundary:
// "myq'[x]'" is read as the word MYQ, which is not a prefix, followed by an ordinary string.
bool SimplePlsSqlParser::OpenAlternativeQuote(std::string_view text, std::size_t offset, const Token& word)
{
    if ((word.value != "Q" && word.value != "NQ") || offset + 1 >= text.size() || text[offset] != '\'') {
        return false;
    }

    // A blank or a quote cannot delimit a q-literal: the word is an identifier after all.
    const char closer = Common::q_closer_for(text[offset + 1]);
    if (closer == '\0') {
        return false;
    }

    const std::size_t prefix = word.value.size() + 2;
    m_qClose = closer;
    OpenSequence(SequenceOf::QQuotedString, EToken::etQUOTED_STRING, word,
                 std::string(text.substr(ToSize(word.offset), prefix)), prefix);
    return true;
}

void SimplePlsSqlParser::OpenSequence(SequenceOf sequence, EToken kind, const Token& start, std::string value,
                                      std::size_t length)
{
    m_sequenceOf = sequence;
    m_sequenceToken.token = kind;
    m_sequenceToken.line = start.line;
    m_sequenceToken.offset = start.offset;
    m_sequenceToken.length = ToInt(length);
    m_sequenceToken.value = std::move(value);
}

// Where the open string or comment ends in text, past its closing characters; npos when it goes on with
// the next line.
std::size_t SimplePlsSqlParser::SequenceEnd(std::string_view text, std::size_t offset) const
{
    const auto past = [](std::size_t found, std::size_t closing) {
        return found == std::string_view::npos ? found : found + closing;
    };

    switch (m_sequenceOf) {
    case SequenceOf::QuotedString:
        return past(text.find('\'', offset), 1);
    case SequenceOf::DblQuotedString:
        return past(text.find('"', offset), 1);
    case SequenceOf::QQuotedString: {
        // Inside q'X...X' every character is literal text: there is no '' escape, and ';', '/', '--', '/*'
        // and brackets carry no meaning, so none of them may split a statement.
        const std::array<char, 2> closing{m_qClose, '\''};
        return past(text.find(std::string_view(closing.data(), closing.size()), offset), closing.size());
    }
    case SequenceOf::Comment:
        // Searched from the character before offset, so that the slash of "/*/" also closes the comment.
        return past(text.find("*/", offset == 0 ? 0 : offset - 1), 2);
    case SequenceOf::EndLineComment:
    case SequenceOf::None:
        break;
    }
    return text.size();
}

std::size_t SimplePlsSqlParser::ContinueSequence(std::string_view text, std::size_t offset, Token& token)
{
    const std::size_t end = SequenceEnd(text, offset);
    const std::size_t stop = std::min(end, text.size());

    m_sequenceToken.length += ToInt(stop - offset);
    if (m_sequenceOf != SequenceOf::Comment && m_sequenceOf != SequenceOf::EndLineComment) {
        // A string spanning lines is kept without its line breaks.
        m_sequenceToken.value.append(text.substr(offset, stop - offset));
    }

    if (end != std::string_view::npos) {
        m_sequenceOf = SequenceOf::None;
        token = m_sequenceToken;
    }
    return stop;
}

// A slash alone on its line ends a statement, as in SQL*Plus.
void SimplePlsSqlParser::SendToken(std::string_view text, Token& token) const
{
    if (token.token == EToken::etSLASH && IsBlank(text.substr(0, ToSize(token.offset))) &&
        IsBlank(text.substr(ToSize(token.offset + token.length)))) {
        token.token = EToken::etEOS;
    }
    m_analyzer->PutToken(token);
}
