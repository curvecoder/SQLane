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

// 07.01.2005 (Ken Clubok) R1092514: SQL*Plus CONNECT/DISCONNECT commands
// 09.01.2005 (ak) bug fix, "&var." does not work
// 09.01.2005 (ak) bug fix, cannot execute "exec null" w/o ending ';'
// 07.02.2005 (Ken Clubok) R1105003: Bind variables
// 13.03.2005 (ak) R1105003: Bind variables
// 20.03.2005 (ak) sql*plus like behaviour for processing ';/'
// 28.09.2006 (ak) bXXXXXXX: EXEC does not support bind variables
// 06.05.2005 (ak) bXXXXXXX: execution of a part line selection does not support bind variables
// 08.09.2011 bug fix, /**/ comments after END of a procedure causes a compilation error
// 17.10.2011 bug fix, Find Object F12 does not recognize an object name if it is sql*plus keyword
// 23.09.2013 bug fix, substitution fails sometimes on text pasted from clipboard

#include "SQLWorksheet/CommandParser.h"

#include "SQLWorksheet/BindVariableTypes.h"
#include "SQLWorksheet/PlSqlAnalyser.h"
#include "SQLWorksheet/PlsSqlParser.h"
#include "SQLWorksheet/ScriptAnalyser.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <numeric>
#include <optional>
#include <regex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr std::string_view Blanks = " \t\r\n";

// The size of a bind variable whose type takes none.
constexpr std::uint16_t NoSize = 0xFFFF;
constexpr std::uint16_t MaxVarchar2Size = 4000;
constexpr std::uint16_t MaxCharSize = 2000;

// The tokens of DEFINE name = value, and of VARIABLE name type ( size ).
constexpr std::size_t DefineName = 1;
constexpr std::size_t DefineEqualSign = 2;
constexpr std::size_t DefineValue = 3;
constexpr std::size_t VariableName = 1;
constexpr std::size_t VariableType = 2;
constexpr std::size_t VariableOpening = 3;
constexpr std::size_t VariableSize = 4;
constexpr std::size_t VariableClosing = 5;
constexpr std::size_t VariableWithoutSize = 3;
constexpr std::size_t VariableWithSize = 6;

constexpr int JavaSourceError = 29536;  // ORA-29536: badly formed source
constexpr int UnexpectedEndError = 921; // ORA-00921: unexpected end of SQL command

struct BindType {
    std::string_view name;
    EBindVariableTypes type = EBVT_UNKNOWN;
};

constexpr std::array BindTypes{
    BindType{"VARCHAR2", EBVT_VARCHAR2},
    BindType{"CHAR", EBVT_CHAR},
    BindType{"NUMBER", EBVT_NUMBER},
    BindType{"BINARY_FLOAT", EBVT_BINARY_FLOAT},
    BindType{"BINARY_DOUBLE", EBVT_BINARY_DOUBLE},
    BindType{"CLOB", EBVT_CLOB},
    BindType{"DATE", EBVT_DATE},
    BindType{"REFCURSOR", EBVT_REFCURSOR},
};

// A part of a multi-line text: from a column of a line, a number of characters or up to the end.
struct TextSpan {
    int line = 0;
    int column = 0;
    int length = -1;
};

std::size_t ToSize(int value)
{
    return static_cast<std::size_t>(value);
}

int ToInt(std::size_t value)
{
    return static_cast<int>(value);
}

bool IsNameChar(char ch)
{
    return std::isalnum(static_cast<unsigned char>(ch)) != 0 || ch == '_';
}

// Stops at a NUL, as the C string the upper case used to be taken from did.
std::string ToUpper(std::string_view text)
{
    std::string upper(text.substr(0, text.find('\0')));
    std::transform(upper.begin(), upper.end(), upper.begin(),
                   [](char ch) { return static_cast<char>(std::toupper(static_cast<unsigned char>(ch))); });
    return upper;
}

// The leading digits, as atoi read them; 0 when there are none. A line, a column or a size never has more
// than MaxDigits digits, and reading no more keeps the number within an int.
int ToNumber(std::string_view text)
{
    constexpr std::size_t MaxDigits = 9;
    const std::string_view digits = text.substr(0, std::min(text.find_first_not_of("0123456789"), MaxDigits));
    return std::accumulate(digits.begin(), digits.end(), 0,
                           [](int number, char digit) { return (number * 10) + (digit - '0'); });
}

