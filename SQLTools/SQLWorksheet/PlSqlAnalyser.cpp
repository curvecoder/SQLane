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

// 13.12.2004 bug fix, '/' might be recognized as a statement separator at any position
// 13.03.2005 (ak) R1105003: Bind variables
// 20.03.2005 (ak) bug fix, unnecessary bug report on statement, like this "select * from dual;;"
// 28.09.2006 (ak) bXXXXXXX: EXEC does not support bind variables
// 2017-12-03 added support for 12c WITH FUNCTION/PROCEDURE queries

#include "SQLWorksheet/PlSqlAnalyser.h"

#include "SQLWorksheet/PlsSqlParser.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace {

struct PlSqlKeyword {
    EToken token = EToken::etNONE;
    std::string_view keyword;
};

constexpr std::array<PlSqlKeyword, 61> Keywords{{
    PlSqlKeyword{EToken::etDECLARE, "DECLARE"},
    PlSqlKeyword{EToken::etFUNCTION, "FUNCTION"},
    PlSqlKeyword{EToken::etPROCEDURE, "PROCEDURE"},
    PlSqlKeyword{EToken::etPACKAGE, "PACKAGE"},
    PlSqlKeyword{EToken::etBODY, "BODY"},
    PlSqlKeyword{EToken::etBEGIN, "BEGIN"},
    PlSqlKeyword{EToken::etEXCEPTION, "EXCEPTION"},
    PlSqlKeyword{EToken::etEND, "END"},
    PlSqlKeyword{EToken::etIF, "IF"},
    PlSqlKeyword{EToken::etTHEN, "THEN"},
    PlSqlKeyword{EToken::etELSE, "ELSE"},
    PlSqlKeyword{EToken::etELSIF, "ELSIF"},
    PlSqlKeyword{EToken::etFOR, "FOR"},
    PlSqlKeyword{EToken::etWHILE, "WHILE"},
    PlSqlKeyword{EToken::etLOOP, "LOOP"},
    PlSqlKeyword{EToken::etEXIT, "EXIT"},
    PlSqlKeyword{EToken::etIS, "IS"},
    PlSqlKeyword{EToken::etAS, "AS"},
    PlSqlKeyword{EToken::etSEMICOLON, ";"},
    PlSqlKeyword{EToken::etQUOTE, "'"},
    PlSqlKeyword{EToken::etDOUBLE_QUOTE, "\""},
    PlSqlKeyword{EToken::etLEFT_ROUND_BRACKET, "("},
    PlSqlKeyword{EToken::etRIGHT_ROUND_BRACKET, ")"},
    PlSqlKeyword{EToken::etMINUS, "-"},
    PlSqlKeyword{EToken::etSLASH, "/"},
    PlSqlKeyword{EToken::etSTAR, "*"},
    PlSqlKeyword{EToken::etSELECT, "SELECT"},
    PlSqlKeyword{EToken::etINSERT, "INSERT"},
    PlSqlKeyword{EToken::etUPDATE, "UPDATE"},
    PlSqlKeyword{EToken::etDELETE, "DELETE"},
    PlSqlKeyword{EToken::etALTER, "ALTER"},
    PlSqlKeyword{EToken::etANALYZE, "ANALYZE"},
    PlSqlKeyword{EToken::etCREATE, "CREATE"},
    PlSqlKeyword{EToken::etDROP, "DROP"},
    PlSqlKeyword{EToken::etFROM, "FROM"},
    PlSqlKeyword{EToken::etWHERE, "WHERE"},
    PlSqlKeyword{EToken::etSET, "SET"},
    PlSqlKeyword{EToken::etOPEN, "OPEN"},
    PlSqlKeyword{EToken::etLANGUAGE, "LANGUAGE"},
    PlSqlKeyword{EToken::etLESS, "<"},
    PlSqlKeyword{EToken::etGREATER, ">"},
    PlSqlKeyword{EToken::etTRIGGER, "TRIGGER"},
    PlSqlKeyword{EToken::etTYPE, "TYPE"},
    PlSqlKeyword{EToken::etOR, "OR"},
    PlSqlKeyword{EToken::etREPLACE, "REPLACE"},
    PlSqlKeyword{EToken::etDOT, "."},
    PlSqlKeyword{EToken::etCOLON, ":"},
    PlSqlKeyword{EToken::etEQUAL, "="},
    PlSqlKeyword{EToken::etCOMPOUND, "COMPOUND"},
    PlSqlKeyword{EToken::etJAVA, "JAVA"},
    PlSqlKeyword{EToken::etSOURCE, "SOURCE"},
    PlSqlKeyword{EToken::etAND, "AND"},
    PlSqlKeyword{EToken::etCOMPILE, "COMPILE"},
    PlSqlKeyword{EToken::etNAMED, "NAMED"},
    PlSqlKeyword{EToken::etWITH, "WITH"},
    PlSqlKeyword{EToken::etVIEW, "VIEW"},
    PlSqlKeyword{EToken::etFORCE, "FORCE"},
    PlSqlKeyword{EToken::etNO, "NO"},
    PlSqlKeyword{EToken::etEDITIONABLE, "EDITIONABLE"},
    PlSqlKeyword{EToken::etNONEDITIONABLE, "NONEDITIONABLE"},
    PlSqlKeyword{EToken::etEDITIONING, "EDITIONING"},
}};

