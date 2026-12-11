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

// 25.12.2004 (ak) added SimpleSyntaxAnalyser - a simple helper class
// 13.03.2005 (ak) R1105003: Bind variables

#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

enum class EToken : std::int16_t {
    etNONE = -1,
    etUNKNOWN,

    // tokens for pl/sql
    etPROCEDURE,
    etFUNCTION,
    etPACKAGE,
    etBODY,
    etDECLARE,
    etBEGIN,
    etEXCEPTION,
    etEND,
    etIF,
    etTHEN,
    etELSE,
    etELSIF,
    etFOR,
    etWHILE,
    etLOOP,
    etEXIT,
    etDOT,
    etCOMMA,
    etCOLON,
    etSEMICOLON,
    etQUOTE,
    etDOUBLE_QUOTE,
    etLEFT_ROUND_BRACKET,
    etRIGHT_ROUND_BRACKET,
    etMINUS,
    etSLASH,
    etSTAR,
    etIS,
    etAS,
    etSELECT,
    etINSERT,
    etUPDATE,
    etDELETE,
    etMERGE,
    etALTER,
    etANALYZE,
    etCREATE,
    etDROP,
    etFROM,
    etWHERE,
    etGROUP,
    etORDER,
    etBY,
    etSET,
    etOPEN,
    etLANGUAGE,
    etLESS,
    etGREATER,
    etTRIGGER,
    etTYPE,
    etOR,
    etREPLACE,
    etAT_SIGN,
    etPERCENT_SIGN,
    etEQUAL,
    etJAVA,
    etSOURCE,
    etAND,
    etCOMPILE,
    etNAMED,
    etWITH,
    etJOIN,
    // added for set operators support in alias resolution
    etUNION,
    etINTERSECT,
    etALL,
    etINTO,  // added for MERGE INTO
    etUSING, // added for MERGE USING

    // second level tokens
    etEOL,
    etEOF,
    etEOS, // end of statement
    etNUMBER,
    etDELIMITER,
    // etIDENTIFIER, dropped
    etQUOTED_STRING,
    etDOUBLE_QUOTED_STRING,
    etCOMMENT,

    // tokens for script mode
    etCOMMERCIAL_AT,
    etACCEPT,
    etARCHIVE,
    etAPPEND,
    etATTRIBUTE,
    etBREAK,
    etBTITLE,
    etCLEAR,
    etCOLUMN,
    etCOMPUTE,
    etCONNECT,
    etCOPY,
    etDEFINE,
    etDESCRIBE,
    etDISCONNECT,
    etEXECUTE,
    // etEXIT, defined for pl/sql
    etHELP,
    etHOST,
    etPAUSE,
    etPRINT,
    etPROMPT,
    etRECOVER,
    etREMARK,
    etREPFOOTER,
    etREPHEADER,
    etRUN,
    // etSET, defined for pl/sql
    etSHOW,
    etSHUTDOWN,
    etSPOOL,
    etSTART,
    etSTARTUP,
    etTIMING,
    etTTITLE,
    etUNDEFINE,
    etVARIABLE,
    etWHENEVER,
    // SET parameters
    etAPPINFO,
    etARRAYSIZE,
    etAUTOCOMMIT,
    etAUTOPRINT,
    etAUTORECOVERY,
    etAUTOTRACE,
    etBLOCKTERMINATOR,
    etCMDSEP,
    etCOLSEP,
    etCOMPATIBILITY,
    etCONCAT,
    etCOPYCOMMIT,
    etCOPYTYPECHECK,
    // etDEFINE, defined as command
    // etDESCRIBE, defined as command
    etECHO,
    etEDITFILE,
    etEMBEDDED,
    etESCAPE,
    etFEEDBACK,
    etFLAGGER,
    etFLUSH,
    etHEADING,
    etHEADSEP,
    etINSTANCE,
    etLINESIZE,
    etLOBOFFSET,
    etLOGSOURCE,
    etLONG,
    etLONGCHUNKSIZE,
    etMARKUP,
    etNEWPAGE,
    etNULL,
    etNUMFORMAT,
    etNUMWIDTH,
    etPAGESIZE,
    // etPAUSE, defined as command
    etRECSEP,
    etRECSEPCHAR,
    etSCAN,
    etSERVEROUTPUT,
    etSHIFTINOUT,
    etSHOWMODE,
    etSQLBLANKLINES,
    etSQLCASE,
    etSQLCONTINUE,
    etSQLNUMBER,
    etSQLPLUSCOMPATIBILITY,
    etSQLPREFIX,
    etSQLPROMPT,
    etSQLTERMINATOR,
    etSUFFIX,
    etTAB,
    etTERMOUT,
    etTIME,
    // etTIMING, defined as command
    etTRIMOUT,
    etTRIMSPOOL,
    etUNDERLINE,
    etVERIFY,
    etWRAP,

