#include "SQLWorksheet/BindVariableTypes.h"
#include "SQLWorksheet/CommandParser.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <exception>
#include <optional>
#include <string>
#include <vector>

namespace {

// The query the worksheet makes from DoExecuteSql when Oracle rejects a statement.
struct ErrorQuery {
    int error = 0;
    std::string text;
    int offset = 0;
};

// Stands in for the worksheet: each call CommandParser makes is written to a log, one entry per call,
// entries separated by " | ". The parser's state that is only valid during DoExecuteSql (lines, name of
// the program unit, position of an error) is read and logged there, as the worksheet does.
class Recorder final : public CommandPerformer {
public:
    void DoExecuteSql(CommandParser& parser, const std::string& sql,
                      const std::vector<std::string>& binds) override
    {
        Append("SQL[" + Lines(parser) + "]" + (parser.IsTextSubstituted() ? "(new) " : " ") + sql +
               Binds(binds));
        if (parser.MayHaveCompilationErrors()) {
            LogUnit(parser);
        }
        if (const std::optional<CommandParser::CodeName> compiled = parser.GetCompiledObject()) {
            Append("COMPILED " + compiled->owner + "." + compiled->name + " " + compiled->type);
        }
        if (m_errorQuery.has_value()) {
            LogErrorPosition(parser, *m_errorQuery);
        }
    }

    void DoMessage(CommandParser& /*parser*/, const std::string& msg) override { Append("MSG " + msg); }
    void DoNothing(CommandParser& /*parser*/) override { Append("NOTHING"); }

    bool InputValue(CommandParser& /*parser*/, const std::string& prompt, std::string& value) override
    {
        Append("INPUT " + prompt);
        if (m_answers.empty()) {
            return false;
        }
        value = m_answers.front();
        m_answers.erase(m_answers.begin());
        return true;
    }

    void GoTo(CommandParser& /*parser*/, int line) override { Append("GOTO " + std::to_string(line)); }
    void DoConnect(CommandParser& /*parser*/, const std::string& connectStr) override
    {
        Append("CONNECT " + connectStr);
    }
    void DoDisconnect(CommandParser& /*parser*/) override { Append("DISCONNECT"); }

    void AddBind(CommandParser& /*parser*/, const std::string& var, EBindVariableTypes type,
                 std::uint16_t size) override
    {
        Append("BIND " + var + " " + std::to_string(static_cast<int>(type)) + " " + std::to_string(size));
    }

    void PrintBind(CommandParser& /*parser*/, const std::string& var) override { Append("PRINT " + var); }

    void Append(const std::string& entry) { m_log += (m_log.empty() ? "" : " | ") + entry; }
    [[nodiscard]] const std::string& Log() const { return m_log; }

    void Answer(const std::string& value) { m_answers.push_back(value); }
    void QueryErrorPosition(const ErrorQuery& query) { m_errorQuery = query; }

private:
    static std::string Lines(const CommandParser& parser)
    {
        int first = 0;
        int last = 0;
        if (!parser.GetLastExecutedLines(first, last)) {
            return "-";
        }
        return std::to_string(first) + "-" + std::to_string(last);
    }

    static std::string Binds(const std::vector<std::string>& binds)
    {
        std::string text;
        for (const std::string& bind : binds) {
            text += (text.empty() ? " {" : ",") + bind;
        }
        return text.empty() ? text : text + "}";
    }

    void LogUnit(const CommandParser& parser)
    {
        const CommandParser::CodeName unit = parser.GetCodeName();
        Append("UNIT " + unit.owner + "." + unit.name + " " + unit.type + " @" +
               std::to_string(parser.GetErrorBaseLine()));
    }

    void LogErrorPosition(const CommandParser& parser, const ErrorQuery& query)
    {
        const CommandParser::TextPosition position =
            parser.GetSelectErrorPos(query.error, query.text.c_str(), query.offset);
        Append("POS " + std::to_string(position.line) + ":" + std::to_string(position.column));
    }

    std::string m_log;
    std::vector<std::string> m_answers;
    std::optional<ErrorQuery> m_errorQuery;
};

// A worksheet script run through CommandParser: the lines, then the end of the file. A
// CommandParserException ends the run with a THROW entry, another exception with an ERROR entry.
class Worksheet {
public:
    explicit Worksheet(bool substitution = false, bool ignoreCommentsAfterSemicolon = false)
        : m_parser(m_recorder, substitution, ignoreCommentsAfterSemicolon)
    {
    }