// The part of a multi-line text, empty when the text has no such position; a column may point at the end
// of line itself.
std::string TextAt(const std::string& text, const TextSpan& span)
{
    if (span.column < 0) {
        return {};
    }
    std::size_t lineBegin = 0;
    for (int skipped = 0; skipped < span.line; ++skipped) {
        lineBegin = text.find('\n', lineBegin);
        if (lineBegin == std::string::npos) {
            return {};
        }
        ++lineBegin;
    }
    const std::size_t position = lineBegin + ToSize(span.column);
    if (position >= text.size() || text.find('\n', lineBegin) < position) {
        return {};
    }
    return text.substr(position, span.length < 0 ? std::string::npos : ToSize(span.length));
}

// The text of a token of a command, which takes a single line.
std::string TokenText(const std::string& text, const Token& token)
{
    return TextAt(text, TextSpan{0, token.offset, token.length});
}

// A name as Oracle stores it: without its double quotes, else in upper case.
std::string NameOf(const std::string& text, const Token& token, int baseLine)
{
    const std::string name = TextAt(text, TextSpan{token.line - baseLine, token.offset, token.length});
    if (!name.empty() && name.front() == '"') {
        return name.substr(1, name.length() - 2);
    }
    return ToUpper(name);
}

// SQL*Plus ends a statement at a slash alone on its line, and SQL must not keep its closing semicolon.
void TrimStatementEnd(std::string& text, bool keepSemicolon)
{
    text.erase(text.find_last_not_of(Blanks) + 1);

    // 08.09.2011 bug fix, /**/ comments after END of a procedure causes a compilation error
    if (!text.empty() && text.back() == '/') {
        const std::size_t lineEnd = text.rfind('\n');
        if (lineEnd != std::string::npos && text.find_first_not_of(Blanks, lineEnd) == text.size() - 1) {
            text.erase(lineEnd);
        }
    }

    if (!keepSemicolon && !text.empty() && text.back() == ';') {
        text.pop_back();
    }
}

// The message rejects Java source with the line and column of the error. Oracle's message may run over
// several lines, hence [\s\S] where a POSIX dot used to match an end of line.
std::optional<CommandParser::TextPosition> ReadJavaErrorPosition(const std::string& message)
{
    static const std::regex pattern(R"(ORA-29536[\s\S]+at line ([0-9]+), column ([0-9]+)[\s\S])");
    std::smatch match;
    if (!std::regex_search(message, match, pattern)) {
        return std::nullopt;
    }
    return CommandParser::TextPosition{ToNumber(match.str(1)), ToNumber(match.str(2)) - 1};
}

// ORA-00921 raised by a block comes with the line of the block that failed.
std::optional<CommandParser::TextPosition> ReadBlockErrorLine(const std::string& message)
{
    static const std::regex pattern("ORA-06512: +at line ([0-9]+)");
    std::smatch match;
    if (!std::regex_search(message, match, pattern)) {
        return std::nullopt;
    }
    return CommandParser::TextPosition{std::max(ToNumber(match.str(1)) - 1, 0), 0};
}

// The substitution variables, shared by all the worksheets as SQL*Plus shares them in a session.
std::map<std::string, std::string>& Substitutions()
{
    static std::map<std::string, std::string> substitutions;
    return substitutions;
}

// The position of the bind type of that name, BindTypes.size() when there is none. An index and not an
// iterator: std::array's iterator is a pointer with GCC's library and a class with MSVC's.
std::size_t FindBindType(const std::string& name)
{
    return static_cast<std::size_t>(std::distance(
        BindTypes.cbegin(), std::find_if(BindTypes.cbegin(), BindTypes.cend(),
                                         [&name](const BindType& known) { return known.name == name; })));
}

// The type comes first: its name is only read for the message that asks for a size.
std::uint16_t ReadVariableSize(const std::string& type, const std::vector<Token>& tokens,
                               const std::string& text)
{
    switch (tokens.size()) {
    case VariableWithSize: {
        if (tokens.at(VariableOpening).token != EToken::etLEFT_ROUND_BRACKET ||
            tokens.at(VariableClosing).token != EToken::etRIGHT_ROUND_BRACKET) {
            throw CommandParserException("Variable size must be in parentheses.");
        }
        // Wraps around 65536, as the unsigned short it used to be cast to.
        const auto size = static_cast<std::uint16_t>(ToNumber(TokenText(text, tokens.at(VariableSize))));
        if (size == 0) {
            throw CommandParserException("Variable size must be non-zero number.");
        }
        return size;
    }
    case VariableWithoutSize:
        throw CommandParserException("Size is required for \"" + type + '"');
    default:
        throw CommandParserException("Invalid variable parameters : \"" +
                                     text.substr(ToSize(tokens.at(VariableOpening).offset)) + '"');
    }
}

} // namespace