    // for TRIGGER header parsing
    etON,
    etBEFORE,
    etAFTER,
    etINSTEAD,
    etCOMPOUND,

    // for views, edition modifiers and ALTER ... COMPILE
    etVIEW,
    etFORCE,
    etNO,
    etEDITIONABLE,
    etNONEDITIONABLE,
    etEDITIONING,
};

using TokenMap = std::map<std::string, EToken>;
using TokenMapPtr = std::shared_ptr<TokenMap>;

// A token of one line: strings and comments that span lines are sent once closed, from the line where
// they start.
struct Token {
    EToken token = EToken::etNONE;
    int line = 0;
    int offset = 0;
    int length = 0;
    std::string value;

    [[nodiscard]] int begCol() const { return offset; }
    [[nodiscard]] int endCol() const { return offset + length; }

    explicit operator EToken() const { return token; }
};

class SyntaxAnalyser {
public:
    SyntaxAnalyser() = default;
    virtual ~SyntaxAnalyser() = default;

    virtual void Clear() = 0;
    virtual void PutToken(const Token& token) = 0;

protected:
    // Copied or moved through a derived class only, so that an analyser is never sliced.
    SyntaxAnalyser(const SyntaxAnalyser&) = default;
    SyntaxAnalyser& operator=(const SyntaxAnalyser&) = default;
    SyntaxAnalyser(SyntaxAnalyser&&) = default;
    SyntaxAnalyser& operator=(SyntaxAnalyser&&) = default;
};

class SimpleSyntaxAnalyser : public SyntaxAnalyser {
public:
    [[nodiscard]] const std::vector<Token>& GetTokens() const { return m_tokens; }

    void Clear() override { m_tokens.clear(); }
    void PutToken(const Token& token) override { m_tokens.push_back(token); }

private:
    std::vector<Token> m_tokens;
};

// Splits the lines of a script into tokens for a SyntaxAnalyser. Words are upper-cased (ASCII letters
// only) and classified by the token map; a word the map does not know is sent as etUNKNOWN.
// Known limit: two adjacent single quotes inside a string are read as two strings, which no analyser
// needs to tell apart for now.
class SimplePlsSqlParser final {
public:
    SimplePlsSqlParser(SyntaxAnalyser* analyzer, TokenMapPtr tokenMap);
    ~SimplePlsSqlParser() = default;

    // Holds the analyser by address and the state of an open string or comment: neither copied nor moved.
    SimplePlsSqlParser(const SimplePlsSqlParser&) = delete;
    SimplePlsSqlParser& operator=(const SimplePlsSqlParser&) = delete;
    SimplePlsSqlParser(SimplePlsSqlParser&&) = delete;
    SimplePlsSqlParser& operator=(SimplePlsSqlParser&&) = delete;

    // Forgets an open string or comment, so that the next line is read as code.
    void Clear();
    void SetTokenMap(TokenMapPtr tokenMap);
    [[nodiscard]] TokenMapPtr GetTokenMapPtr() const { return m_tokenMap; }

    // Sends the tokens of the line, then its end of line: an empty token at the end of the line. Always true.
    bool PutLine(int line, const char* str, int length);
    void PutEOF(int line);

    void SetAnalyzer(SyntaxAnalyser* analyzer);
    [[nodiscard]] SyntaxAnalyser* GetAnalyzer() const { return m_analyzer; }

    // False while a string or a comment opened on a previous line is not closed.
    [[nodiscard]] bool IsEmpty() const { return m_sequenceOf == SequenceOf::None; }

private:
    enum class SequenceOf : std::uint8_t {
        None,
        QuotedString,
        DblQuotedString,
        EndLineComment,
        Comment,
        QQuotedString
    };

    std::size_t OpenWordSequence(std::string_view text, std::size_t offset, Token& token);
    bool OpenAlternativeQuote(std::string_view text, std::size_t offset, const Token& word);
    void OpenSequence(SequenceOf sequence, EToken kind, const Token& start, std::string value,
                      std::size_t length);
    [[nodiscard]] std::size_t SequenceEnd(std::string_view text, std::size_t offset) const;
    std::size_t ContinueSequence(std::string_view text, std::size_t offset, Token& token);
    void SendToken(std::string_view text, Token& token) const;

    SyntaxAnalyser* m_analyzer;
    TokenMapPtr m_tokenMap;
    SequenceOf m_sequenceOf = SequenceOf::None;
    // Closing delimiter of the q-literal being read (QQuotedString only): q'X...X' ends at X, or at the
    // matching bracket when X is one of [ { ( <. Text::q_closer_for is the single source of that rule.
    char m_qClose = '\0';
    // The string or comment being read: its length grows with each line until it is closed.
    Token m_sequenceToken;
};