    std::string Run(const std::vector<std::string>& lines)
    {
        try {
            for (const std::string& text : lines) {
                m_parser.PutLine(text.c_str(), static_cast<int>(text.size()));
            }
            m_parser.PutEOF();
        } catch (const CommandParserException& e) {
            m_recorder.Append(std::string("THROW ") + e.what());
        } catch (const std::exception& e) {
            m_recorder.Append(std::string("ERROR ") + e.what());
        }
        return m_recorder.Log();
    }

    std::string Line(const std::string& text) { return Run({text}); }

    CommandParser& Parser() { return m_parser; }
    Recorder& Performer() { return m_recorder; }

private:
    Recorder m_recorder;
    CommandParser m_parser;
};

} // namespace

// Splitting SQL and PL/SQL

TEST_CASE("PutLine_WhenSqlEndsWithSemicolon_ExecutesItWithoutTheSemicolon")
{
    Worksheet sheet;
    CHECK(sheet.Line("select 1 from dual;") == "SQL[0-0] select 1 from dual");
}

TEST_CASE("PutLine_WhenSqlEndsWithSlashLine_ExecutesTheLinesBeforeTheSlash")
{
    Worksheet sheet;
    CHECK(sheet.Run({"select 1", "from dual", "/"}) == "SQL[0-2] select 1\nfrom dual");
}

TEST_CASE("PutLine_WhenTwoStatementsFollow_ExecutesEachWithItsLines")
{
    Worksheet sheet;
    CHECK(sheet.Run({"select 1 from dual;", "select 2 from dual;"}) ==
          "SQL[0-0] select 1 from dual | SQL[1-1] select 2 from dual");
}

TEST_CASE("PutLine_WhenBlankLinesAndCommentsPrecede_CountsTheStatementFromItsFirstLine")
{
    Worksheet sheet;
    CHECK(sheet.Run({"", "-- comment", "select 1 from dual;"}) == "SQL[2-2] select 1 from dual");
}

TEST_CASE("PutLine_WhenCommentIsOpenBeforeStatement_CountsTheStatementFromTheComment")
{
    Worksheet sheet;
    CHECK(sheet.Run({"/* a", "b */ select 1 from dual;"}) == "SQL[0-1] b */ select 1 from dual");
}

TEST_CASE("PutLine_WhenBlockEndsWithSlash_KeepsTheClosingSemicolon")
{
    Worksheet sheet;
    CHECK(sheet.Run({"begin", "  null;", "end;", "/"}) == "SQL[0-3] begin\n  null;\nend;");
}

TEST_CASE("PutEOF_WhenBlockHasNoSlash_ExecutesIt")
{
    Worksheet sheet;
    CHECK(sheet.Line("begin null; end;") == "SQL[0-0] begin null; end;");
}

TEST_CASE("PutEOF_WhenNothingIsPending_ExecutesNothing")
{
    Worksheet sheet;
    CHECK(sheet.Run({"", "-- comment"}).empty());
}

TEST_CASE("PutLine_WhenBlanksSurroundTheSemicolon_TrimsTheBlanksAfterIt")
{
    Worksheet sheet;
    CHECK(sheet.Line("select 1 from dual  ;  ") == "SQL[0-0] select 1 from dual  ");
}

TEST_CASE("PutLine_WhenSlashFollowsBlanksOnItsLine_RemovesTheSlashLine")
{
    Worksheet sheet;
    CHECK(sheet.Run({"begin", "  null;", "end;", "  /"}) == "SQL[0-3] begin\n  null;\nend;");
}

TEST_CASE("PutLine_WhenSqlHasBindVariables_PassesTheirNames")
{
    Worksheet sheet;
    CHECK(sheet.Line("select :a, :\"b\" from dual;") == "SQL[0-0] select :a, :\"b\" from dual {A,b}");
}

TEST_CASE("Start_WhenInPlSqlMode_ReadsCommandsAsSql")
{
    Worksheet sheet;
    sheet.Parser().Start(CommandParser::TextPosition{0, 0}, true);
    CHECK(sheet.Line("prompt x") == "SQL[0-0] prompt x");
}

TEST_CASE("Start_WhenBaseLineIsGiven_CountsLinesFromIt")
{
    Worksheet sheet;
    sheet.Parser().Start(CommandParser::TextPosition{10, 4});
    CHECK(sheet.Run({"select 1", "from dual;"}) == "SQL[10-11] select 1\nfrom dual");
}

