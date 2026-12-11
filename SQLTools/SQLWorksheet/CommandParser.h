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
// 07.02.2005 (Ken Clubok) R1105003: Bind variables
// 13.03.2005 (ak) R1105003: Bind variables
// 28.09.2006 (ak) bXXXXXXX: EXEC does not support bind variables

#pragma once

#include "Platform/ExceptionHandling.h"
#include "SQLWorksheet/BindVariableTypes.h"
#include "SQLWorksheet/PlSqlAnalyser.h"
#include "SQLWorksheet/PlsSqlParser.h"
#include "SQLWorksheet/ScriptAnalyser.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

class CommandParser;

// What a script does once CommandParser has split it: the worksheet runs it, the explain plan explains
// its statement, the automated tests record it. Each call receives the parser, whose state about the
// current statement (lines, name of the program unit, position of an error) is valid during the call.
class CommandPerformer {
public:
    CommandPerformer() = default;
    virtual ~CommandPerformer() = default;

    CommandPerformer(const CommandPerformer&) = delete;
    CommandPerformer& operator=(const CommandPerformer&) = delete;
    CommandPerformer(CommandPerformer&&) = delete;
    CommandPerformer& operator=(CommandPerformer&&) = delete;

    // An SQL statement or a PL/SQL block, with the names of its bind variables.
    virtual void DoExecuteSql(CommandParser& parser, const std::string& sql,
                              const std::vector<std::string>& bindVariables) = 0;
    virtual void DoMessage(CommandParser& parser, const std::string& msg) = 0;
    // A command that ran without output: DEFINE, UNDEFINE, VARIABLE without a type.
    virtual void DoNothing(CommandParser& parser) = 0;
    // Asks the value of a substitution variable; false when the user cancels.
    virtual bool InputValue(CommandParser& parser, const std::string& prompt, std::string& value) = 0;
    virtual void GoTo(CommandParser& parser, int line) = 0;
    // An empty connect string asks for the connection dialog.
    virtual void DoConnect(CommandParser& parser, const std::string& connectStr) = 0;
    virtual void DoDisconnect(CommandParser& parser) = 0;
    // The size is 65535 for the types that take none.
    virtual void AddBind(CommandParser& parser, const std::string& var, EBindVariableTypes type,
                         std::uint16_t size) = 0;
    // An empty name prints all the bind variables.
    virtual void PrintBind(CommandParser& parser, const std::string& var) = 0;
};

// Splits a worksheet script into statements and SQL*Plus commands, line by line, and hands each one to a
// CommandPerformer as soon as it is complete. A command (PROMPT, DEFINE, EXECUTE...) takes a single line;
// anything else is read by the PL/SQL analyser up to its end. Substitution variables (&name, &&name) are
// replaced before a line is read; their values are shared by all the parsers, as SQL*Plus shares them in a
// session.
class CommandParser final {
public:
    // A line and a column, in the editor or in the statement.
    struct TextPosition {
        int line = 0;
        int column = 0;
    };

    // The program unit a statement creates; the owner is empty when the name has none.
    struct CodeName {
        std::string owner;
        std::string name;
        std::string type;
    };

    CommandParser(CommandPerformer& performer, bool substitution, bool ignoreCommentsAfterSemicolon);
    ~CommandParser() = default;

    // The lexer and the analysers refer to each other by address: neither copied nor moved.
    CommandParser(const CommandParser&) = delete;
    CommandParser& operator=(const CommandParser&) = delete;
    CommandParser(CommandParser&&) = delete;
    CommandParser& operator=(CommandParser&&) = delete;

    // Refuses SQL*Plus commands: only SQL and PL/SQL are expected.
    void SetSqlOnly(bool sqlOnly) { m_sqlOnly = sqlOnly; }
    // Ignores DEFINE and UNDEFINE, for a pass that must not change the substitution variables.
    void SetSkipDefineUndefine() { m_skipDefineUndefine = true; }
    // Sets a substitution variable; the name is expected in upper case.
    static void SetSubstitution(const char* key, const std::string& value);

