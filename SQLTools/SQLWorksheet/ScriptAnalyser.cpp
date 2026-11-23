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
// 07.02.2005 (Ken Clubok) R1105003: Bind variables
// 28.09.2006 (ak) bXXXXXXX: EXEC does not support bind variables

#include "SQLWorksheet/ScriptAnalyser.h"

#include "SQLWorksheet/PlsSqlParser.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace {

enum class KeywordKind : std::uint8_t { Delimiter, Command, SetParameter };

struct ScriptKeyword {
    EToken token = EToken::etNONE;
    std::string_view keyword;
    std::size_t minLength = 1;
    KeywordKind kind = KeywordKind::Delimiter;
};

// The words and delimiters of script mode. A keyword declared twice (DEFINE, DESCRIBE, PAUSE and TIMING are
// both commands and SET parameters) keeps its first abbreviations: the map never replaces an entry.
constexpr std::array<ScriptKeyword, 110> Keywords{{
    ScriptKeyword{EToken::etSEMICOLON, ";", 1, KeywordKind::Delimiter},
    ScriptKeyword{EToken::etQUOTE, "'", 1, KeywordKind::Delimiter},
    ScriptKeyword{EToken::etDOUBLE_QUOTE, "\"", 1, KeywordKind::Delimiter},
    ScriptKeyword{EToken::etMINUS, "-", 1, KeywordKind::Delimiter},
    ScriptKeyword{EToken::etSLASH, "/", 1, KeywordKind::Delimiter},
    ScriptKeyword{EToken::etSTAR, "*", 1, KeywordKind::Delimiter},
    ScriptKeyword{EToken::etCOMMERCIAL_AT, "@", 1, KeywordKind::Command},
    ScriptKeyword{EToken::etLEFT_ROUND_BRACKET, "(", 1, KeywordKind::Delimiter},
    ScriptKeyword{EToken::etRIGHT_ROUND_BRACKET, ")", 1, KeywordKind::Delimiter},
    // SQL*Plus commands, with the shortest abbreviation SQL*Plus accepts.
    ScriptKeyword{EToken::etACCEPT, "ACCEPT", 3, KeywordKind::Command},
    ScriptKeyword{EToken::etARCHIVE, "ARCHIVE", 7, KeywordKind::Command},
    ScriptKeyword{EToken::etAPPEND, "APPEND", 1, KeywordKind::Command},
    ScriptKeyword{EToken::etATTRIBUTE, "ATTRIBUTE", 9, KeywordKind::Command},
    ScriptKeyword{EToken::etBREAK, "BREAK", 3, KeywordKind::Command},
    ScriptKeyword{EToken::etBTITLE, "BTITLE", 3, KeywordKind::Command},
    ScriptKeyword{EToken::etCLEAR, "CLEAR", 2, KeywordKind::Command},
    ScriptKeyword{EToken::etCOLUMN, "COLUMN", 3, KeywordKind::Command},
    ScriptKeyword{EToken::etCOMPUTE, "COMPUTE", 4, KeywordKind::Command},
    ScriptKeyword{EToken::etCONNECT, "CONNECT", 4, KeywordKind::Command},
    ScriptKeyword{EToken::etCOPY, "COPY", 4, KeywordKind::Command},
    ScriptKeyword{EToken::etDEFINE, "DEFINE", 3, KeywordKind::Command},
    ScriptKeyword{EToken::etDESCRIBE, "DESCRIBE", 4, KeywordKind::Command},
    ScriptKeyword{EToken::etDISCONNECT, "DISCONNECT", 4, KeywordKind::Command},
    ScriptKeyword{EToken::etEXECUTE, "EXECUTE", 4, KeywordKind::Command},
    ScriptKeyword{EToken::etEXIT, "EXIT", 4, KeywordKind::Command},
    ScriptKeyword{EToken::etEXIT, "QUIT", 4, KeywordKind::Command},
    ScriptKeyword{EToken::etHELP, "HELP", 4, KeywordKind::Command},
    ScriptKeyword{EToken::etHOST, "HOST", 4, KeywordKind::Command},
    ScriptKeyword{EToken::etPAUSE, "PAUSE", 3, KeywordKind::Command},
    ScriptKeyword{EToken::etPRINT, "PRINT", 3, KeywordKind::Command},
    ScriptKeyword{EToken::etPROMPT, "PROMPT", 3, KeywordKind::Command},
    ScriptKeyword{EToken::etRECOVER, "RECOVER", 7, KeywordKind::Command},
    ScriptKeyword{EToken::etREMARK, "REMARK", 3, KeywordKind::Command},
    ScriptKeyword{EToken::etREPFOOTER, "REPFOOTER", 9, KeywordKind::Command},
    ScriptKeyword{EToken::etREPHEADER, "REPHEADER", 9, KeywordKind::Command},
    ScriptKeyword{EToken::etRUN, "RUN", 1, KeywordKind::Command},
    ScriptKeyword{EToken::etSET, "SET", 3, KeywordKind::Command},
    ScriptKeyword{EToken::etSHOW, "SHOW", 3, KeywordKind::Command},
    ScriptKeyword{EToken::etSHUTDOWN, "SHUTDOWN", 8, KeywordKind::Command},
    ScriptKeyword{EToken::etSPOOL, "SPOOL", 3, KeywordKind::Command},
    ScriptKeyword{EToken::etSTART, "START", 3, KeywordKind::Command},
    ScriptKeyword{EToken::etSTARTUP, "STARTUP", 7, KeywordKind::Command},
    ScriptKeyword{EToken::etTIMING, "TIMING", 6, KeywordKind::Command},
    ScriptKeyword{EToken::etTTITLE, "TTITLE", 3, KeywordKind::Command},
    ScriptKeyword{EToken::etUNDEFINE, "UNDEFINE", 5, KeywordKind::Command},
    ScriptKeyword{EToken::etVARIABLE, "VARIABLE", 3, KeywordKind::Command},
    ScriptKeyword{EToken::etWHENEVER, "WHENEVER", 8, KeywordKind::Command},
    // Parameters of SET.
    ScriptKeyword{EToken::etAPPINFO, "APPINFO", 2, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etARRAYSIZE, "ARRAYSIZE", 5, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etAUTOCOMMIT, "AUTOCOMMIT", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etAUTOPRINT, "AUTOPRINT", 5, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etAUTORECOVERY, "AUTORECOVERY", 12, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etAUTOTRACE, "AUTOTRACE", 5, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etBLOCKTERMINATOR, "BLOCKTERMINATOR", 3, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etCMDSEP, "CMDSEP", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etCOLSEP, "COLSEP", 6, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etCOMPATIBILITY, "COMPATIBILITY", 3, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etCONCAT, "CONCAT", 3, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etCOPYCOMMIT, "COPYCOMMIT", 5, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etCOPYTYPECHECK, "COPYTYPECHECK", 13, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etDEFINE, "DEFINE", 3, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etDESCRIBE, "DESCRIBE", 8, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etECHO, "ECHO", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etEDITFILE, "EDITFILE", 5, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etEMBEDDED, "EMBEDDED", 3, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etESCAPE, "ESCAPE", 3, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etFEEDBACK, "FEEDBACK", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etFLAGGER, "FLAGGER", 7, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etFLUSH, "FLUSH", 3, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etHEADING, "HEADING", 3, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etHEADSEP, "HEADSEP", 5, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etINSTANCE, "INSTANCE", 8, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etLINESIZE, "LINESIZE", 3, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etLOBOFFSET, "LOBOFFSET", 5, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etLOGSOURCE, "LOGSOURCE", 9, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etLONG, "LONG", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etLONGCHUNKSIZE, "LONGCHUNKSIZE", 5, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etMARKUP, "MARKUP", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etNEWPAGE, "NEWPAGE", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etNULL, "NULL", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etNUMFORMAT, "NUMFORMAT", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etNUMWIDTH, "NUMWIDTH", 3, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etPAGESIZE, "PAGESIZE", 5, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etPAUSE, "PAUSE", 3, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etRECSEP, "RECSEP", 6, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etRECSEPCHAR, "RECSEPCHAR", 10, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etSCAN, "SCAN", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etSERVEROUTPUT, "SERVEROUTPUT", 9, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etSHIFTINOUT, "SHIFTINOUT", 5, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etSHOWMODE, "SHOWMODE", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etSQLBLANKLINES, "SQLBLANKLINES", 5, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etSQLCASE, "SQLCASE", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etSQLCONTINUE, "SQLCONTINUE", 5, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etSQLNUMBER, "SQLNUMBER", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etSQLPLUSCOMPATIBILITY, "SQLPLUSCOMPATIBILITY", 13, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etSQLPREFIX, "SQLPREFIX", 6, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etSQLPROMPT, "SQLPROMPT", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etSQLTERMINATOR, "SQLTERMINATOR", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etSUFFIX, "SUFFIX", 3, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etTAB, "TAB", 3, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etTERMOUT, "TERMOUT", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etTIME, "TIME", 2, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etTIMING, "TIMING", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etTRIMOUT, "TRIMOUT", 4, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etTRIMSPOOL, "TRIMSPOOL", 5, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etUNDERLINE, "UNDERLINE", 3, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etVERIFY, "VERIFY", 3, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etWRAP, "WRAP", 3, KeywordKind::SetParameter},
    ScriptKeyword{EToken::etEQUAL, "=", 1, KeywordKind::Delimiter},
    ScriptKeyword{EToken::etCOLON, ":", 1, KeywordKind::Delimiter},
}};