CommandParser::CommandParser(CommandPerformer& performer, bool substitution,
                             bool ignoreCommentsAfterSemicolon)
    : m_performer(performer), m_parser(&m_scriptAnalyser, ScriptAnalyser::getTokenMap()),
      m_substitution(substitution), m_ignoreCommentsAfterSemicolon(ignoreCommentsAfterSemicolon)
{
    Start(TextPosition{});
}

void CommandParser::SetSubstitution(const char* key, const std::string& value)
{
    Substitutions()[key] = value;
}

void CommandParser::Start(TextPosition position, bool inPlSqlMode)
{
    m_baseLine = position.line;
    m_baseColumn = position.column;
    m_lines = 0;
    m_text.clear();
    m_textSubstituted = false;
    m_exeCommand = false;

    m_parser.Clear();
    if (inPlSqlMode) {
        m_parser.SetAnalyzer(&m_plsqlAnalyser);
        m_parser.SetTokenMap(PlSqlAnalyser::getTokenMap());
    } else {
        m_parser.SetAnalyzer(&m_scriptAnalyser);
        m_parser.SetTokenMap(ScriptAnalyser::getTokenMap());
    }
}

void CommandParser::Restart()
{
    Start(TextPosition{m_baseLine + m_lines, 0});
}

bool CommandParser::GetLastExecutedLines(int& first, int& last) const
{
    if (m_lastExecutedBaseLine == -1) {
        return false;
    }
    first = m_lastExecutedBaseLine;
    last = m_lastExecutedBaseLine + m_lastExecutedLines - 1;
    return true;
}

void CommandParser::PutLine(const char* str, int len)
{
    std::string text(str, ToSize(len));
    if (m_substitution && text.find('&') != std::string::npos) {
        text = Substitute(text);
    }

    const int line = m_baseLine + m_lines;
    ++m_lines;
    m_parser.PutLine(line, text.c_str(), ToInt(text.size()));

    if (IsReadingPlSql()) {
        if (m_lines > 1) {
            m_text += '\n';
        }
        m_text.append(text);
    } else if (m_scriptAnalyser.IsUnrecognized()) {
        ReadAsPlSql(line, text);
    } else {
        // The lexer ends each line, so a command is always complete on its line.
        if (!m_scriptAnalyser.IsEmpty()) {
            RunCommand(text);
            Restart();
        } else if (m_parser.IsEmpty()) {
            // Blank lines and comments before a statement are not part of it, unless a comment stays open.
            Restart();
        }
        return;
    }

    if (m_plsqlAnalyser.IsCompleted()) {
        FinalizeAndExecuteSql();
    }
}

void CommandParser::PutEOF()
{
    if (IsReadingPlSql()) {
        m_parser.PutEOF(m_baseLine + m_lines);
        FinalizeAndExecuteSql();
    }
}

// The statement is not a command: the line is read again by the PL/SQL analyser.
void CommandParser::ReadAsPlSql(int line, const std::string& text)
{
    m_parser.Clear();
    m_parser.SetAnalyzer(&m_plsqlAnalyser);
    m_parser.SetTokenMap(PlSqlAnalyser::getTokenMap());
    m_parser.PutLine(line, text.c_str(), ToInt(text.size()));
    m_text.append(text);
}

void CommandParser::RunCommand(const std::string& text)
{
    if (m_sqlOnly) {
        throw CommandParserException("Only SQL allowed in this mode!");
    }

    // A copy: Restart clears the analyser, and a performer may restart the parser.
    const std::vector<Token> tokens = m_scriptAnalyser.GetTokens();
    m_lastExecutedBaseLine = m_baseLine;
    m_lastExecutedLines = m_lines;

    switch (tokens.at(0).token) {
    case EToken::etPROMPT:
    case EToken::etREMARK:
        m_performer.DoMessage(*this, text);
        break;
    case EToken::etDEFINE:
        DoDefine(tokens, text);
        break;
    case EToken::etUNDEFINE:
        DoUndefine(tokens, text);
        break;
    case EToken::etEXECUTE:
        DoExecute(tokens, text);
        break;
    case EToken::etCONNECT:
        DoConnect(tokens, text);
        break;
    case EToken::etDISCONNECT:
        m_performer.DoDisconnect(*this);
        break;
    case EToken::etVARIABLE:
        DoVariable(tokens, text);
        break;
    case EToken::etPRINT:
        DoPrint(tokens, text);
        break;
    default:
        DoUnsupported(tokens, text);
        break;
    }
}

