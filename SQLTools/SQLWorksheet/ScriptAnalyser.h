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

// 28.09.2006 (ak) bXXXXXXX: EXEC does not support bind variables

#pragma once

#include "SQLWorksheet/PlsSqlParser.h"

#include <cstdint>
#include <vector>

// Recognizes an SQL*Plus command at the start of a statement and keeps its tokens up to the end of its
// line. A statement that does not start with a command (SELECT, BEGIN, SET TRANSACTION) is left
// unrecognized, and CommandParser reads it again with the PL/SQL analyser. For EXECUTE, the bind
// variables are collected as well.
class ScriptAnalyser final : public SyntaxAnalyser {
public:
    ScriptAnalyser() = default;
    ~ScriptAnalyser() override = default;

    // CommandParser holds it by address in its lexer: neither copied nor moved.
    ScriptAnalyser(const ScriptAnalyser&) = delete;
    ScriptAnalyser& operator=(const ScriptAnalyser&) = delete;
    ScriptAnalyser(ScriptAnalyser&&) = delete;
    ScriptAnalyser& operator=(ScriptAnalyser&&) = delete;

    void Clear() override;
    void PutToken(const Token& token) override;

    // No token but ends of line and comments since Clear.
    [[nodiscard]] bool IsEmpty() const { return m_state == State::Pending && m_tokens.empty(); }
    // A command was read up to the end of its line.
    [[nodiscard]] bool IsCompleted() const { return m_state == State::Completed; }
    // The statement is not an SQL*Plus command.
    [[nodiscard]] bool IsUnrecognized() const { return m_state == State::Unrecognized; }

    // The tokens of the command, comments and end of line excluded.
    [[nodiscard]] const std::vector<Token>& GetTokens() const { return m_tokens; }
    // The names after a colon in an EXECUTE command.
    [[nodiscard]] const std::vector<Token>& GetBindVarTokens() const { return m_bindVarTokens; }

    // A new map of the keywords and delimiters of script mode, each keyword with all its abbreviations.
    [[nodiscard]] static TokenMapPtr getTokenMap();

private:
    enum class State : std::uint8_t { Pending, Recognized, Completed, Unrecognized };

    void RecognizeCommand(const Token& token);
    void ReadArgument(const Token& token);

    State m_state = State::Pending;
    std::vector<Token> m_tokens;
    std::vector<Token> m_bindVarTokens;
    // The kind of the previous token of an EXECUTE command, to find the colon before a bind variable.
    EToken m_lastToken = EToken::etNONE;
};
