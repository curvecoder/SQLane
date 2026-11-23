#include "SQLWorksheet/PlsSqlParser.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

struct TokenName {
    EToken token;
    const char* name;
};

const std::array<TokenName, 16> TokenNames{{
    {EToken::etUNKNOWN, "UNKNOWN"},
    {EToken::etQUOTED_STRING, "STRING"},
    {EToken::etDOUBLE_QUOTED_STRING, "DQSTRING"},
    {EToken::etCOMMENT, "COMMENT"},
    {EToken::etEOL, "EOL"},
    {EToken::etEOF, "EOF"},
    {EToken::etEOS, "EOS"},
    {EToken::etSLASH, "SLASH"},
    {EToken::etMINUS, "MINUS"},
    {EToken::etSTAR, "STAR"},
    {EToken::etDOT, "DOT"},
    {EToken::etLEFT_ROUND_BRACKET, "LPAREN"},
    {EToken::etRIGHT_ROUND_BRACKET, "RPAREN"},
    {EToken::etSELECT, "SELECT"},
    {EToken::etFROM, "FROM"},
    {EToken::etNONE, "NONE"},
}};

std::string NameOf(EToken token)
{
    // An index rather than the iterator: std::array iterators are pointers under GCC and classes under
    // MSVC, and no declaration of the iterator satisfies clang-tidy on both.
    const auto index = static_cast<std::size_t>(std::distance(
        TokenNames.begin(), std::find_if(TokenNames.begin(), TokenNames.end(),
                                         [token](const TokenName& entry) { return entry.token == token; })));
    return index == TokenNames.size() ? "?" : TokenNames.at(index).name;
}

// The keywords and delimiters the worksheet's own token maps declare for comments and strings.
TokenMapPtr ScriptTokens()
{
    auto map = std::make_shared<TokenMap>();
    map->emplace("SELECT", EToken::etSELECT);
    map->emplace("FROM", EToken::etFROM);
    map->emplace("'", EToken::etQUOTE);
    map->emplace("\"", EToken::etDOUBLE_QUOTE);
    map->emplace("-", EToken::etMINUS);
    map->emplace("/", EToken::etSLASH);
    map->emplace("*", EToken::etSTAR);
    map->emplace(".", EToken::etDOT);
    map->emplace("(", EToken::etLEFT_ROUND_BRACKET);
    map->emplace(")", EToken::etRIGHT_ROUND_BRACKET);
    return map;
}

// Feeds lines to a lexer and renders what its analyser received, one token per word:
// NAME@line:offset+length, followed by =value when the value is not empty.
class Lexer {
public:
    Lexer() : Lexer(ScriptTokens()) {}
    explicit Lexer(TokenMapPtr tokenMap) : m_parser(&m_analyser, std::move(tokenMap)) {}

    std::string Lines(const std::vector<std::string>& lines)
    {
        int line = 0;
        for (const std::string& text : lines) {
            CHECK(m_parser.PutLine(line, text.c_str(), static_cast<int>(text.size())));
            ++line;
        }
        return Rendered();
    }

    std::string Line(const std::string& text) { return Lines({text}); }

    std::string Eof(int line)
    {
        m_parser.PutEOF(line);
        return Rendered();
    }

    [[nodiscard]] std::string Rendered() const
    {
        std::string rendered;
        for (const Token& token : m_analyser.GetTokens()) {
            rendered += (rendered.empty() ? "" : " ") + NameOf(token.token) + "@" +
                        std::to_string(token.line) + ":" + std::to_string(token.offset) + "+" +
                        std::to_string(token.length) + (token.value.empty() ? "" : "=" + token.value);
        }
        return rendered;
    }

    SimplePlsSqlParser& Parser() { return m_parser; }
    SimpleSyntaxAnalyser& Analyser() { return m_analyser; }

private:
    SimpleSyntaxAnalyser m_analyser;
    SimplePlsSqlParser m_parser;
};

} // namespace

TEST_CASE("PutLine_WhenLineIsEmptyOrBlank_SendsOnlyTheEndOfLineAtItsLength")
{
    Lexer lexer;

    CHECK(lexer.Lines({"", " \t "}) == "EOL@0:0+0 EOL@1:3+0");
}

TEST_CASE("PutLine_WhenWordsAreSeparatedByBlanks_SendsThemUpperCasedWithTheirKeyword")
{
    Lexer lexer;

    CHECK(lexer.Line("Select  x9_$#\tfrom") ==
          "SELECT@0:0+6=SELECT UNKNOWN@0:8+5=X9_$# FROM@0:14+4=FROM EOL@0:18+4=FROM");
}