TEST_CASE("GetBaseLine_AfterStatement_ReturnsTheNextLine")
{
    Worksheet sheet;
    sheet.Run({"select 1 from dual;", "select 2", "from dual;"});
    CHECK(sheet.Parser().GetBaseLine() == 3);
}

TEST_CASE("GetLastExecutedLines_BeforeAnyStatement_ReturnsFalse")
{
    Worksheet sheet;
    int first = 0;
    int last = 0;
    CHECK_FALSE(sheet.Parser().GetLastExecutedLines(first, last));
}

TEST_CASE("SetSqlOnly_WhenScriptCommandComes_Throws")
{
    Worksheet sheet;
    sheet.Parser().SetSqlOnly(true);
    CHECK(sheet.Line("prompt x") == "THROW Only SQL allowed in this mode!");
}

TEST_CASE("SetSqlOnly_WhenSqlComes_ExecutesIt")
{
    Worksheet sheet;
    sheet.Parser().SetSqlOnly(true);
    CHECK(sheet.Line("select 1 from dual;") == "SQL[0-0] select 1 from dual");
}

// Comment after the closing semicolon

TEST_CASE("PutLine_WhenCommentFollowsSemicolonAndOptionIsOn_WarnsAndCutsIt")
{
    Worksheet sheet(false, true);
    CHECK(sheet.Line("select 1 from dual; -- note") ==
          "MSG Warning: the rest of the last line after \";\" is ignored \"; -- note\" | SQL[0-0] select 1 "
          "from dual");
}

TEST_CASE("PutLine_WhenCommentTouchesSemicolonAndOptionIsOn_WarnsAndCutsIt")
{
    Worksheet sheet(false, true);
    CHECK(sheet.Line("select 1 from dual;--note") == "MSG Warning: the rest of the last line after \";\" is "
                                                     "ignored \";--note\" | SQL[0-0] select 1 from dual");
}

TEST_CASE("PutLine_WhenCommentFollowsSemicolonAndOptionIsOff_KeepsIt")
{
    Worksheet sheet;
    CHECK(sheet.Line("select 1 from dual; -- note") == "SQL[0-0] select 1 from dual; -- note");
}

TEST_CASE("PutLine_WhenTextOtherThanCommentFollowsSemicolon_KeepsIt")
{
    Worksheet sheet(false, true);
    CHECK(sheet.Line("select 1 from dual; x") == "SQL[0-0] select 1 from dual; x");
}

TEST_CASE("PutLine_WhenCommentComesAfterSecondSemicolon_CutsAtTheFirst")
{
    Worksheet sheet(false, true);
    CHECK(sheet.Line("select 1 from dual; x; -- y") ==
          "MSG Warning: the rest of the last line after \";\" is ignored \"; x; -- y\" | SQL[0-0] select 1 "
          "from dual");
}

TEST_CASE("PutLine_WhenCommentFollowsSemicolonOnLastLineOfMany_CutsIt")
{
    Worksheet sheet(false, true);
    CHECK(sheet.Run({"select 1", "from dual; -- note"}) ==
          "MSG Warning: the rest of the last line after \";\" is ignored \"; -- note\" | SQL[0-1] select "
          "1\nfrom dual");
}

TEST_CASE("PutLine_WhenSlashEndsStatementAndOptionIsOn_ExecutesWithoutWarning")
{
    Worksheet sheet(false, true);
    CHECK(sheet.Run({"select 1 from dual", "/"}) == "SQL[0-1] select 1 from dual");
}

TEST_CASE("PutLine_WhenSemicolonEndsFirstOfManyLinesAndOptionIsOn_KeepsTheText")
{
    Worksheet sheet(false, true);
    CHECK(sheet.Run({"begin", "null; end; -- note"}) == "SQL[0-1] begin\nnull; end; -- note");
}

TEST_CASE("PutLine_WhenCommentFollowsBlockSemicolon_KeepsIt")
{
    Worksheet sheet(false, true);
    CHECK(sheet.Line("begin null; end; -- note") == "SQL[0-0] begin null; end; -- note");
}

// Substitution variables

TEST_CASE("PutLine_WhenSubstitutionVariableIsUnknown_AsksForItsValue")
{
    Worksheet sheet(true);
    sheet.Performer().Answer("42");
    CHECK(sheet.Line("select &sub_ask from dual;") ==
          "GOTO 0 | INPUT Enter value for \"SUB_ASK\": | SQL[0-0](new) select 42 from dual");
}

