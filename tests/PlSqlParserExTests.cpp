#include "Common/PlSqlParser.h"
#include "Common/PlSqlParserEx.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace {

namespace ps = Common::PlsSql;

struct TokenName {
    ps::EToken token;
    const char* name;
};

const std::array<TokenName, 38> TokenNames{{
    {ps::etNONE, "NONE"},
    {ps::etUNKNOWN, "UNKNOWN"},
    {ps::etEOL, "EOL"},
    {ps::etEOF, "EOF"},
    {ps::etEOS, "EOS"},
    {ps::etCOMMENT, "COMMENT"},
    {ps::etQUOTED_STRING, "STRING"},
    {ps::etDOUBLE_QUOTED_STRING, "DQSTRING"},
    {ps::etSELECT, "SELECT"},
    {ps::etFROM, "FROM"},
    {ps::etSET, "SET"},
    {ps::etCOMMA, "COMMA"},
    {ps::etDOT, "DOT"},
    {ps::etSEMICOLON, "SEMICOLON"},
    {ps::etLEFT_ROUND_BRACKET, "LPAREN"},
    {ps::etRIGHT_ROUND_BRACKET, "RPAREN"},
    {ps::etEQUAL, "EQUAL"},
    {ps::etLESS, "LESS"},
    {ps::etGREATER, "GREATER"},
    {ps::etMINUS, "MINUS"},
    {ps::etSTAR, "STAR"},
    {ps::etSLASH, "SLASH"},
    {ps::etPERCENT_SIGN, "PERCENT"},
    {ps::etAT_SIGN, "AT_SIGN"},
    {ps::etCOLON, "COLON"},
    {ps::etGREATER_EQUAL, "GE"},
    {ps::etLESS_EQUAL, "LE"},
    {ps::etNOT_EQUAL, "NE"},
    {ps::etLABEL_BEGIN, "LABEL_BEGIN"},
    {ps::etLABEL_END, "LABEL_END"},
    {ps::etASSIGN, "ASSIGN"},
    {ps::etASSOC, "ASSOC"},
    {ps::etCONCAT_OP, "CONCAT"},
    {ps::etEXPONENT, "EXPONENT"},
    {ps::etRANGE, "RANGE"},
    {ps::etCOLUMN, "COLUMN"},
    {ps::etDEFINE, "DEFINE"},
    {ps::etCLEAR, "CLEAR"},
}};

std::string NameOf(ps::EToken token)
{
    // An index rather than the iterator: std::array iterators are pointers under GCC and classes under
    // MSVC, and no declaration of the iterator satisfies clang-tidy on both.
    const auto index = static_cast<std::size_t>(std::distance(
        TokenNames.begin(), std::find_if(TokenNames.begin(), TokenNames.end(),
                                         [token](const TokenName& entry) { return entry.token == token; })));
    return index == TokenNames.size() ? "?" : TokenNames.at(index).name;
}

// The tests only feed ASCII; a line break inside a value is shown escaped so that a rendering stays on
// one line.
std::string Narrow(const std::wstring& value)
{
    std::string text;
    for (const wchar_t ch : value) {
        if (ch == L'\n') {
            text += "\\n";
        } else {
            text += ch < 0x80 ? static_cast<char>(ch) : '?';
        }
    }
    return text;
}

// NAME@line:offset+length, then =value when the value is not empty and #reserved when it is not zero.
std::string Render(const ps::Token& token)
{
    std::string text = NameOf(token.token) + "@" + std::to_string(token.line) + ":" +
                       std::to_string(token.offset) + "+" + std::to_string(token.length);
    if (!token.value.empty()) {
        text += "=" + Narrow(token.value);
    }
    if (token.reserved != 0) {
        text += "#" + std::to_string(token.reserved);
    }
    return text;
}

class RecordingAnalyser final : public ps::SyntaxAnalyser {
public:
    void Clear() override { m_tokens.clear(); }
    void PutToken(const ps::Token& token) override { m_tokens.push_back(token); }
    [[nodiscard]] bool AtStatementStart() const override { return m_atStatementStart; }

    void SetAtStatementStart(bool atStatementStart) { m_atStatementStart = atStatementStart; }
    [[nodiscard]] const std::vector<ps::Token>& Tokens() const { return m_tokens; }

private:
    std::vector<ps::Token> m_tokens;
    bool m_atStatementStart = false;
};