constexpr std::size_t MaxSequenceLength = 8;

// The first keywords of each type of statement, in the order they are tried: the first sequence equal to
// the keywords read wins. The unused slots are value-initialized (etUNKNOWN), which no keyword is.
struct RecognitionSequence {
    SqlStatementType type = SqlStatementType::Sql;
    std::array<EToken, MaxSequenceLength> tokens{};
};

constexpr std::array<RecognitionSequence, 35> Sequences{{
    RecognitionSequence{SqlStatementType::WithQuery12c, {EToken::etWITH, EToken::etPROCEDURE}},
    RecognitionSequence{SqlStatementType::WithQuery12c, {EToken::etWITH, EToken::etFUNCTION}},
    RecognitionSequence{SqlStatementType::Block, {EToken::etLESS, EToken::etLESS}},
    RecognitionSequence{SqlStatementType::Block, {EToken::etDECLARE}},
    RecognitionSequence{SqlStatementType::Block, {EToken::etBEGIN}},
    RecognitionSequence{SqlStatementType::Function, {EToken::etCREATE, EToken::etFUNCTION}},
    RecognitionSequence{SqlStatementType::PackageBody, {EToken::etCREATE, EToken::etPACKAGE, EToken::etBODY}},
    RecognitionSequence{SqlStatementType::Package, {EToken::etCREATE, EToken::etPACKAGE}},
    RecognitionSequence{SqlStatementType::Procedure, {EToken::etCREATE, EToken::etPROCEDURE}},
    RecognitionSequence{SqlStatementType::Trigger, {EToken::etCREATE, EToken::etTRIGGER}},
    RecognitionSequence{SqlStatementType::TypeBody, {EToken::etCREATE, EToken::etTYPE, EToken::etBODY}},
    RecognitionSequence{SqlStatementType::Type, {EToken::etCREATE, EToken::etTYPE}},
    RecognitionSequence{SqlStatementType::Function,
                        {EToken::etCREATE, EToken::etOR, EToken::etREPLACE, EToken::etFUNCTION}},
    RecognitionSequence{
        SqlStatementType::PackageBody,
        {EToken::etCREATE, EToken::etOR, EToken::etREPLACE, EToken::etPACKAGE, EToken::etBODY}},
    RecognitionSequence{SqlStatementType::Package,
                        {EToken::etCREATE, EToken::etOR, EToken::etREPLACE, EToken::etPACKAGE}},
    RecognitionSequence{SqlStatementType::Procedure,
                        {EToken::etCREATE, EToken::etOR, EToken::etREPLACE, EToken::etPROCEDURE}},
    RecognitionSequence{SqlStatementType::Trigger,
                        {EToken::etCREATE, EToken::etOR, EToken::etREPLACE, EToken::etTRIGGER}},
    RecognitionSequence{SqlStatementType::TypeBody,
                        {EToken::etCREATE, EToken::etOR, EToken::etREPLACE, EToken::etTYPE, EToken::etBODY}},
    RecognitionSequence{SqlStatementType::Type,
                        {EToken::etCREATE, EToken::etOR, EToken::etREPLACE, EToken::etTYPE}},
    RecognitionSequence{SqlStatementType::JavaSource,
                        {EToken::etCREATE, EToken::etOR, EToken::etREPLACE, EToken::etAND, EToken::etCOMPILE,
                         EToken::etJAVA, EToken::etSOURCE, EToken::etNAMED}},
    RecognitionSequence{SqlStatementType::JavaSource,
                        {EToken::etCREATE, EToken::etOR, EToken::etREPLACE, EToken::etJAVA, EToken::etSOURCE,
                         EToken::etNAMED}},
    RecognitionSequence{SqlStatementType::JavaSource,
                        {EToken::etCREATE, EToken::etAND, EToken::etCOMPILE, EToken::etJAVA, EToken::etSOURCE,
                         EToken::etNAMED}},
    RecognitionSequence{SqlStatementType::JavaSource,
                        {EToken::etCREATE, EToken::etJAVA, EToken::etSOURCE, EToken::etNAMED}},
    RecognitionSequence{SqlStatementType::Java,
                        {EToken::etCREATE, EToken::etOR, EToken::etREPLACE, EToken::etAND, EToken::etCOMPILE,
                         EToken::etJAVA}},
    RecognitionSequence{SqlStatementType::Java,
                        {EToken::etCREATE, EToken::etOR, EToken::etREPLACE, EToken::etJAVA}},
    RecognitionSequence{SqlStatementType::Java,
                        {EToken::etCREATE, EToken::etAND, EToken::etCOMPILE, EToken::etJAVA}},
    RecognitionSequence{SqlStatementType::Java, {EToken::etCREATE, EToken::etJAVA}},
    RecognitionSequence{SqlStatementType::View, {EToken::etCREATE, EToken::etVIEW}},
    RecognitionSequence{SqlStatementType::View,
                        {EToken::etCREATE, EToken::etOR, EToken::etREPLACE, EToken::etVIEW}},
    RecognitionSequence{SqlStatementType::AlterUnit, {EToken::etALTER, EToken::etVIEW}},
    RecognitionSequence{SqlStatementType::AlterUnit, {EToken::etALTER, EToken::etPROCEDURE}},
    RecognitionSequence{SqlStatementType::AlterUnit, {EToken::etALTER, EToken::etFUNCTION}},
    RecognitionSequence{SqlStatementType::AlterUnit, {EToken::etALTER, EToken::etPACKAGE}},
    RecognitionSequence{SqlStatementType::AlterUnit, {EToken::etALTER, EToken::etTRIGGER}},
    RecognitionSequence{SqlStatementType::AlterUnit, {EToken::etALTER, EToken::etTYPE}},
}};

