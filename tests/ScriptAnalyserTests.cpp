#include "SQLWorksheet/PlsSqlParser.h"
#include "SQLWorksheet/ScriptAnalyser.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

namespace {

// Feeds lines to the worksheet's lexer in script mode, as CommandParser does, and renders what the
// analyser made of them: its state, a colon, then the values of the tokens it kept.
class Script {
public:
    std::string Lines(const std::vector<std::string>& lines)
    {
        int line = 0;
        for (const std::string& text : lines) {
            m_parser.PutLine(line, text.c_str(), static_cast<int>(text.size()));
            ++line;
        }
        return Rendered();
    }

    std::string Line(const std::string& text) { return Lines({text}); }

    std::string Eof()
    {
        m_parser.PutEOF(0);
        return Rendered();
    }

    std::string Put(EToken kind, const std::string& value)
    {
        Token token;
        token.token = kind;
        token.value = value;
        m_analyser.PutToken(token);
        return Rendered();
    }

    [[nodiscard]] std::string Rendered() const { return StateName() + ":" + Values(m_analyser.GetTokens()); }

    [[nodiscard]] std::string BindVariables() const { return Values(m_analyser.GetBindVarTokens()); }

    [[nodiscard]] EToken FirstToken() const
    {
        return m_analyser.GetTokens().empty() ? EToken::etNONE : m_analyser.GetTokens().front().token;
    }

    ScriptAnalyser& Analyser() { return m_analyser; }

private:
    [[nodiscard]] std::string StateName() const
    {
        if (m_analyser.IsEmpty()) {
            return "EMPTY";
        }
        if (m_analyser.IsCompleted()) {
            return "COMPLETED";
        }
        return m_analyser.IsUnrecognized() ? "UNRECOGNIZED" : "RECOGNIZED";
    }

    static std::string Values(const std::vector<Token>& tokens)
    {
        std::string values;
        for (const Token& token : tokens) {
            values += (values.empty() ? "" : " ") + token.value;
        }
        return values;
    }

    ScriptAnalyser m_analyser;
    SimplePlsSqlParser m_parser{&m_analyser, ScriptAnalyser::getTokenMap()};
};

EToken Keyword(const std::string& word)
{
    const TokenMapPtr map = ScriptAnalyser::getTokenMap();
    return map->count(word) == 0 ? EToken::etNONE : map->at(word);
}

} // namespace

TEST_CASE("getTokenMap_WhenKeywordIsAbbreviated_MapsEachPrefixDownToItsMinimumLength")
{
    CHECK(Keyword("ACCEPT") == EToken::etACCEPT);
    CHECK(Keyword("ACCEP") == EToken::etACCEPT);
    CHECK(Keyword("ACC") == EToken::etACCEPT);
    CHECK(Keyword("AC") == EToken::etNONE);
    CHECK(Keyword("R") == EToken::etRUN);
    CHECK(Keyword("AUTORECOVER") == EToken::etNONE);
}

TEST_CASE("getTokenMap_WhenQuitOrExitIsWritten_MapsBothToExit")
{
    CHECK(Keyword("QUIT") == EToken::etEXIT);
    CHECK(Keyword("EXIT") == EToken::etEXIT);
    CHECK(Keyword("QUI") == EToken::etNONE);
}

TEST_CASE("getTokenMap_WhenTwoKeywordsShareAPrefix_KeepsTheKeywordDeclaredFirst")
{
    CHECK(Keyword("AP") == EToken::etAPPEND);
    CHECK(Keyword("APP") == EToken::etAPPEND);
    CHECK(Keyword("APPI") == EToken::etAPPINFO);
    CHECK(Keyword("TI") == EToken::etTIME);
    CHECK(Keyword("TIME") == EToken::etTIME);
    CHECK(Keyword("TIMI") == EToken::etTIMING);
    CHECK(Keyword("DESC") == EToken::etDESCRIBE);
}

TEST_CASE("getTokenMap_WhenKeywordIsADelimiter_MapsTheCharacter")
{
    CHECK(Keyword(";") == EToken::etSEMICOLON);
    CHECK(Keyword(":") == EToken::etCOLON);
    CHECK(Keyword("=") == EToken::etEQUAL);
    CHECK(Keyword("@") == EToken::etCOMMERCIAL_AT);
    CHECK(Keyword("(") == EToken::etLEFT_ROUND_BRACKET);
    CHECK(Keyword(".") == EToken::etNONE);
}

TEST_CASE("getTokenMap_WhenCalledTwice_ReturnsTwoMapsWithTheSameEntries")
{
    const TokenMapPtr first = ScriptAnalyser::getTokenMap();
    const TokenMapPtr second = ScriptAnalyser::getTokenMap();

    const bool distinctMaps = first != second;

    CHECK(distinctMaps);
    CHECK(*first == *second);
    CHECK(first->size() == 369);
}