ps::TokenMapPtr EditorTokens()
{
    auto map = std::make_shared<ps::TokenMap>();
    map->emplace(L"SELECT", ps::etSELECT);
    map->emplace(L"FROM", ps::etFROM);
    map->emplace(L"SET", ps::etSET);
    map->emplace(L"|", ps::etCONCAT_OP);
    return map;
}

ps::ReservedPtr ReservedWords()
{
    auto reserved = std::make_shared<ps::Reserved>();
    reserved->emplace(L"FROM", 2);
    return reserved;
}

// Feeds lines to a lexer, numbered from 0 on each call, and renders what its analyser received since the
// previous call, tokens separated by a blank.
class Lexer {
public:
    Lexer() : m_parser(&m_analyser, EditorTokens(), ReservedWords()) {}

    std::string Lines(const std::vector<std::wstring>& lines)
    {
        int line = 0;
        for (const std::wstring& text : lines) {
            CHECK(m_parser.PutLine(line, text.c_str(), static_cast<int>(text.size())));
            ++line;
        }
        return Received();
    }

    std::string Line(const std::wstring& text) { return Lines({text}); }

    std::string Eof(int line)
    {
        m_parser.PutEOF(line);
        return Received();
    }

    void AtStatementStart() { m_analyser.SetAtStatementStart(true); }
    void Clear() { m_parser.Clear(); }
    [[nodiscard]] ps::PlSqlParserEx::OpenLiteral OpenLiteral() const { return m_parser.GetOpenLiteral(); }

    // Kind of the first token of a line fed at a statement start.
    ps::EToken FirstKind(const std::wstring& text)
    {
        AtStatementStart();
        m_parser.PutLine(0, text.c_str(), static_cast<int>(text.size()));
        const ps::EToken kind = m_analyser.Tokens().front().token;
        m_analyser.Clear();
        return kind;
    }

private:
    std::string Received()
    {
        std::string text;
        for (const ps::Token& token : m_analyser.Tokens()) {
            text += (text.empty() ? "" : " ") + Render(token);
        }
        m_analyser.Clear();
        return text;
    }

    RecordingAnalyser m_analyser;
    ps::PlSqlParserEx m_parser;
};

struct SqlPlusCommand {
    const wchar_t* word;
    std::size_t minLength;
    ps::EToken kind;
};

const std::array<SqlPlusCommand, 19> SqlPlusCommands{{
    {L"ACCEPT", 3, ps::etACCEPT},     {L"APPEND", 6, ps::etAPPEND},     {L"ATTRIBUTE", 9, ps::etATTRIBUTE},
    {L"BREAK", 3, ps::etBREAK},       {L"CLEAR", 2, ps::etCLEAR},       {L"COLUMN", 3, ps::etCOLUMN},
    {L"COMPUTE", 4, ps::etCOMPUTE},   {L"CONNECT", 4, ps::etCONNECT},   {L"COPY", 4, ps::etCOPY},
    {L"DEFINE", 3, ps::etDEFINE},     {L"DESCRIBE", 4, ps::etDESCRIBE}, {L"DISCONNECT", 4, ps::etDISCONNECT},
    {L"HOST", 4, ps::etHOST},         {L"PRINT", 3, ps::etPRINT},       {L"RECOVER", 7, ps::etRECOVER},
    {L"RUN", 3, ps::etRUN},           {L"SHOW", 3, ps::etSHOW},         {L"START", 3, ps::etSTART},
    {L"VARIABLE", 3, ps::etVARIABLE},
}};

} // namespace

TEST_CASE("PutLine_WhenLineIsEmptyOrBlank_SendsOnlyTheEndOfLineAtItsLength")
{
    Lexer lexer;

    CHECK(lexer.Line(L"") == "EOL@0:0+0=\\n");
    CHECK(lexer.Line(L" \t ") == "EOL@0:3+0=\\n");
}

TEST_CASE("PutLine_WhenWordsAreInTheTokenMap_SendsTheirKindAndKeepsTheirSpelling")
{
    Lexer lexer;

    CHECK(lexer.Line(L"Select a#1$ from\tT") ==
          "SELECT@0:0+6=Select UNKNOWN@0:7+4=a#1$ FROM@0:12+4=from#2 UNKNOWN@0:17+1=T EOL@0:18+0=\\n");
}