TEST_CASE("PutLine_WhenDelimitersTouchWords_SendsEachDelimiterAsAOneCharacterToken")
{
    Lexer lexer;

    CHECK(lexer.Line("a.b(c)") == "UNKNOWN@0:0+1=A DOT@0:1+1=. UNKNOWN@0:2+1=B LPAREN@0:3+1=( "
                                  "UNKNOWN@0:4+1=C RPAREN@0:5+1=) EOL@0:6+1=)");
    CHECK(lexer.Analyser().GetTokens().size() == 7);
}

TEST_CASE("PutLine_WhenADelimiterIsNotInTheTokenMap_SendsItAsUnknown")
{
    Lexer lexer;

    CHECK(lexer.Line("a;b=c!") == "UNKNOWN@0:0+1=A UNKNOWN@0:1+1=; UNKNOWN@0:2+1=B UNKNOWN@0:3+1== "
                                  "UNKNOWN@0:4+1=C UNKNOWN@0:5+1=! EOL@0:6+1=!");
}

TEST_CASE("PutLine_WhenEveryDelimiterFollowsALetter_SplitsTheWordAtEachOfThem")
{
    Lexer lexer(std::make_shared<TokenMap>());

    const std::string rendered = lexer.Line("a\\b[c]d{e}f+g,h?i:j>k<l%m|n@o&p^q");

    CHECK(lexer.Analyser().GetTokens().size() == 34);
    CHECK(rendered.substr(0, 32) == "UNKNOWN@0:0+1=A UNKNOWN@0:1+1=\\ ");
}

TEST_CASE("PutLine_WhenAWordHoldsBytesAboveAscii_KeepsThemAndUpperCasesOnlyTheAsciiLetters")
{
    Lexer lexer;

    CHECK(lexer.Line("caf\xC3\xA9 \xC3\xA0"
                     "b") == "UNKNOWN@0:0+5=CAF\xC3\xA9 UNKNOWN@0:6+3=\xC3\xA0"
                             "B EOL@0:9+3=\xC3\xA0"
                             "B");
}

TEST_CASE("PutLine_WhenABlankIsNotADelimiter_SkipsItBeforeAWordButKeepsItInside")
{
    Lexer lexer;

    CHECK(lexer.Line("\va\fb\v") == "UNKNOWN@0:1+4=A\fB\v EOL@0:5+4=A\fB\v");
}

// Anomaly 26: the end of line is the last token of the line retyped, so it keeps that token's length and
// value. No caller reads them; the behaviour is kept as it is.
TEST_CASE("PutLine_WhenTheLineEndsOnAToken_SendsTheEndOfLineWithThatTokensLengthAndValue")
{
    Lexer lexer;

    CHECK(lexer.Lines({"from", "from "}) == "FROM@0:0+4=FROM EOL@0:4+4=FROM FROM@1:0+4=FROM EOL@1:5+0");
}

TEST_CASE("PutLine_WhenAStringIsOnOneLine_SendsItWithItsQuotes")
{
    Lexer lexer;

    CHECK(lexer.Line("x 'a b' \"Id\" y") ==
          "UNKNOWN@0:0+1=X STRING@0:2+5='a b' DQSTRING@0:8+4=\"Id\" UNKNOWN@0:13+1=Y EOL@0:14+1=Y");
}

TEST_CASE("PutLine_WhenAStringContainsDoubledQuotes_SendsTwoStrings")
{
    Lexer lexer;

    CHECK(lexer.Line("'it''s'") == "STRING@0:0+4='it' STRING@0:4+3='s' EOL@0:7+3='s'");
}

TEST_CASE("PutLine_WhenAStringSpansLines_SendsItOnceClosedFromItsFirstLineWithoutTheLineBreaks")
{
    Lexer lexer;

    CHECK(lexer.Lines({"x 'ab", "c", "d' y"}) ==
          "UNKNOWN@0:0+1=X EOL@0:5+0 EOL@1:1+0 STRING@0:2+6='abcd' UNKNOWN@2:3+1=Y EOL@2:4+1=Y");
    CHECK(lexer.Parser().IsEmpty());
}

TEST_CASE("PutLine_WhenAStringIsNotClosed_KeepsItOpenAndSendsNothingButTheEndOfLine")
{
    Lexer lexer;

    CHECK(lexer.Lines({"\"open", "still"}) == "EOL@0:5+0 EOL@1:5+0");
    CHECK_FALSE(lexer.Parser().IsEmpty());
}