    // Starts a statement at this position of the editor. In PL/SQL mode, the lines are read as SQL even
    // when they start with a command.
    void Start(TextPosition position, bool inPlSqlMode = false);
    // Starts the next statement on the line after the current one.
    void Restart();

    // Reads a line, without its end of line; runs the statement or the command it completes.
    void PutLine(const char* str, int len);
    // Runs the statement left open at the end of the script.
    void PutEOF();

    [[nodiscard]] int GetBaseLine() const { return m_baseLine; }
    [[nodiscard]] bool IsTextSubstituted() const { return m_textSubstituted; }
    // The last statement or command run: its first and last lines. False before any.
    bool GetLastExecutedLines(int& first, int& last) const;

    // The statement creates a stored program unit, whose errors can be read from USER_ERRORS.
    [[nodiscard]] bool MayHaveCompilationErrors() const;
    // The program unit, all empty when the statement creates none. Throws std::runtime_error when its
    // name cannot be read back from the statement.
    [[nodiscard]] CodeName GetCodeName() const;
    // The unit an ALTER ... COMPILE compiles; its owner is empty when the statement names none.
    [[nodiscard]] std::optional<CodeName> GetCompiledObject() const;
    // The line compilation errors are counted from.
    [[nodiscard]] int GetErrorBaseLine() const;
    // The position in the editor of the error Oracle reported for the statement: read from the message
    // for ORA-29536 and ORA-00921, else from the offset of the error in the statement.
    [[nodiscard]] TextPosition GetSelectErrorPos(int error, const char* error_text, int offset) const;

private:
    // Replaces the substitution variables of a line, asking the user for the unknown ones.
    std::string Substitute(std::string_view line);
    // The value of a substitution variable, asked when it is unknown and kept when save is set.
    std::string ValueOf(const std::string& name, bool save);
    void ReadAsPlSql(int line, const std::string& text);
    void RunCommand(const std::string& text);
    void FinalizeAndExecuteSql();
    void CutCommentAfterSemicolon();
    [[nodiscard]] bool IsReadingPlSql() const { return m_parser.GetAnalyzer() == &m_plsqlAnalyser; }
    [[nodiscard]] std::vector<std::string> GetBindVariables(const std::string& text,
                                                            const std::vector<Token>& bindVarTokens) const;
    // The position in the statement of an offset in its text; the first line starts at the base column.
    [[nodiscard]] TextPosition LocateOffset(int offset) const;

    void DoDefine(const std::vector<Token>& tokens, const std::string& text);
    void DoUndefine(const std::vector<Token>& tokens, const std::string& text);
    void DoExecute(const std::vector<Token>& tokens, const std::string& text);
    void DoConnect(const std::vector<Token>& tokens, const std::string& text);
    void DoVariable(const std::vector<Token>& tokens, const std::string& text);
    void DoPrint(const std::vector<Token>& tokens, const std::string& text);
    void DoUnsupported(const std::vector<Token>& tokens, const std::string& text);

    CommandPerformer& m_performer;
    ScriptAnalyser m_scriptAnalyser;
    PlSqlAnalyser m_plsqlAnalyser;
    SimplePlsSqlParser m_parser;
    bool m_sqlOnly = false;
    bool m_substitution;
    bool m_ignoreCommentsAfterSemicolon;
    bool m_skipDefineUndefine = false;

    // The statement being read; reset by Start.
    std::string m_text;
    int m_lines = 0;
    int m_baseLine = 0;
    int m_baseColumn = 0;
    bool m_textSubstituted = false;
    // The statement is the block made for an EXECUTE command, one line longer than the command.
    bool m_exeCommand = false;

    int m_lastExecutedBaseLine = -1;
    int m_lastExecutedLines = 0;
};

class CommandParserException : public Platform::AppException {
public:
    explicit CommandParserException(const std::string& text) : Platform::AppException(text) {}
};