std::size_t LengthOf(const RecognitionSequence& sequence)
{
    std::size_t length = 0;
    while (length < MaxSequenceLength && sequence.tokens.at(length) != EToken::etUNKNOWN) {
        ++length;
    }
    return length;
}

enum class Match : std::uint8_t { None, Incomplete, Exact };

struct Recognition {
    Match match = Match::None;
    SqlStatementType type = SqlStatementType::Sql;
};

bool StartsWith(const RecognitionSequence& sequence, const std::vector<Token>& tokens)
{
    return tokens.size() <= LengthOf(sequence) &&
           std::equal(tokens.begin(), tokens.end(), sequence.tokens.begin(),
                      [](const Token& token, EToken expected) { return token.token == expected; });
}

// Exact when a sequence equals the tokens, Incomplete when the tokens only begin one or more sequences.
Recognition Recognize(const std::vector<Token>& tokens)
{
    Recognition recognition;
    for (const RecognitionSequence& sequence : Sequences) {
        if (!StartsWith(sequence, tokens)) {
            continue;
        }
        if (tokens.size() == LengthOf(sequence)) {
            return {Match::Exact, sequence.type};
        }
        recognition.match = Match::Incomplete;
    }
    return recognition;
}

struct TypeTraits {
    SqlStatementType type = SqlStatementType::Sql;
    const char* name = "";
    bool closingSemicolon = false;
    bool compilationErrors = false;
};