TEST_CASE("PutLine_WhenSubstitutionVariableIsUsedTwice_AsksTwice")
{
    Worksheet sheet(true);
    sheet.Performer().Answer("1");
    sheet.Performer().Answer("2");
    CHECK(sheet.Line("select &sub_twice, &sub_twice from dual;") ==
          "GOTO 0 | INPUT Enter value for \"SUB_TWICE\": | GOTO 0 | INPUT Enter value for \"SUB_TWICE\": | "
          "SQL[0-0](new) select 1, 2 from dual");
}

TEST_CASE("PutLine_WhenDoubleAmpersandIsUsed_KeepsTheValueForNextUses")
{
    Worksheet sheet(true);
    sheet.Performer().Answer("7");
    CHECK(sheet.Line("select &&sub_keep, &sub_keep from dual;") ==
          "GOTO 0 | INPUT Enter value for \"SUB_KEEP\": | SQL[0-0](new) select 7, 7 from dual");
}

TEST_CASE("PutLine_WhenDotEndsTheVariableName_DropsTheDot")
{
    Worksheet sheet(true);
    sheet.Performer().Answer("val");
    CHECK(sheet.Line("select '&sub_dot.x' from dual;") ==
          "GOTO 0 | INPUT Enter value for \"SUB_DOT\": | SQL[0-0](new) select 'valx' from dual");
}

TEST_CASE("PutLine_WhenAmpersandEndsTheLine_AsksForAnEmptyName")
{
    Worksheet sheet(true);
    sheet.Performer().Answer("z");
    CHECK(sheet.Run({"select 1 from dual -- &", ";"}) ==
          "GOTO 0 | INPUT Enter value for \"\": | SQL[0-1](new) select 1 from dual -- z\n");
}

TEST_CASE("PutLine_WhenUserCancelsTheInput_Throws")
{
    Worksheet sheet(true);
    CHECK(sheet.Line("select &sub_cancel from dual;") ==
          "GOTO 0 | INPUT Enter value for \"SUB_CANCEL\": | THROW SQLTools: user requested cancel of current "
          "operation");
}

TEST_CASE("PutLine_WhenSubstitutionIsOff_KeepsTheAmpersand")
{
    Worksheet sheet;
    CHECK(sheet.Line("select '&sub_off' from dual;") == "SQL[0-0] select '&sub_off' from dual");
}

TEST_CASE("SetSubstitution_WhenVariableIsSet_UsesItsValueWithoutAsking")
{
    Worksheet sheet(true);
    CommandParser::SetSubstitution("SUB_SET", "SCOTT");
    CHECK(sheet.Line("select '&sub_set' from dual;") == "SQL[0-0](new) select 'SCOTT' from dual");
}

TEST_CASE("PutLine_WhenSubstitutionHappensOnSecondLine_GoesToThatLine")
{
    Worksheet sheet(true);
    sheet.Performer().Answer("2");
    CHECK(sheet.Run({"select 1", ", &sub_line2 from dual;"}) ==
          "GOTO 1 | INPUT Enter value for \"SUB_LINE2\": | SQL[0-1](new) select 1\n, 2 from dual");
}

// PROMPT, REMARK, DESCRIBE and unsupported commands

TEST_CASE("PutLine_WhenPrompt_ShowsTheWholeLine")
{
    Worksheet sheet;
    CHECK(sheet.Line("prompt Hello world") == "MSG prompt Hello world");
}

TEST_CASE("PutLine_WhenRemark_ShowsTheWholeLine")
{
    Worksheet sheet;
    CHECK(sheet.Line("rem note") == "MSG rem note");
}

TEST_CASE("PutLine_WhenDescribe_ReportsItUnsupported")
{
    Worksheet sheet;
    CHECK(sheet.Line("desc emp") == "MSG DESC is unsupported. Skipped.");
}

TEST_CASE("PutLine_WhenSet_ReportsItUnsupported")
{
    Worksheet sheet;
    CHECK(sheet.Line("set serveroutput on") == "MSG SET is unsupported. Skipped.");
}

TEST_CASE("PutLine_WhenCommandFollowsStatement_RunsBoth")
{
    Worksheet sheet;
    CHECK(sheet.Run({"select 1 from dual;", "prompt done", "select 2 from dual;"}) ==
          "SQL[0-0] select 1 from dual | MSG prompt done | SQL[2-2] select 2 from dual");
}