void CommandParser::FinalizeAndExecuteSql()
{
    const bool keepSemicolon = m_plsqlAnalyser.mustHaveClosingSemicolon();
    TrimStatementEnd(m_text, keepSemicolon);
    if (m_ignoreCommentsAfterSemicolon && !keepSemicolon && !m_text.empty()) {
        CutCommentAfterSemicolon();
    }

    m_lastExecutedBaseLine = m_baseLine;
    m_lastExecutedLines = m_lines;
    m_performer.DoExecuteSql(*this, m_text, GetBindVariables(m_text, m_plsqlAnalyser.GetBindVarTokens()));
    Restart();
}

// A comment after the semicolon that ends an SQL statement on its last line would reach the server.
void CommandParser::CutCommentAfterSemicolon()
{
    const Token& end = m_plsqlAnalyser.GetEndOfStatementTocken();
    if (end.line != m_baseLine + m_lines - 1) {
        return;
    }

    std::size_t lastLineBegin = 0;
    if (m_lines != 1) {
        lastLineBegin = m_text.rfind('\n');
        if (lastLineBegin == std::string::npos) {
            return;
        }
        ++lastLineBegin;
    }

    // The statement may already be cut before its semicolon.
    const std::size_t semicolon = lastLineBegin + ToSize(end.offset);
    if (semicolon >= m_text.size() || m_text.at(semicolon) != ';') {
        return;
    }

    static const std::regex commentPattern(R"(;\s*--)");
    const std::string rest = m_text.substr(semicolon);
    if (std::regex_search(rest, commentPattern)) {
        m_performer.DoMessage(*this,
                              R"(Warning: the rest of the last line after ";" is ignored ")" + rest + '"');
        m_text.erase(semicolon);
    }
}

// SQLTools prompts for a value each time an & variable is found, and the first time an && variable is
// found, whose value is then kept.
std::string CommandParser::Substitute(std::string_view line)
{
    std::string substituted;
    std::size_t position = 0;
    while (position < line.size()) {
        if (line.at(position) != '&') {
            substituted += line.at(position);
            ++position;
            continue;
        }

        ++position;
        const bool save = position < line.size() && line.at(position) == '&';
        if (save) {
            ++position;
        }

        const std::string_view rest = line.substr(position);
        const auto nameLength = static_cast<std::size_t>(
            std::distance(rest.begin(), std::find_if_not(rest.begin(), rest.end(), IsNameChar)));
        const std::string name = ToUpper(rest.substr(0, nameLength));
        position += nameLength;
        // 23.09.2013 bug fix, substitution fails sometimes on text pasted from clipboard
        if (position < line.size() && line.at(position) == '.') {
            ++position;
        }

        substituted += ValueOf(name, save);
        m_textSubstituted = true;
    }
    return substituted;
}

std::string CommandParser::ValueOf(const std::string& name, bool save)
{
    const auto known = Substitutions().find(name);
    if (known != Substitutions().end()) {
        return known->second;
    }

    m_performer.GoTo(*this, m_baseLine + m_lines);
    std::string value;
    if (!m_performer.InputValue(*this, "Enter value for \"" + name + "\":", value)) {
        throw CommandParserException("SQLTools: user requested cancel of current operation");
    }
    if (save) {
        Substitutions()[name] = value;
    }
    return value;
}

bool CommandParser::MayHaveCompilationErrors() const
{
    return IsReadingPlSql() && m_plsqlAnalyser.mayHaveCompilationErrors();
}