TEST_CASE("PutLine_WhenOneCharacterDelimitersTouchWords_SendsEachWithItsDefaultKind")
{
    Lexer lexer;

    CHECK(lexer.Line(L"a,b.c;d(e)f=g<h>i") ==
          "UNKNOWN@0:0+1=a COMMA@0:1+1=, UNKNOWN@0:2+1=b DOT@0:3+1=. UNKNOWN@0:4+1=c SEMICOLON@0:5+1=; "
          "UNKNOWN@0:6+1=d LPAREN@0:7+1=( UNKNOWN@0:8+1=e RPAREN@0:9+1=) UNKNOWN@0:10+1=f EQUAL@0:11+1== "
          "UNKNOWN@0:12+1=g LESS@0:13+1=< UNKNOWN@0:14+1=h GREATER@0:15+1=> UNKNOWN@0:16+1=i EOL@0:17+0=\\n");
    CHECK(lexer.Line(L"a+b-c*d/e%f@g:h") ==
          "UNKNOWN@0:0+1=a UNKNOWN@0:1+1=+ UNKNOWN@0:2+1=b MINUS@0:3+1=- UNKNOWN@0:4+1=c STAR@0:5+1=* "
          "UNKNOWN@0:6+1=d SLASH@0:7+1=/ UNKNOWN@0:8+1=e PERCENT@0:9+1=% UNKNOWN@0:10+1=f AT_SIGN@0:11+1=@ "
          "UNKNOWN@0:12+1=g COLON@0:13+1=: UNKNOWN@0:14+1=h EOL@0:15+0=\\n");
    CHECK(lexer.Line(L"[]{}!?&^~\\") ==
          "UNKNOWN@0:0+1=[ UNKNOWN@0:1+1=] UNKNOWN@0:2+1={ UNKNOWN@0:3+1=} UNKNOWN@0:4+1=! UNKNOWN@0:5+1=? "
          "UNKNOWN@0:6+1=& UNKNOWN@0:7+1=^ UNKNOWN@0:8+1=~ UNKNOWN@0:9+1=\\ EOL@0:10+0=\\n");
}

TEST_CASE("PutLine_WhenADelimiterIsInTheTokenMap_SendsTheMappedKind")
{
    Lexer lexer;

    CHECK(lexer.Line(L"a|b") == "UNKNOWN@0:0+1=a CONCAT@0:1+1=| UNKNOWN@0:2+1=b EOL@0:3+0=\\n");
}

TEST_CASE("PutLine_WhenTwoCharacterOperatorsAppear_SendsEachAsOneToken")
{
    Lexer lexer;

    CHECK(lexer.Line(L">= >> <= <> << != ~= ^= := => || ** ..") ==
          "GE@0:0+2=>= LABEL_END@0:3+2=>> LE@0:6+2=<= NE@0:9+2=<> LABEL_BEGIN@0:12+2=<< NE@0:15+2=!= "
          "NE@0:18+2=~= NE@0:21+2=^= ASSIGN@0:24+2=:= ASSOC@0:27+2==> CONCAT@0:30+2=|| EXPONENT@0:33+2=** "
          "RANGE@0:36+2=.. EOL@0:38+0=\\n");
}

TEST_CASE("PutLine_WhenAnOperatorCharacterEndsTheLine_SendsItAlone")
{
    Lexer lexer;

    CHECK(lexer.Line(L"a>") == "UNKNOWN@0:0+1=a GREATER@0:1+1=> EOL@0:2+0=\\n");
}

TEST_CASE("PutLine_WhenASignFollowsAnOperator_SendsASignedNumber")
{
    Lexer lexer;

    CHECK(lexer.Line(L"x:=-1.5E-3") ==
          "UNKNOWN@0:0+1=x ASSIGN@0:1+2=:= UNKNOWN@0:3+7=-1.5E-3 EOL@0:10+0=\\n");
    CHECK(lexer.Line(L"f(+ 2,-3e4)") == "UNKNOWN@0:0+1=f LPAREN@0:1+1=( UNKNOWN@0:2+3=+2 COMMA@0:5+1=, "
                                        "UNKNOWN@0:6+4=-3e4 RPAREN@0:10+1=) EOL@0:11+0=\\n");
}

TEST_CASE("PutLine_WhenASignFollowsALetter_SendsASignedNumber")
{
    Lexer lexer;

    CHECK(lexer.Line(L"a - 1") == "UNKNOWN@0:0+1=a UNKNOWN@0:2+3=-1 EOL@0:5+0=\\n");
}