constexpr std::array<TypeTraits, 14> Traits{{
    {SqlStatementType::Sql, "SQL", false, false},
    {SqlStatementType::WithQuery12c, "WITH_QUERY_12C", false, false},
    {SqlStatementType::Block, "BLOCK", true, false},
    {SqlStatementType::Function, "FUNCTION", true, true},
    {SqlStatementType::Procedure, "PROCEDURE", true, true},
    {SqlStatementType::Package, "PACKAGE", true, true},
    {SqlStatementType::PackageBody, "PACKAGE BODY", true, true},
    {SqlStatementType::Trigger, "TRIGGER", true, true},
    {SqlStatementType::Type, "TYPE", true, true},
    {SqlStatementType::TypeBody, "TYPE BODY", true, true},
    {SqlStatementType::Java, "JAVA", false, true},
    {SqlStatementType::JavaSource, "JAVA SOURCE", false, true},
    {SqlStatementType::View, "VIEW", false, true},
    {SqlStatementType::AlterUnit, "ALTER", false, false},
}};

constexpr bool TraitsFollowTheTypes()
{
    for (std::size_t index = 0; index < Traits.size(); ++index) {
        if (static_cast<std::size_t>(Traits.at(index).type) != index) {
            return false;
        }
    }
    return true;
}
static_assert(TraitsFollowTheTypes(), "Traits must list the types in their declaration order");

const TypeTraits& TraitsOf(SqlStatementType type)
{
    return Traits.at(static_cast<std::size_t>(type));
}

bool EndsStatement(SqlStatementType type, EToken token)
{
    if (token == EToken::etEOS) {
        return true;
    }
    if (type == SqlStatementType::Sql || type == SqlStatementType::View ||
        type == SqlStatementType::AlterUnit) {
        return token == EToken::etSEMICOLON;
    }
    // A query declaring functions contains semicolons and is read up to the slash, even at the end of file.
    return type != SqlStatementType::WithQuery12c && token == EToken::etEOF;
}

// The words between CREATE [OR REPLACE] and the type of a view or a unit: [NO] FORCE, EDITIONABLE,
// NONEDITIONABLE, EDITIONING. They change nothing the analyser reads.
bool IsCreateModifier(EToken token)
{
    return token == EToken::etFORCE || token == EToken::etNO || token == EToken::etEDITIONABLE ||
           token == EToken::etNONEDITIONABLE || token == EToken::etEDITIONING;
}

// The type of the unit an ALTER names, as ALL_OBJECTS names it.
const char* AlteredUnitType(EToken token)
{
    switch (token) {
    case EToken::etVIEW:
        return "VIEW";
    case EToken::etPROCEDURE:
        return "PROCEDURE";
    case EToken::etFUNCTION:
        return "FUNCTION";
    case EToken::etPACKAGE:
        return "PACKAGE";
    case EToken::etTRIGGER:
        return "TRIGGER";
    case EToken::etTYPE:
        return "TYPE";
    default:
        return nullptr;
    }
}

bool StartsTriggerBody(EToken token)
{
    return token == EToken::etDECLARE || token == EToken::etBEGIN || token == EToken::etCOMPOUND;
}

} // namespace

TokenMapPtr PlSqlAnalyser::getTokenMap()
{
    auto map = std::make_shared<TokenMap>();
    std::transform(
        Keywords.begin(), Keywords.end(), std::inserter(*map, map->end()),
        [](const PlSqlKeyword& entry) { return TokenMap::value_type(entry.keyword, entry.token); });
    return map;
}

void PlSqlAnalyser::Clear()
{
    m_sqlType = SqlStatementType::Sql;
    m_state = State::TypeRecognition;
    m_tokens.clear();
    m_bindVarTokens.clear();
    m_firstNameToken = Token();
    m_secondNameToken = Token();
    m_lastToken = EToken::etNONE;
    m_compiles = false;
}