TEST_CASE("PutLine_WhenCommandLineEndsInsideComment_StillRunsTheCommand")
{
    Worksheet sheet;
    CHECK(sheet.Line("prompt abc /* x") == "MSG prompt abc /* x");
}

// DEFINE and UNDEFINE

TEST_CASE("PutLine_WhenDefineAlone_SaysTheListIsNotImplemented")
{
    Worksheet sheet;
    CHECK(sheet.Line("define") == "MSG List of all DEFINEs is not implemented yet | NOTHING");
}

TEST_CASE("PutLine_WhenDefineSetsQuotedValue_StoresItWithoutQuotes")
{
    Worksheet sheet(true);
    CHECK(sheet.Run(
              {"define def_quoted = 'abc def'", "define def_quoted", "select '&def_quoted' from dual;"}) ==
          "MSG DEFINE DEF_QUOTED= \"abc def\" | NOTHING | MSG DEFINE DEF_QUOTED= \"abc def\" | NOTHING | "
          "SQL[2-2](new) select 'abc def' from dual");
}

TEST_CASE("PutLine_WhenDefineSetsDoubleQuotedValue_StoresItWithoutQuotes")
{
    Worksheet sheet;
    CHECK(sheet.Line("define def_dquoted = \"x y\"") == "MSG DEFINE DEF_DQUOTED= \"x y\" | NOTHING");
}

TEST_CASE("PutLine_WhenDefineSetsBareValue_StoresIt")
{
    Worksheet sheet;
    CHECK(sheet.Line("def def_bare = 10") == "MSG DEFINE DEF_BARE= \"10\" | NOTHING");
}

TEST_CASE("PutLine_WhenDefineNamesUnknownVariable_SaysItIsUndefined")
{
    Worksheet sheet;
    CHECK(sheet.Line("define def_unknown") == "MSG Symbol DEF_UNKNOWN is UNDEFINED | NOTHING");
}

TEST_CASE("PutLine_WhenDefineHasNoEqualSign_Throws")
{
    Worksheet sheet;
    CHECK(sheet.Line("define def_noeq abc") == "THROW DEFINE requires an equal sign (=)");
}

TEST_CASE("PutLine_WhenDefineHasNoValue_Throws")
{
    Worksheet sheet;
    CHECK(sheet.Line("define def_noval =") == "THROW DEFINE requires a value following equal sign");
}

TEST_CASE("PutLine_WhenUndefine_ForgetsTheVariable")
{
    Worksheet sheet;
    CHECK(sheet.Run({"define def_gone = 1", "undefine def_gone", "define def_gone"}) ==
          "MSG DEFINE DEF_GONE= \"1\" | NOTHING | MSG UNDEFINE DEF_GONE | NOTHING | "
          "MSG Symbol DEF_GONE is UNDEFINED | NOTHING");
}

TEST_CASE("PutLine_WhenUndefineAlone_DoesNothing")
{
    Worksheet sheet;
    CHECK(sheet.Line("undefine") == "NOTHING");
}

TEST_CASE("SetSkipDefineUndefine_WhenDefineAndUndefineCome_IgnoresThem")
{
    Worksheet sheet;
    sheet.Parser().SetSkipDefineUndefine();
    CHECK(sheet.Run({"define def_skip = 1", "undefine def_skip", "define def_skip"}).empty());
}

// EXECUTE

TEST_CASE("PutLine_WhenExecute_RunsTheCallInABlock")
{
    Worksheet sheet;
    CHECK(sheet.Line("exec dbms_output.put_line(:msg)") ==
          "SQL[0-0] begin\n     dbms_output.put_line(:msg);\nend; {MSG}");
}

TEST_CASE("PutLine_WhenExecuteEndsWithSemicolon_AddsNoOther")
{
    Worksheet sheet;
    CHECK(sheet.Line("execute null;") == "SQL[0-0] begin\n        null;\nend;");
}

TEST_CASE("GetSelectErrorPos_WhenErrorIsInExecute_SkipsTheGeneratedBeginLine")
{
    Worksheet sheet;
    sheet.Performer().QueryErrorPosition({900, "ORA-00900", 15});
    CHECK(sheet.Line("exec x") == "SQL[0-0] begin\n     x;\nend; | POS 1:1");
}

// CONNECT and DISCONNECT