TEST_CASE("PutLine_WhenASignFollowsADigitOrAClosingBracket_SendsAnOperator")
{
    Lexer lexer;

    CHECK(lexer.Line(L"1 - 2") == "UNKNOWN@0:0+1=1 MINUS@0:2+1=- UNKNOWN@0:4+1=2 EOL@0:5+0=\\n");
    CHECK(lexer.Line(L")+2") == "RPAREN@0:0+1=) UNKNOWN@0:1+1=+ UNKNOWN@0:2+1=2 EOL@0:3+0=\\n");
}

TEST_CASE("PutLine_WhenASignIsNotFollowedByADigit_SendsAnOperator")
{
    Lexer lexer;

    CHECK(lexer.Line(L"=-x") == "EQUAL@0:0+1== MINUS@0:1+1=- UNKNOWN@0:2+1=x EOL@0:3+0=\\n");
}

TEST_CASE("PutLine_WhenAnExponentHasNoDigits_StopsTheNumberBeforeIt")
{
    Lexer lexer;

    CHECK(lexer.Line(L"=+1E") == "EQUAL@0:0+1== UNKNOWN@0:1+2=+1 UNKNOWN@0:3+1=E EOL@0:4+0=\\n");
    CHECK(lexer.Line(L"=+1.e+") ==
          "EQUAL@0:0+1== UNKNOWN@0:1+3=+1. UNKNOWN@0:4+1=e UNKNOWN@0:5+1=+ EOL@0:6+0=\\n");
}

TEST_CASE("PutLine_WhenTheFirstLineStartsWithASign_SendsASignedNumber")
{
    Lexer lexer;

    CHECK(lexer.Line(L"-1") == "UNKNOWN@0:0+2=-1 EOL@0:2+0=\\n");
}

TEST_CASE("PutLine_WhenALineStartsWithASign_JudgesItByThePreviousNonBlankLine")
{
    Lexer lexer;

    CHECK(lexer.Lines({L"select 2", L"+ 1"}) ==
          "SELECT@0:0+6=select UNKNOWN@0:7+1=2 EOL@0:8+0=\\n UNKNOWN@1:0+1=+ UNKNOWN@1:2+1=1 EOL@1:3+0=\\n");
    CHECK(lexer.Lines({L"a,  ", L" ", L"-1"}) ==
          "UNKNOWN@0:0+1=a COMMA@0:1+1=, EOL@0:4+0=\\n EOL@1:1+0=\\n UNKNOWN@2:0+2=-1 EOL@2:2+0=\\n");
}

TEST_CASE("Clear_AfterALine_ForgetsThePreviousLineForTheSignRule")
{
    Lexer lexer;
    lexer.Line(L"2");

    lexer.Clear();

    CHECK(lexer.Line(L"+1") == "UNKNOWN@0:0+2=+1 EOL@0:2+0=\\n");
}

TEST_CASE("PutLine_WhenAStringIsClosedOnItsLine_SendsItWithItsDoubledQuotes")
{
    Lexer lexer;

    CHECK(lexer.Line(L"x 'it''s' y") ==
          "UNKNOWN@0:0+1=x STRING@0:2+7='it''s' UNKNOWN@0:10+1=y EOL@0:11+0=\\n");
}

TEST_CASE("PutLine_WhenAStringSpansLines_SendsItOnceClosedThenScansTheRestOfTheLine")
{
    Lexer lexer;

    // The line that opens the string sends no end of line. The tokens after the string, and the end of
    // the line, carry offsets counted from the start of the line, like on any other line.
    CHECK(lexer.Lines({L"x := 'ab", L"", L"cd' y"}) ==
          "UNKNOWN@0:0+1=x ASSIGN@0:2+2=:= EOL@1:0+0=\\n STRING@0:5+8='ab\\n\\ncd' UNKNOWN@2:4+1=y "
          "EOL@2:5+0=\\n");
}

TEST_CASE("PutLine_WhenASlashFollowsAStringClosedOnItsLine_SendsAnOperator")
{
    Lexer lexer;

    // Not alone on its line: the closing of the string is before it.
    CHECK(lexer.Lines({L"'a", L"b' /"}) == "STRING@0:0+5='a\\nb' SLASH@1:3+1=/ EOL@1:4+0=\\n");
}