TEST_CASE("PutToken_WhenOnlyBlankLinesAndCommentsArrive_StaysEmpty")
{
    Script script;

    CHECK(script.Lines({"", "  -- note", "/* block */"}) == "EMPTY:");
    CHECK(script.Eof() == "EMPTY:");
}

TEST_CASE("PutToken_WhenLineStartsWithACommand_CompletesAtTheEndOfTheLine")
{
    Script script;

    CHECK(script.Line("prompt Hello /* skipped */ world") == "COMPLETED:PROMPT HELLO WORLD");
    CHECK(script.FirstToken() == EToken::etPROMPT);
}

TEST_CASE("PutToken_WhenCommandIsAbbreviated_RecognizesTheCommand")
{
    Script script;

    CHECK(script.Line("desc emp") == "COMPLETED:DESC EMP");
    CHECK(script.FirstToken() == EToken::etDESCRIBE);
}

TEST_CASE("PutToken_WhenScriptIsCalledWithAnAtSign_RecognizesTheCall")
{
    Script script;

    CHECK(script.Line("@build.sql") == "COMPLETED:@ BUILD . SQL");
    CHECK(script.FirstToken() == EToken::etCOMMERCIAL_AT);
}

TEST_CASE("PutToken_WhenLineStartsWithAnSqlKeyword_IsUnrecognizedAndKeepsNoToken")
{
    Script script;

    CHECK(script.Line("select * from dual") == "UNRECOGNIZED:");
}

TEST_CASE("PutToken_WhenSetIsFollowedByAKnownParameter_KeepsTheWholeCommand")
{
    Script script;

    CHECK(script.Line("set serveroutput on size 100000") == "COMPLETED:SET SERVEROUTPUT ON SIZE 100000");
}

TEST_CASE("PutToken_WhenSetParameterIsAlsoACommand_KeepsTheWholeCommand")
{
    Script pause;
    Script timing;
    Script define;
    Script describe;

    CHECK(pause.Line("set pause on") == "COMPLETED:SET PAUSE ON");
    CHECK(timing.Line("set timi on") == "COMPLETED:SET TIMI ON");
    CHECK(define.Line("set def off") == "COMPLETED:SET DEF OFF");
    CHECK(describe.Line("set desc depth 2") == "COMPLETED:SET DESC DEPTH 2");
}

TEST_CASE("PutToken_WhenSetIsFollowedByAnythingElse_DropsItsTokensAndLeavesTheStatementToSql")
{
    Script transaction;
    Script prefix;

    CHECK(transaction.Line("set transaction read only") == "UNRECOGNIZED:");
    CHECK(prefix.Line("set app on") == "UNRECOGNIZED:");
}

TEST_CASE("PutToken_WhenSetIsAlone_CompletesWithOneToken")
{
    Script script;

    CHECK(script.Line("set") == "COMPLETED:SET");
}

TEST_CASE("PutToken_WhenACommandReachesTheEndOfFile_Completes")
{
    Script script;

    CHECK(script.Put(EToken::etPROMPT, "PROMPT") == "RECOGNIZED:PROMPT");
    CHECK(script.Put(EToken::etUNKNOWN, "A") == "RECOGNIZED:PROMPT A");
    CHECK(script.Put(EToken::etEOF, "") == "COMPLETED:PROMPT A");
}

TEST_CASE("PutToken_WhenCompleted_IgnoresTheNextTokens")
{
    Script script;

    CHECK(script.Lines({"prompt a", "b"}) == "COMPLETED:PROMPT A");
}

TEST_CASE("PutToken_WhenUnrecognized_IgnoresTheNextTokens")
{
    Script script;

    CHECK(script.Lines({"select 1", "prompt a"}) == "UNRECOGNIZED:");
}

TEST_CASE("PutToken_WhenExecuteHasBindVariables_CollectsTheNameAfterEachColon")
{
    Script script;

    CHECK(script.Line("exec :ret := pkg.f(:arg1, 'x:y')") ==
          "COMPLETED:EXEC : RET : = PKG . F ( : ARG1 , 'x:y' )");
    CHECK(script.BindVariables() == "RET ARG1");
}

TEST_CASE("PutToken_WhenExecuteHasAnAssignmentWithoutBindVariable_CollectsNothing")
{
    Script script;

    CHECK(script.Line("exec x := 1") == "COMPLETED:EXEC X : = 1");
    CHECK(script.BindVariables().empty());
}

TEST_CASE("PutToken_WhenAnotherCommandHasColons_CollectsNoBindVariable")
{
    Script script;

    CHECK(script.Line("prompt :x") == "COMPLETED:PROMPT : X");
    CHECK(script.BindVariables().empty());
}

TEST_CASE("Clear_AfterAStatement_ForgetsTheStateTheTokensAndTheBindVariables")
{
    Script script;
    script.Line("exec f(:a) :");

    script.Analyser().Clear();

    CHECK(script.Rendered() == "EMPTY:");
    CHECK(script.BindVariables().empty());
    CHECK(script.Line("exec y") == "COMPLETED:EXEC Y");
    CHECK(script.BindVariables().empty());
}