bool IsKeywordOf(KeywordKind kind, EToken token)
{
    return std::any_of(Keywords.begin(), Keywords.end(), [kind, token](const ScriptKeyword& entry) {
        return entry.kind == kind && entry.token == token;
    });
}

bool IsEndOfLine(EToken token)
{
    return token == EToken::etEOL || token == EToken::etEOF;
}

} // namespace

TokenMapPtr ScriptAnalyser::getTokenMap()
{
    auto map = std::make_shared<TokenMap>();
    for (const ScriptKeyword& entry : Keywords) {
        // From the full keyword down to its shortest abbreviation; a prefix already taken by a keyword
        // declared earlier keeps that keyword (APP is APPEND, not APPINFO).
        for (std::size_t length = entry.keyword.size(); length > 0 && length >= entry.minLength; --length) {
            map->emplace(entry.keyword.substr(0, length), entry.token);
        }
    }
    return map;
}

void ScriptAnalyser::Clear()
{
    m_state = State::Pending;
    m_tokens.clear();
    m_bindVarTokens.clear();
    m_lastToken = EToken::etNONE;
}

void ScriptAnalyser::PutToken(const Token& token)
{
    // A comment may come before or inside a command; it is never part of it.
    if (token.token == EToken::etCOMMENT) {
        return;
    }
    switch (m_state) {
    case State::Pending:
        RecognizeCommand(token);
        break;
    case State::Recognized:
        ReadArgument(token);
        break;
    case State::Completed:
    case State::Unrecognized:
        // The statement is decided: the next tokens belong to the next statement, read after Clear.
        break;
    }
}

void ScriptAnalyser::RecognizeCommand(const Token& token)
{
    if (IsEndOfLine(token.token)) {
        return;
    }
    if (!IsKeywordOf(KeywordKind::Command, token.token)) {
        m_state = State::Unrecognized;
        return;
    }
    m_state = State::Recognized;
    m_tokens.push_back(token);
}

void ScriptAnalyser::ReadArgument(const Token& token)
{
    if (IsEndOfLine(token.token)) {
        m_state = State::Completed;
        return;
    }
    // SET followed by anything but a parameter of SET is SQL (SET TRANSACTION, SET ROLE), which
    // CommandParser then gives to the PL/SQL analyser.
    if (m_tokens.size() == 1 && m_tokens.front().token == EToken::etSET &&
        !IsKeywordOf(KeywordKind::SetParameter, token.token)) {
        m_tokens.clear();
        m_state = State::Unrecognized;
        return;
    }
    if (m_tokens.front().token == EToken::etEXECUTE) {
        // The word after a colon names a bind variable, except the = of an assignment (:=).
        if (m_lastToken == EToken::etCOLON && token.token != EToken::etEQUAL) {
            m_bindVarTokens.push_back(token);
        }
        m_lastToken = token.token;
    }
    m_tokens.push_back(token);
}