TEST_CASE("PutLine_WhenASignFollowsAStringClosedOnItsLine_SendsAnOperator")
{
    Lexer lexer;

    // Judged by the closing quote just before it, not by the end of the previous line.
    CHECK(lexer.Lines({L"x := 'a", L"b' - 1"}) ==
          "UNKNOWN@0:0+1=x ASSIGN@0:2+2=:= STRING@0:5+5='a\\nb' MINUS@1:3+1=- UNKNOWN@1:5+1=1 EOL@1:6+0=\\n");
}

TEST_CASE("PutLine_WhenAStringClosesAtTheEndOfALaterLine_SendsTheEndOfThatLine")
{
    Lexer lexer;

    CHECK(lexer.Lines({L"'a", L"b'"}) == "STRING@0:0+5='a\\nb' EOL@1:2+0=\\n");
}

TEST_CASE("PutLine_WhenADoubledQuoteContinuesAString_KeepsItInTheString")
{
    Lexer lexer;

    CHECK(lexer.Lines({L"'a", L"b''c'"}) == "STRING@0:0+8='a\\nb''c' EOL@1:5+0=\\n");
}

TEST_CASE("PutLine_WhenADoubledQuoteEndsAContinuationLine_KeepsTheStringOpen")
{
    Lexer lexer;

    CHECK(lexer.Lines({L"'a", L"b''", L"c'"}) == "EOL@1:3+0=\\n STRING@0:0+9='a\\nb''\\nc' EOL@2:2+0=\\n");
}

TEST_CASE("PutLine_WhenAStringStaysOpen_SendsTheEndOfEachLaterLine")
{
    Lexer lexer;

    CHECK(lexer.Lines({L"'a", L"b"}) == "EOL@1:1+0=\\n");
    CHECK(lexer.OpenLiteral() == ps::PlSqlParserEx::OpenLiteral::String);
}

TEST_CASE("PutLine_WhenAQLiteralFollowsABlankOrADelimiter_SendsItWhole")
{
    Lexer lexer;

    CHECK(lexer.Line(L"x q'[it's]' (nQ'{a}')") ==
          "UNKNOWN@0:0+1=x STRING@0:2+9=q'[it's]' LPAREN@0:12+1=( STRING@0:13+7=nQ'{a}' RPAREN@0:20+1=) "
          "EOL@0:21+0=\\n");
    CHECK(lexer.Line(L"Q'!a!'") == "STRING@0:0+6=Q'!a!' EOL@0:6+0=\\n");
}

TEST_CASE("PutLine_WhenAQFollowsALetter_SendsAWordAndAString")
{
    Lexer lexer;

    CHECK(lexer.Line(L"aq'[x]'") == "UNKNOWN@0:0+2=aq STRING@0:2+5='[x]' EOL@0:7+0=\\n");
}

TEST_CASE("PutLine_WhenTheQDelimiterIsABlank_SendsAWordAndAString")
{
    Lexer lexer;

    CHECK(lexer.Line(L"q' x'") == "UNKNOWN@0:0+1=q STRING@0:1+4=' x' EOL@0:5+0=\\n");
}

TEST_CASE("PutLine_WhenAQLiteralSpansLines_SendsItOnceClosed")
{
    Lexer lexer;

    CHECK(lexer.Lines({L"q'{a", L"", L"b}' c"}) ==
          "EOL@0:4+0=\\n EOL@1:0+0=\\n STRING@0:0+9=q'{a\\n\\nb}' UNKNOWN@2:4+1=c EOL@2:5+0=\\n");
    CHECK(lexer.Lines({L"q'<a", L"b>", L">'"}) ==
          "EOL@0:4+0=\\n EOL@1:2+0=\\n STRING@0:0+10=q'<a\\nb>\\n>' EOL@2:2+0=\\n");
}

TEST_CASE("PutLine_WhenAQLiteralStaysOpen_ReportsAnOpenString")
{
    Lexer lexer;

    lexer.Line(L"q'[a");

    CHECK(lexer.OpenLiteral() == ps::PlSqlParserEx::OpenLiteral::String);
}

TEST_CASE("PutLine_WhenADoubleQuotedNameIsClosed_SendsItWithItsQuotes")
{
    Lexer lexer;

    CHECK(lexer.Line(L"\"My Col\".x") ==
          "DQSTRING@0:0+8=\"My Col\" DOT@0:8+1=. UNKNOWN@0:9+1=x EOL@0:10+0=\\n");
}