TEST_CASE("PutLine_WhenConnectHasConnectString_PassesIt")
{
    Worksheet sheet;
    CHECK(sheet.Line("connect scott/tiger@db") == "CONNECT scott/tiger@db");
}

TEST_CASE("PutLine_WhenConnectIsAlone_AsksForTheDialog")
{
    Worksheet sheet;
    CHECK(sheet.Line("connect") == "CONNECT ");
}

TEST_CASE("PutLine_WhenConnectHasUserOnly_AsksForTheDialog")
{
    Worksheet sheet;
    CHECK(sheet.Line("conn scott") == "CONNECT ");
}

TEST_CASE("PutLine_WhenDisconnect_Disconnects")
{
    Worksheet sheet;
    CHECK(sheet.Line("disconnect") == "DISCONNECT");
}

// VARIABLE

TEST_CASE("PutLine_WhenVariableHasEachType_DeclaresIt")
{
    Worksheet sheet;
    CHECK(sheet.Run({"variable v_num number", "var v_vc varchar2(100)", "var v_ch char(10)",
                     "var v_bf binary_float", "var v_bd binary_double", "var v_clob clob", "var v_date date",
                     "var v_rc refcursor"}) ==
          "BIND V_NUM 3 65535 | BIND V_VC 1 100 | BIND V_CH 2 10 | BIND V_BF 4 65535 | BIND V_BD 5 65535 | "
          "BIND V_CLOB 6 65535 | BIND V_DATE 7 65535 | BIND V_RC 8 65535");
}

TEST_CASE("PutLine_WhenVariableHasNoType_DoesNothing")
{
    Worksheet sheet;
    CHECK(sheet.Run({"var", "var v_none"}) == "NOTHING | NOTHING");
}

TEST_CASE("PutLine_WhenVariableTypeIsUnknown_Throws")
{
    Worksheet sheet;
    CHECK(sheet.Line("var v_blob blob") == "THROW BLOB - Unrecognized type.");
}

TEST_CASE("PutLine_WhenVarchar2HasNoSize_Throws")
{
    Worksheet sheet;
    CHECK(sheet.Line("var v_nosize varchar2") == "THROW Size is required for \"VARCHAR2\"");
}

TEST_CASE("PutLine_WhenSizeIsZero_Throws")
{
    Worksheet sheet;
    CHECK(sheet.Line("var v_zero varchar2(0)") == "THROW Variable size must be non-zero number.");
}

TEST_CASE("PutLine_WhenVarchar2IsLongerThan4000_Throws")
{
    Worksheet sheet;
    CHECK(sheet.Line("var v_long varchar2(4001)") ==
          "THROW VARCHAR2 bind variable length cannot exceed 4000.");
}

TEST_CASE("PutLine_WhenCharIsLongerThan2000_Throws")
{
    Worksheet sheet;
    CHECK(sheet.Line("var v_long char(2001)") == "THROW CHAR bind variable length cannot exceed 2000.");
}

TEST_CASE("PutLine_WhenCharIs2000Long_DeclaresIt")
{
    Worksheet sheet;
    CHECK(sheet.Line("var v_max char(2000)") == "BIND V_MAX 2 2000");
}

TEST_CASE("PutLine_WhenSizeIsNotInParentheses_Throws")
{
    Worksheet sheet;
    CHECK(sheet.Line("var v_paren char 1 2 3") == "THROW Variable size must be in parentheses.");
}

// The size used to be refused only when both parentheses were wrong (&& instead of ||).
TEST_CASE("PutLine_WhenClosingParenthesisIsMissing_Throws")
{
    Worksheet sheet;
    CHECK(sheet.Line("var v_half char(5 x") == "THROW Variable size must be in parentheses.");
}

TEST_CASE("PutLine_WhenOpeningParenthesisIsMissing_Throws")
{
    Worksheet sheet;
    CHECK(sheet.Line("var v_half char x 5)") == "THROW Variable size must be in parentheses.");
}

TEST_CASE("PutLine_WhenVarchar2SizeIsMalformed_Throws")
{
    Worksheet sheet;
    CHECK(sheet.Line("var v_bad varchar2 100") == "THROW Invalid variable parameters : \"100\"");
}

TEST_CASE("PutLine_WhenNumberHasSize_Throws")
{
    Worksheet sheet;
    CHECK(sheet.Line("var v_numsize number(10)") == "THROW Unexpected variable parameters : \"(10)\"");
}

// PRINT