const char* PlSqlAnalyser::GetSqlType() const
{
    return TraitsOf(m_sqlType).name;
}

bool PlSqlAnalyser::mustHaveClosingSemicolon() const
{
    return TraitsOf(m_sqlType).closingSemicolon;
}

bool PlSqlAnalyser::mayHaveCompilationErrors() const
{
    return TraitsOf(m_sqlType).compilationErrors;
}

std::optional<ProgramUnitName> PlSqlAnalyser::GetProgramUnitName() const
{
    if (m_secondNameToken.token != EToken::etNONE) {
        return ProgramUnitName{m_firstNameToken, m_secondNameToken};
    }
    if (m_firstNameToken.token != EToken::etNONE) {
        return ProgramUnitName{Token(), m_firstNameToken};
    }
    return std::nullopt;
}

const char* PlSqlAnalyser::GetCompiledUnitType() const
{
    if (m_sqlType != SqlStatementType::AlterUnit || !m_compiles || m_tokens.size() < 2) {
        return nullptr;
    }
    return AlteredUnitType(m_tokens.at(1).token);
}

Token PlSqlAnalyser::GetCompilationErrorBaseToken() const
{
    if (m_tokens.empty()) {
        return {};
    }
    if (m_tokens.back().token != EToken::etBODY) {
        return m_tokens.back();
    }
    return m_tokens.size() > 1 ? *std::next(m_tokens.rbegin()) : Token();
}

void PlSqlAnalyser::PutToken(const Token& token)
{
    // Neither a comment nor an end of line is a word of the statement: a name or a bind variable may follow
    // on the next line.
    if (token.token == EToken::etCOMMENT || token.token == EToken::etEOL) {
        return;
    }

    switch (m_state) {
    case State::TypeRecognition:
        RecognizeType(token);
        // The token that ended the type is the first word of the name.
        if (m_state == State::NameRecognition) {
            RecognizeName(token);
        }
        break;
    case State::NameRecognition:
        RecognizeName(token);
        break;
    case State::Pending:
        FindEndOfStatement(token);
        break;
    case State::Completed:
        // Tokens after the end are left to the server, which reports them as SQL*Plus would; they may still
        // name bind variables.
        break;
    }

    if (m_lastToken == EToken::etCOLON && token.token != EToken::etEQUAL) {
        m_bindVarTokens.push_back(token);
    }
    m_lastToken = token.token;
}

void PlSqlAnalyser::RecognizeType(const Token& token)
{
    if (!m_tokens.empty() && m_tokens.front().token == EToken::etCREATE && IsCreateModifier(token.token)) {
        return;
    }
    // An exact match is not final: a longer sequence may follow (CREATE PACKAGE, then BODY).
    m_tokens.push_back(token);
    if (Recognize(m_tokens).match != Match::None) {
        return;
    }
    m_tokens.pop_back();
    const Recognition recognition = Recognize(m_tokens);
    if (recognition.match == Match::Exact) {
        m_sqlType = recognition.type;
        m_state = State::NameRecognition;
    } else {
        m_state = State::Pending;
    }
}

void PlSqlAnalyser::RecognizeName(const Token& token)
{
    if (m_firstNameToken.token == EToken::etNONE) {
        m_firstNameToken = token;
        return;
    }
    if (token.token == EToken::etDOT) {
        return;
    }
    if (m_lastToken == EToken::etDOT) {
        m_secondNameToken = token;
        return;
    }
    // The word after the name may already end the statement, or be the COMPILE of an ALTER.
    m_state = State::Pending;
    FindEndOfStatement(token);
}

void PlSqlAnalyser::FindEndOfStatement(const Token& token)
{
    if (m_sqlType == SqlStatementType::AlterUnit && token.token == EToken::etCOMPILE) {
        m_compiles = true;
    }
    if (m_sqlType == SqlStatementType::Trigger && m_tokens.back().token == EToken::etTRIGGER &&
        StartsTriggerBody(token.token)) {
        m_tokens.push_back(token);
    }
    if (EndsStatement(m_sqlType, token.token)) {
        m_state = State::Completed;
        m_endOfStatementToken = token;
    }
}