TEST_CASE("PutLine_WhenADoubleQuotedNameIsNotClosed_DropsItAndLeavesNothingOpen")
{
    Lexer lexer;

    CHECK(lexer.Line(L"a \"bc") == "UNKNOWN@0:0+1=a EOL@0:5+0=\\n");
    CHECK(lexer.OpenLiteral() == ps::PlSqlParserEx::OpenLiteral::None);
}

TEST_CASE("PutLine_WhenALineCommentStarts_SendsTheRestOfTheLineAsAComment")
{
    Lexer lexer;

    CHECK(lexer.Line(L"a -- 'b' /*") == "UNKNOWN@0:0+1=a COMMENT@0:2+9=-- 'b' /* EOL@0:11+0=\\n");
}

TEST_CASE("PutLine_WhenABlockCommentIsClosedOnItsLine_SendsItAndScansOn")
{
    Lexer lexer;

    CHECK(lexer.Line(L"/* x */a") == "COMMENT@0:0+7=/* x */ UNKNOWN@0:7+1=a EOL@0:8+0=\\n");
}

TEST_CASE("PutLine_WhenASlashFollowsTheOpeningStar_ClosesTheComment")
{
    Lexer lexer;

    CHECK(lexer.Line(L"/*/ a") == "COMMENT@0:0+3=/*/ UNKNOWN@0:4+1=a EOL@0:5+0=\\n");
}

TEST_CASE("PutLine_WhenABlockCommentSpansLines_SendsItOnceClosed")
{
    Lexer lexer;

    CHECK(lexer.Lines({L"a /* x", L"y */ b"}) ==
          "UNKNOWN@0:0+1=a EOL@0:6+0=\\n COMMENT@0:2+9=/* x\\ny */ UNKNOWN@1:5+1=b EOL@1:6+0=\\n");
    CHECK(lexer.Lines({L"/*", L"*/"}) == "EOL@0:2+0=\\n COMMENT@0:0+5=/*\\n*/ EOL@1:2+0=\\n");
}

TEST_CASE("PutLine_WhenTheClosingStarEndsThePreviousLine_KeepsTheCommentOpen")
{
    Lexer lexer;

    CHECK(lexer.Lines({L"/* a*", L"/ b"}) == "EOL@0:5+0=\\n EOL@1:3+0=\\n");
    CHECK(lexer.OpenLiteral() == ps::PlSqlParserEx::OpenLiteral::Comment);
}

TEST_CASE("PutLine_WhenASlashIsAloneOnItsLine_SendsTheEndOfStatement")
{
    Lexer lexer;

    CHECK(lexer.Line(L"  /\t") == "EOS@0:2+1=/ EOL@0:4+0=\\n");
    CHECK(lexer.Line(L"/ x") == "SLASH@0:0+1=/ UNKNOWN@0:2+1=x EOL@0:3+0=\\n");
}

TEST_CASE("GetOpenLiteral_WhenNothingIsOpen_ReturnsNone")
{
    Lexer lexer;

    CHECK(lexer.OpenLiteral() == ps::PlSqlParserEx::OpenLiteral::None);
    lexer.Line(L"'a' /* b */ q'[c]'");
    CHECK(lexer.OpenLiteral() == ps::PlSqlParserEx::OpenLiteral::None);
}

TEST_CASE("Clear_WhenAStringIsOpen_ScansTheNextLineAfresh")
{
    Lexer lexer;
    lexer.Line(L"'a");

    lexer.Clear();

    CHECK(lexer.OpenLiteral() == ps::PlSqlParserEx::OpenLiteral::None);
    CHECK(lexer.Line(L"b'") == "UNKNOWN@0:0+1=b");
}

TEST_CASE("PutEOF_Always_SendsTheEndOfFileAtTheGivenLine")
{
    Lexer lexer;

    CHECK(lexer.Eof(5) == "EOF@5:0+0");
}