CommandParser::CodeName CommandParser::GetCodeName() const
{
    CodeName codeName;
    if (!MayHaveCompilationErrors()) {
        return codeName;
    }

    // Without a name, an empty name token makes the check below throw.
    const ProgramUnitName unit = m_plsqlAnalyser.GetProgramUnitName().value_or(ProgramUnitName());
    if (unit.owner.token != EToken::etNONE) {
        codeName.owner = NameOf(m_text, unit.owner, m_baseLine);
        if (codeName.owner.empty()) {
            throw std::runtime_error("CommandParser::GetCodeName: cannot extract object owner.");
        }
    }

    codeName.name = NameOf(m_text, unit.name, m_baseLine);
    if (codeName.name.empty()) {
        throw std::runtime_error("CommandParser::GetCodeName: cannot extract object name.");
    }
    codeName.type = m_plsqlAnalyser.GetSqlType();
    return codeName;
}

std::optional<CommandParser::CodeName> CommandParser::GetCompiledObject() const
{
    if (!IsReadingPlSql()) {
        return std::nullopt;
    }
    const char* type = m_plsqlAnalyser.GetCompiledUnitType();
    const std::optional<ProgramUnitName> unit = m_plsqlAnalyser.GetProgramUnitName();
    if (type == nullptr || !unit.has_value()) {
        return std::nullopt;
    }
    CodeName codeName;
    if (unit->owner.token != EToken::etNONE) {
        codeName.owner = NameOf(m_text, unit->owner, m_baseLine);
    }
    codeName.name = NameOf(m_text, unit->name, m_baseLine);
    codeName.type = type;
    return codeName;
}

int CommandParser::GetErrorBaseLine() const
{
    return IsReadingPlSql() ? m_plsqlAnalyser.GetCompilationErrorBaseToken().line : m_baseLine;
}

CommandParser::TextPosition CommandParser::GetSelectErrorPos(int error, const char* error_text,
                                                             int offset) const
{
    const std::string message(error_text);
    std::optional<TextPosition> position;
    if (error == JavaSourceError) {
        position = ReadJavaErrorPosition(message);
    } else if (error == UnexpectedEndError) {
        position = ReadBlockErrorLine(message);
    }
    const TextPosition found = position.has_value() ? *position : LocateOffset(offset);

    // The block made for EXECUTE starts with a line of its own.
    const int line = found.line != 0 && m_exeCommand ? found.line - 1 : found.line;
    return TextPosition{m_baseLine + line, found.column};
}

CommandParser::TextPosition CommandParser::LocateOffset(int offset) const
{
    // OCI_ATTR_PARSE_ERROR_OFFSET may point past the text: for "BEGIN\n SELECT 1 INTO 1 FROM dual WHERE
    // 1=1\nEND;" it gives 76 instead of 40. SQL*Plus then points at the last character.
    const int end = offset > ToInt(m_text.size()) ? ToInt(m_text.size()) - 1 : offset;
    std::string_view before(m_text);
    before = before.substr(0, end > 0 ? ToSize(end) : 0);
    before = before.substr(0, before.find('\0'));

    const std::size_t lastLineEnd = before.rfind('\n');
    const auto line = static_cast<int>(std::count(before.begin(), before.end(), '\n'));
    const int column = lastLineEnd == std::string_view::npos ? m_baseColumn + ToInt(before.size())
                                                             : ToInt(before.size() - lastLineEnd - 1);
    return TextPosition{line, column};
}

std::vector<std::string> CommandParser::GetBindVariables(const std::string& text,
                                                         const std::vector<Token>& bindVarTokens) const
{
    std::vector<std::string> names;
    names.reserve(bindVarTokens.size());
    std::transform(bindVarTokens.begin(), bindVarTokens.end(), std::back_inserter(names),
                   [&text, this](const Token& token) { return NameOf(text, token, m_baseLine); });
    return names;
}

void CommandParser::DoDefine(const std::vector<Token>& tokens, const std::string& text)
{
    if (m_skipDefineUndefine) {
        return;
    }

    if (tokens.size() == 1) {
        m_performer.DoMessage(*this, "List of all DEFINEs is not implemented yet");
        m_performer.DoNothing(*this);
        return;
    }

    const std::string name = ToUpper(TokenText(text, tokens.at(DefineName)));
    if (tokens.size() == 2) {
        const auto known = Substitutions().find(name);
        m_performer.DoMessage(*this, known != Substitutions().end()
                                         ? "DEFINE " + name + "= \"" + known->second + "\""
                                         : "Symbol " + name + " is UNDEFINED");
        m_performer.DoNothing(*this);
        return;
    }

    // A command takes a single line, so the value is a single token.
    if (TokenText(text, tokens.at(DefineEqualSign)) != "=") {
        throw CommandParserException("DEFINE requires an equal sign (=)");
    }
    if (tokens.size() <= DefineValue) {
        throw CommandParserException("DEFINE requires a value following equal sign");
    }
    const Token& valueToken = tokens.at(DefineValue);
    const bool quoted =
        valueToken.token == EToken::etQUOTED_STRING || valueToken.token == EToken::etDOUBLE_QUOTED_STRING;
    const std::string value = quoted ? TextAt(text, TextSpan{0, valueToken.offset + 1, valueToken.length - 2})
                                     : TokenText(text, valueToken);
    Substitutions()[name] = value;
    m_performer.DoMessage(*this, "DEFINE " + name + "= \"" + value + "\"");
    m_performer.DoNothing(*this);
}

