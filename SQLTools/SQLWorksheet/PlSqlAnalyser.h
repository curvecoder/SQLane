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

// 13.03.2005 (ak) R1105003: Bind variables
// 28.09.2006 (ak) bXXXXXXX: EXEC does not support bind variables

#pragma once

#include "SQLWorksheet/PlsSqlParser.h"

#include <cstdint>
#include <optional>
#include <vector>

// The kinds of statement PlSqlAnalyser tells apart by their first keywords.
enum class SqlStatementType : std::uint8_t {
    Sql,
    WithQuery12c, // WITH FUNCTION or WITH PROCEDURE (Oracle 12c)
    Block,
    Function,
    Procedure,
    Package,
    PackageBody,
    Trigger,
    Type,
    TypeBody,
    Java,
    JavaSource,
    View,
    // ALTER of a stored unit: compiles it with COMPILE, and ends as an SQL statement.
    AlterUnit
};

// The name of the program unit a statement creates. owner is etNONE when the name was written without
// one.
struct ProgramUnitName {
    Token owner;
    Token name;
};

// Reads an SQL or PL/SQL statement token by token: recognizes its type from its first keywords, then the
// name of the program unit it creates, then waits for the end of the statement. The end depends on the
// type: a semicolon or a slash alone on its line for SQL, the slash for a query declaring functions, the
// slash or the end of the file for PL/SQL and Java. Bind variables are collected all along.
class PlSqlAnalyser final : public SyntaxAnalyser {
public:
    PlSqlAnalyser() = default;
    ~PlSqlAnalyser() override = default;

    // CommandParser holds it by address in its lexer: neither copied nor moved.
    PlSqlAnalyser(const PlSqlAnalyser&) = delete;
    PlSqlAnalyser& operator=(const PlSqlAnalyser&) = delete;
    PlSqlAnalyser(PlSqlAnalyser&&) = delete;
    PlSqlAnalyser& operator=(PlSqlAnalyser&&) = delete;

    // Forgets the statement, except its end token, which is read only once a statement is completed.
    void Clear() override;
    void PutToken(const Token& token) override;

    // No keyword of a program unit was kept: true for most SQL statements, even when completed.
    [[nodiscard]] bool IsEmpty() const { return m_tokens.empty(); }
    [[nodiscard]] bool IsCompleted() const { return m_state == State::Completed; }

    // The type as Oracle names it in USER_ERRORS (PACKAGE BODY, JAVA SOURCE), or SQL, BLOCK, WITH_QUERY_12C.
    [[nodiscard]] const char* GetSqlType() const;
    // PL/SQL must end with a semicolon before the slash; SQL, Java and WITH queries must not.
    [[nodiscard]] bool mustHaveClosingSemicolon() const;
    // A stored program unit (PL/SQL or Java) whose errors can be read from USER_ERRORS.
    [[nodiscard]] bool mayHaveCompilationErrors() const;
    // The name read after the type; none when no name was read.
    [[nodiscard]] std::optional<ProgramUnitName> GetProgramUnitName() const;
    // For ALTER VIEW, PROCEDURE, FUNCTION, PACKAGE, TRIGGER or TYPE ... COMPILE, the type of the unit as
    // ALL_OBJECTS names it; null for any other statement. Oracle reports its errors against the stored
    // source, not against the statement.
    [[nodiscard]] const char* GetCompiledUnitType() const;
    // The keyword compilation errors are counted from: the last keyword kept (BODY excepted), which for a
    // trigger is the first keyword of its body.
    [[nodiscard]] Token GetCompilationErrorBaseToken() const;

    // A new map of the keywords and delimiters the analyser needs.
    [[nodiscard]] static TokenMapPtr getTokenMap();

    // The names after a colon, except the = of an assignment (:=).
    [[nodiscard]] const std::vector<Token>& GetBindVarTokens() const { return m_bindVarTokens; }
    [[nodiscard]] const Token& GetEndOfStatementTocken() const { return m_endOfStatementToken; }

private:
    enum class State : std::uint8_t { TypeRecognition, NameRecognition, Pending, Completed };

    void RecognizeType(const Token& token);
    void RecognizeName(const Token& token);
    void FindEndOfStatement(const Token& token);

    State m_state = State::TypeRecognition;
    SqlStatementType m_sqlType = SqlStatementType::Sql;
    // The keywords that make the type (CREATE OR REPLACE PACKAGE BODY), plus the first keyword of a trigger
    // body.
    std::vector<Token> m_tokens;
    std::vector<Token> m_bindVarTokens;
    // OWNER and NAME, or NAME alone in the first one.
    Token m_firstNameToken;
    Token m_secondNameToken;
    // The kind of the previous token, to find a dotted name and the colon before a bind variable.
    EToken m_lastToken = EToken::etNONE;
    // COMPILE was read in an ALTER of a stored unit.
    bool m_compiles = false;
    Token m_endOfStatementToken;
};