TEST_CASE("PutLine_WhenPrintIsAlone_PrintsAll")
{
    Worksheet sheet;
    CHECK(sheet.Line("print") == "PRINT ");
}

TEST_CASE("PutLine_WhenPrintNamesVariable_PrintsIt")
{
    Worksheet sheet;
    CHECK(sheet.Line("print v_out") == "PRINT V_OUT");
}

TEST_CASE("PutLine_WhenPrintHasTwoParameters_Throws")
{
    Worksheet sheet;
    CHECK(sheet.Line("print a b") == "THROW PRINT accepts only one parameter!");
}

// Program units and their compilation errors

TEST_CASE("GetCodeName_WhenProcedureHasOwner_ReturnsOwnerNameAndType")
{
    Worksheet sheet;
    CHECK(sheet.Run({"create or replace procedure scott.p1 is", "begin null; end;", "/"}) ==
          "SQL[0-2] create or replace procedure scott.p1 is\nbegin null; end; | UNIT SCOTT.P1 PROCEDURE @0");
}

TEST_CASE("GetCodeName_WhenNameIsQuoted_KeepsItsCase")
{
    Worksheet sheet;
    CHECK(sheet.Run({"create function \"Mixed\" return number is", "begin return 1; end;", "/"}) ==
          "SQL[0-2] create function \"Mixed\" return number is\nbegin return 1; end; | UNIT .Mixed FUNCTION "
          "@0");
}

TEST_CASE("GetErrorBaseLine_WhenTriggerBodyStartsLater_ReturnsTheBodyLine")
{
    Worksheet sheet;
    CHECK(sheet.Run({"select 1 from dual;", "create trigger t before insert on x", "for each row",
                     "begin null; end;", "/"}) == "SQL[0-0] select 1 from dual | SQL[1-4] create trigger t "
                                                  "before insert on x\nfor each row\nbegin null; end; | "
                                                  "UNIT .T TRIGGER @3");
}

TEST_CASE("GetCodeName_WhenNameIsEmptyQuotes_Throws")
{
    Worksheet sheet;
    CHECK(sheet.Line("create procedure \"\" is begin null; end;") ==
          "SQL[0-0] create procedure \"\" is begin null; end; | "
          "ERROR CommandParser::GetCodeName: cannot extract object name.");
}

TEST_CASE("GetCodeName_WhenOwnerIsEmptyQuotes_Throws")
{
    Worksheet sheet;
    CHECK(sheet.Line("create procedure \"\".p is begin null; end;") ==
          "SQL[0-0] create procedure \"\".p is begin null; end; | "
          "ERROR CommandParser::GetCodeName: cannot extract object owner.");
}

TEST_CASE("GetCodeName_WhenNoProgramUnitIsRead_ReturnsEmptyNames")
{
    Worksheet sheet;
    const CommandParser::CodeName unit = sheet.Parser().GetCodeName();
    CHECK(unit.owner + unit.name + unit.type == "");
}

TEST_CASE("GetCodeName_WhenAViewIsCreated_ReturnsItsNameAndType")
{
    Worksheet sheet;
    CHECK(sheet.Run({"create or replace force view v as", "select 1 x from dual;"}) ==
          "SQL[0-1] create or replace force view v as\nselect 1 x from dual | UNIT .V VIEW @0");
}

TEST_CASE("GetCompiledObject_WhenAlterPackageCompiles_ReturnsOwnerNameAndType")
{
    Worksheet sheet;
    CHECK(sheet.Line("alter package scott.payroll compile body;") ==
          "SQL[0-0] alter package scott.payroll compile body | COMPILED SCOTT.PAYROLL PACKAGE");
}

TEST_CASE("GetCompiledObject_WhenAlterViewHasNoOwner_ReturnsAnEmptyOwner")
{
    Worksheet sheet;
    CHECK(sheet.Line("alter view \"Mixed\" compile;") ==
          "SQL[0-0] alter view \"Mixed\" compile | COMPILED .Mixed VIEW");
}

TEST_CASE("GetCompiledObject_WhenAlterDoesNotCompile_ReturnsNothing")
{
    Worksheet sheet;
    CHECK(sheet.Line("alter view v read only;") == "SQL[0-0] alter view v read only");
}

TEST_CASE("MayHaveCompilationErrors_WhenSql_ReadsNoUnit")
{
    Worksheet sheet;
    CHECK(sheet.Line("create table t (n number);") == "SQL[0-0] create table t (n number)");
}

// Position of an error