TEST_CASE("PutLine_WhenTheQuoteIsNotInTheTokenMap_SendsItAsUnknownAndReadsTheTextAsWords")
{
    Lexer lexer(std::make_shared<TokenMap>());

    CHECK(lexer.Line("'ab'") == "UNKNOWN@0:0+1=' UNKNOWN@0:1+2=AB UNKNOWN@0:3+1=' EOL@0:4+1='");
}

TEST_CASE("PutLine_WhenALineCommentFollowsCode_SendsTheCommentWithoutValueToTheEndOfLine")
{
    Lexer lexer;

    CHECK(lexer.Line("a -- 'x' /") == "UNKNOWN@0:0+1=A COMMENT@0:2+8 EOL@0:10+8");
}

TEST_CASE("PutLine_WhenALineCommentHasNoText_SendsNoCommentToken")
{
    Lexer lexer;

    CHECK(lexer.Lines({"a --", "b"}) == "UNKNOWN@0:0+1=A EOL@0:4+1=- UNKNOWN@1:0+1=B EOL@1:1+1=B");
}

TEST_CASE("PutLine_WhenASingleMinusIsFollowedByText_SendsTheMinus")
{
    Lexer lexer;

    CHECK(lexer.Line("a-b") == "UNKNOWN@0:0+1=A MINUS@0:1+1=- UNKNOWN@0:2+1=B EOL@0:3+1=B");
}

TEST_CASE("PutLine_WhenABlockCommentIsOnOneLine_SendsItWithoutValue")
{
    Lexer lexer;

    CHECK(lexer.Line("a /* 'x' */ b") == "UNKNOWN@0:0+1=A COMMENT@0:2+9 UNKNOWN@0:12+1=B EOL@0:13+1=B");
}

TEST_CASE("PutLine_WhenABlockCommentSpansLines_SendsItOnceClosedFromItsFirstLine")
{
    Lexer lexer;

    CHECK(lexer.Lines({"/* a *", "/ b */ c"}) == "EOL@0:6+0 COMMENT@0:0+12 UNKNOWN@1:7+1=C EOL@1:8+1=C");
}

TEST_CASE("PutLine_WhenTheSlashOfTheOpeningAlsoClosesTheComment_EndsTheCommentThere")
{
    Lexer lexer;

    CHECK(lexer.Line("/*/ a") == "COMMENT@0:0+3 UNKNOWN@0:4+1=A EOL@0:5+1=A");
}

TEST_CASE("PutLine_WhenASlashIsAloneOnItsLine_SendsTheEndOfStatement")
{
    Lexer lexer;

    CHECK(lexer.Lines({"/", " \t/  "}) == "EOS@0:0+1=/ EOL@0:1+1=/ EOS@1:2+1=/ EOL@1:5+0");
}

TEST_CASE("PutLine_WhenASlashSharesItsLine_SendsTheSlash")
{
    Lexer lexer;

    CHECK(lexer.Line("a / b") == "UNKNOWN@0:0+1=A SLASH@0:2+1=/ UNKNOWN@0:4+1=B EOL@0:5+1=B");
}

TEST_CASE("PutLine_WhenTheSlashIsNotInTheTokenMap_SendsItAsUnknownEvenAlone")
{
    Lexer lexer(std::make_shared<TokenMap>());

    CHECK(lexer.Line("/") == "UNKNOWN@0:0+1=/ EOL@0:1+1=/");
}

TEST_CASE("PutLine_WhenAnAlternativeQuoteUsesABracket_EndsAtTheMatchingBracketAndQuote")
{
    Lexer square;
    Lexer others;

    CHECK(square.Line("q'[a;'b']' x") == "STRING@0:0+10=q'[a;'b']' UNKNOWN@0:11+1=X EOL@0:12+1=X");
    CHECK(others.Line("Q'{}' nq'(x)' NQ'<y>'") ==
          "STRING@0:0+5=Q'{}' STRING@0:6+7=nq'(x)' STRING@0:14+7=NQ'<y>' EOL@0:21+7=NQ'<y>'");
}

TEST_CASE("PutLine_WhenAnAlternativeQuoteUsesAnyOtherCharacter_EndsAtThatCharacterAndQuote")
{
    Lexer lexer;

    CHECK(lexer.Line("q'!it's -- /* !' x") == "STRING@0:0+16=q'!it's -- /* !' UNKNOWN@0:17+1=X EOL@0:18+1=X");
}