TEST_CASE("PutLine_WhenAStatementStartsWithPromptOrRemark_SendsTheWholeLineAsAComment")
{
    const std::array<const wchar_t*, 8> words{L"pro", L"PROM", L"Promp", L"prompt",
                                              L"REM", L"rema", L"REMAR", L"remark"};
    for (const wchar_t* word : words) {
        Lexer lexer;
        lexer.AtStatementStart();
        const std::wstring text = std::wstring(L"  ") + word + L" a;b";

        CHECK(lexer.Line(text) == "COMMENT@0:2+" + std::to_string(text.size() - 2) + "=" +
                                      Narrow(text.substr(2)) + " EOL@0:" + std::to_string(text.size()) +
                                      "+0=\\n");
    }
}

TEST_CASE("PutLine_WhenPromptIsAloneOnTheLine_SendsItAsAComment")
{
    Lexer lexer;
    lexer.AtStatementStart();

    CHECK(lexer.Line(L"rem") == "COMMENT@0:0+3=rem EOL@0:3+0=\\n");
}

TEST_CASE("PutLine_WhenPromptIsNotAWholeCommandWord_SendsWords")
{
    Lexer lexer;
    lexer.AtStatementStart();

    CHECK(lexer.Line(L"pr x") == "UNKNOWN@0:0+2=pr UNKNOWN@0:3+1=x EOL@0:4+0=\\n");
    CHECK(lexer.Line(L"prompts x") == "UNKNOWN@0:0+7=prompts UNKNOWN@0:8+1=x EOL@0:9+0=\\n");
    CHECK(lexer.Line(L"prompt;") == "UNKNOWN@0:0+6=prompt SEMICOLON@0:6+1=; EOL@0:7+0=\\n");
}

TEST_CASE("PutLine_WhenNotAtAStatementStart_SendsPromptAndCommandWordsAsWords")
{
    Lexer lexer;

    CHECK(lexer.Line(L"prompt col") == "UNKNOWN@0:0+6=prompt UNKNOWN@0:7+3=col EOL@0:10+0=\\n");
}

TEST_CASE("PutLine_WhenAStatementStartsWithASqlPlusCommand_SendsTheCommandKind")
{
    for (const SqlPlusCommand& command : SqlPlusCommands) {
        const std::wstring word = command.word;
        Lexer lexer;
        CAPTURE(Narrow(word));

        // The full word, its shortest abbreviation, one letter less, one letter more.
        const std::vector<ps::EToken> kinds{
            lexer.FirstKind(word), lexer.FirstKind(word.substr(0, command.minLength) + L" x"),
            lexer.FirstKind(word.substr(0, command.minLength - 1)), lexer.FirstKind(word + L"S")};

        CHECK(kinds == std::vector<ps::EToken>{command.kind, command.kind, ps::etUNKNOWN, ps::etUNKNOWN});
    }
}

TEST_CASE("PutLine_WhenACommandWordIsNotFirst_SendsItAsAWord")
{
    Lexer lexer;
    lexer.AtStatementStart();

    CHECK(lexer.Line(L" Col clear") == "COLUMN@0:1+3=Col UNKNOWN@0:5+5=clear EOL@0:10+0=\\n");
}

TEST_CASE("PutLine_WhenSetIsFollowedByACommandWord_SendsTheCommandKindForItOnly")
{
    Lexer lexer;
    lexer.AtStatementStart();

    CHECK(lexer.Line(L"set define off") ==
          "SET@0:0+3=set DEFINE@0:4+6=define UNKNOWN@0:11+3=off EOL@0:14+0=\\n");
    CHECK(lexer.Line(L"SET x define") == "SET@0:0+3=SET UNKNOWN@0:4+1=x UNKNOWN@0:6+6=define EOL@0:12+0=\\n");
    CHECK(lexer.Line(L"set from") == "SET@0:0+3=set FROM@0:4+4=from#2 EOL@0:8+0=\\n");
}

TEST_CASE("PutLine_WhenSetIsNotAtAStatementStart_SendsTheNextWordAsAWord")
{
    Lexer lexer;

    CHECK(lexer.Line(L"set define") == "SET@0:0+3=set UNKNOWN@0:4+6=define EOL@0:10+0=\\n");
}

TEST_CASE("PutLine_WhenTheRestOfALineFollowsAClosedString_DoesNotLookForACommand")
{
    Lexer lexer;
    lexer.AtStatementStart();

    CHECK(lexer.Lines({L"'a", L"' prompt x"}) ==
          "STRING@0:0+4='a\\n' UNKNOWN@1:2+6=prompt UNKNOWN@1:9+1=x EOL@1:10+0=\\n");
}