TEST_CASE("GetSelectErrorPos_WhenOffsetIsOnSecondLine_CountsLinesAndColumns")
{
    Worksheet sheet;
    sheet.Performer().QueryErrorPosition({942, "ORA-00942", 12});
    CHECK(sheet.Run({"select 1", "from tab;"}) == "SQL[0-1] select 1\nfrom tab | POS 1:3");
}

TEST_CASE("GetSelectErrorPos_WhenOffsetIsOnFirstLine_AddsTheBaseColumn")
{
    Worksheet sheet;
    sheet.Parser().Start(CommandParser::TextPosition{5, 4});
    sheet.Performer().QueryErrorPosition({942, "ORA-00942", 3});
    CHECK(sheet.Line("select 1 from tab;") == "SQL[5-5] select 1 from tab | POS 5:7");
}

TEST_CASE("GetSelectErrorPos_WhenOffsetIsBeyondText_StopsBeforeTheLastCharacter")
{
    Worksheet sheet;
    sheet.Performer().QueryErrorPosition({942, "ORA-00942", 100});
    CHECK(sheet.Line("select x;") == "SQL[0-0] select x | POS 0:7");
}

TEST_CASE("GetSelectErrorPos_WhenJavaErrorGivesLineAndColumn_UsesThem")
{
    Worksheet sheet;
    sheet.Performer().QueryErrorPosition(
        {29536, "ORA-29536: badly formed source: Encountered \"x\" at line 17, column 25.", 0});
    CHECK(sheet.Line("select 1 from dual;") == "SQL[0-0] select 1 from dual | POS 17:24");
}

TEST_CASE("GetSelectErrorPos_WhenJavaErrorSpansLines_UsesItsLineAndColumn")
{
    Worksheet sheet;
    sheet.Performer().QueryErrorPosition(
        {29536, "ORA-29536: badly formed source:\nEncountered \"x\" at line 3, column 1.", 0});
    CHECK(sheet.Line("select 1 from dual;") == "SQL[0-0] select 1 from dual | POS 3:0");
}

TEST_CASE("GetSelectErrorPos_WhenJavaErrorEndsWithColumnDigits_LeavesTheLastDigitOut")
{
    Worksheet sheet;
    sheet.Performer().QueryErrorPosition({29536, "ORA-29536: Encountered at line 17, column 25", 0});
    CHECK(sheet.Line("select 1 from dual;") == "SQL[0-0] select 1 from dual | POS 17:1");
}

TEST_CASE("GetSelectErrorPos_WhenJavaErrorHasTwoPositions_UsesTheLast")
{
    Worksheet sheet;
    sheet.Performer().QueryErrorPosition({29536, "ORA-29536: at line 1, column 2. at line 3, column 4.", 0});
    CHECK(sheet.Line("select 1 from dual;") == "SQL[0-0] select 1 from dual | POS 3:3");
}

TEST_CASE("GetSelectErrorPos_WhenJavaErrorHasNoPosition_UsesTheOffset")
{
    Worksheet sheet;
    sheet.Performer().QueryErrorPosition({29536, "ORA-29536: badly formed source", 2});
    CHECK(sheet.Line("select 1 from dual;") == "SQL[0-0] select 1 from dual | POS 0:2");
}

TEST_CASE("GetSelectErrorPos_WhenUnexpectedEndGivesLine_UsesTheLineBefore")
{
    Worksheet sheet;
    sheet.Performer().QueryErrorPosition(
        {921, "ORA-00921: unexpected end of SQL command\nORA-06512: at line 4", 0});
    CHECK(sheet.Line("select 1 from dual;") == "SQL[0-0] select 1 from dual | POS 3:0");
}

TEST_CASE("GetSelectErrorPos_WhenUnexpectedEndGivesNoLine_UsesTheOffset")
{
    Worksheet sheet;
    sheet.Performer().QueryErrorPosition({921, "ORA-00921: unexpected end of SQL command", 5});
    CHECK(sheet.Line("select 1 from dual;") == "SQL[0-0] select 1 from dual | POS 0:5");
}

TEST_CASE("GetSelectErrorPos_WhenUnexpectedEndGivesLineZero_KeepsLineZero")
{
    Worksheet sheet;
    sheet.Performer().QueryErrorPosition({921, "ORA-06512: at line 0", 0});
    CHECK(sheet.Line("select 1 from dual;") == "SQL[0-0] select 1 from dual | POS 0:0");
}