TEST_CASE("PutLine_WhenAnAlternativeQuoteSpansLines_SendsItOnceClosedFromItsFirstLine")
{
    Lexer lexer;

    CHECK(lexer.Lines({"q'[a]", "'b]' c"}) == "EOL@0:5+0 STRING@0:0+9=q'[a]'b]' UNKNOWN@1:5+1=C EOL@1:6+1=C");
}

TEST_CASE("PutLine_WhenTheQBelongsToALongerWord_ReadsTheWordThenAnOrdinaryString")
{
    Lexer lexer;

    CHECK(lexer.Line("myq'[x]'") == "UNKNOWN@0:0+3=MYQ STRING@0:3+5='[x]' EOL@0:8+5='[x]'");
}

TEST_CASE("PutLine_WhenTheQuoteAfterQIsFollowedByABlankOrAQuote_ReadsAnIdentifierThenAString")
{
    Lexer blank;
    Lexer quote;

    CHECK(blank.Line("q' x'") == "UNKNOWN@0:0+1=Q STRING@0:1+4=' x' EOL@0:5+4=' x'");
    CHECK(quote.Line("q'''") == "UNKNOWN@0:0+1=Q STRING@0:1+2='' EOL@0:4+1='");
}

TEST_CASE("PutLine_WhenTheLineEndsRightAfterQQuote_ReadsAnIdentifierThenOpensAString")
{
    Lexer lexer;

    CHECK(lexer.Line("q'") == "UNKNOWN@0:0+1=Q EOL@0:2+1='");
    CHECK_FALSE(lexer.Parser().IsEmpty());
}

TEST_CASE("PutLine_WhenTheTokenMapHasNoQuote_StillReadsAnAlternativeQuote")
{
    Lexer lexer(std::make_shared<TokenMap>());

    CHECK(lexer.Line("q'#;#'") == "STRING@0:0+6=q'#;#' EOL@0:6+6=q'#;#'");
}

TEST_CASE("PutEOF_Always_SendsTheEndOfFileAtTheStartOfTheLine")
{
    Lexer lexer;

    CHECK(lexer.Eof(7) == "EOF@7:0+0");
}

TEST_CASE("Clear_WhenAStringIsOpen_ForgetsItSoTheNextLineIsReadAsCode")
{
    Lexer lexer;
    lexer.Line("'open");

    lexer.Parser().Clear();

    CHECK(lexer.Parser().IsEmpty());
    CHECK(lexer.Line("b") == "EOL@0:5+0 UNKNOWN@0:0+1=B EOL@0:1+1=B");
}

TEST_CASE("Clear_WhenAnAlternativeQuoteIsOpen_ForgetsItsClosingCharacter")
{
    Lexer lexer;
    lexer.Line("q'[open");

    lexer.Parser().Clear();

    CHECK(lexer.Line("]' 'a'") == "EOL@0:7+0 UNKNOWN@0:0+1=] STRING@0:1+3=' ' UNKNOWN@0:4+1=A EOL@0:6+1='");
}

TEST_CASE("SetTokenMap_WhenCalled_ReadsTheNextWordsWithTheNewMap")
{
    Lexer lexer;
    const TokenMapPtr empty = std::make_shared<TokenMap>();

    lexer.Parser().SetTokenMap(empty);

    CHECK(lexer.Parser().GetTokenMapPtr().get() == empty.get());
    CHECK(lexer.Line("select") == "UNKNOWN@0:0+6=SELECT EOL@0:6+6=SELECT");
}

TEST_CASE("SetAnalyzer_WhenCalled_ClearsTheNewAnalyserAndSendsItTheNextTokens")
{
    Lexer lexer;
    SimpleSyntaxAnalyser other;
    other.PutToken(Token());

    lexer.Parser().SetAnalyzer(&other);
    lexer.Line("a");

    CHECK(lexer.Parser().GetAnalyzer() == &other);
    CHECK(other.GetTokens().size() == 2);
    CHECK(lexer.Rendered().empty());
}

TEST_CASE("Token_WhenDefaultConstructed_HasNoKindAndAnEmptySpan")
{
    Token token;

    CHECK(token.token == EToken::etNONE);
    CHECK(static_cast<EToken>(token) == EToken::etNONE);
    CHECK(token.begCol() == 0);
    CHECK(token.endCol() == 0);

    token.offset = 3;
    token.length = 4;
    CHECK(token.begCol() == 3);
    CHECK(token.endCol() == 7);
}