void CommandParser::DoUndefine(const std::vector<Token>& tokens, const std::string& text)
{
    if (m_skipDefineUndefine) {
        return;
    }

    if (tokens.size() > 1) {
        const std::string name = ToUpper(TokenText(text, tokens.at(DefineName)));
        Substitutions().erase(name);
        m_performer.DoMessage(*this, "UNDEFINE " + name);
    }
    m_performer.DoNothing(*this);
}

void CommandParser::DoExecute(const std::vector<Token>& tokens, const std::string& text)
{
    m_exeCommand = true;
    // The call keeps its column, so that the position of an error is the same as in the editor.
    const int callColumn = tokens.at(1).offset;
    m_text = "begin\n" + std::string(ToSize(callColumn), ' ') + TextAt(text, TextSpan{0, callColumn});
    const std::size_t last = m_text.find_last_not_of(Blanks);
    if (last != std::string::npos && m_text.at(last) != ';') {
        m_text += ';';
    }
    m_text += "\nend;";
    m_performer.DoExecuteSql(*this, m_text, GetBindVariables(text, m_scriptAnalyser.GetBindVarTokens()));
}

// With a connect string, connects with it; otherwise asks for the connection dialog.
void CommandParser::DoConnect(const std::vector<Token>& tokens, const std::string& text)
{
    m_performer.DoConnect(*this,
                          tokens.size() > 3 ? TextAt(text, TextSpan{0, tokens.at(1).offset}) : std::string());
}

void CommandParser::DoVariable(const std::vector<Token>& tokens, const std::string& text)
{
    // VARIABLE alone or with a name should list the variables; it does nothing yet.
    if (tokens.size() <= VariableType) {
        m_performer.DoNothing(*this);
        return;
    }

    const std::string name = ToUpper(TokenText(text, tokens.at(VariableName)));
    const std::string typeName = ToUpper(TokenText(text, tokens.at(VariableType)));
    const std::size_t bindType = FindBindType(typeName);
    if (bindType == BindTypes.size()) {
        throw CommandParserException(typeName + " - Unrecognized type.");
    }

    const EBindVariableTypes type = BindTypes.at(bindType).type;
    std::uint16_t size = NoSize;
    if (type == EBVT_VARCHAR2 || type == EBVT_CHAR) {
        size = ReadVariableSize(typeName, tokens, text);
    } else if (tokens.size() > VariableOpening) {
        throw CommandParserException("Unexpected variable parameters : \"" +
                                     text.substr(ToSize(tokens.at(VariableOpening).offset)) + '"');
    }

    // TODO: consider increasing the limit to 32767 because it's valid for pl/sql
    if (type == EBVT_VARCHAR2 && size > MaxVarchar2Size) {
        throw CommandParserException("VARCHAR2 bind variable length cannot exceed 4000.");
    }
    if (type == EBVT_CHAR && size > MaxCharSize) {
        throw CommandParserException("CHAR bind variable length cannot exceed 2000.");
    }
    m_performer.AddBind(*this, name, type, size);
}

// Alone, prints all the variables.
void CommandParser::DoPrint(const std::vector<Token>& tokens, const std::string& text)
{
    if (tokens.size() > 2) {
        throw CommandParserException("PRINT accepts only one parameter!");
    }
    m_performer.PrintBind(*this, tokens.size() == 2 ? ToUpper(TokenText(text, tokens.at(1))) : std::string());
}

// DESCRIBE, SET, SHOW, SPOOL, @ and the other commands SQLTools does not run.
void CommandParser::DoUnsupported(const std::vector<Token>& tokens, const std::string& text)
{
    m_performer.DoMessage(*this, ToUpper(TokenText(text, tokens.at(0))) + " is unsupported. Skipped.");
}
