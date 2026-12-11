#include "SQLWorksheet/PlSqlAnalyser.h"
#include "SQLWorksheet/PlsSqlParser.h"

#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <vector>

namespace {

// Feeds lines to the worksheet's lexer with the PL/SQL token map, as CommandParser does, and renders what
// the analyser made of them.
class Statement {
public:
    void Lines(const std::vector<std::string>& lines)
    {
        for (const std::string& text : lines) {
            m_parser.PutLine(m_line, text.c_str(), static_cast<int>(text.size()));
            ++m_line;
        }
    }

    void Eof() { m_parser.PutEOF(m_line); }

    // Type, then "done" once completed or "open" before, then "empty" when no token was kept.
    [[nodiscard]] std::string State() const
    {
        return std::string(m_analyser.GetSqlType()) + (m_analyser.IsCompleted() ? " done" : " open") +
               (m_analyser.IsEmpty() ? " empty" : "");
    }

    // OWNER.NAME, NAME alone, or - when no name was read.
    [[nodiscard]] std::string Name() const
    {
        const std::optional<ProgramUnitName> unit = m_analyser.GetProgramUnitName();
        if (!unit.has_value()) {
            return "-";
        }
        return unit->owner.token == EToken::etNONE ? unit->name.value
                                                   : unit->owner.value + "." + unit->name.value;
    }

    [[nodiscard]] std::string BaseToken() const { return m_analyser.GetCompilationErrorBaseToken().value; }

    [[nodiscard]] EToken EndToken() const { return m_analyser.GetEndOfStatementTocken().token; }

    [[nodiscard]] std::string BindVariables() const
    {
        std::string names;
        for (const Token& token : m_analyser.GetBindVarTokens()) {
            names += (names.empty() ? "" : " ") + token.value;
        }
        return names;
    }

    PlSqlAnalyser& Analyser() { return m_analyser; }

private:
    PlSqlAnalyser m_analyser;
    SimplePlsSqlParser m_parser{&m_analyser, PlSqlAnalyser::getTokenMap()};
    int m_line = 0;
};

EToken Keyword(const std::string& word)
{
    const TokenMapPtr map = PlSqlAnalyser::getTokenMap();
    return map->count(word) == 0 ? EToken::etNONE : map->at(word);
}

} // namespace

TEST_CASE("getTokenMap_WhenWordIsAKeyword_MapsOnlyTheFullWord")
{
    CHECK(Keyword("BEGIN") == EToken::etBEGIN);
    CHECK(Keyword("COMPOUND") == EToken::etCOMPOUND);
    CHECK(Keyword("BEGI") == EToken::etNONE);
    CHECK(Keyword("TABLE") == EToken::etNONE);
    CHECK(PlSqlAnalyser::getTokenMap()->size() == 61);
}

TEST_CASE("getTokenMap_WhenWordIsADelimiter_MapsTheCharacter")
{
    CHECK(Keyword(":") == EToken::etCOLON);
    CHECK(Keyword("=") == EToken::etEQUAL);
    CHECK(Keyword("<") == EToken::etLESS);
    CHECK(Keyword(".") == EToken::etDOT);
    CHECK(Keyword(",") == EToken::etNONE);
}

TEST_CASE("PutToken_WhenQueryEndsWithASemicolon_CompletesAsSqlWithoutKeepingAToken")
{
    Statement statement;

    statement.Lines({"select *", "  from dual;"});

    CHECK(statement.State() == "SQL done empty");
    CHECK(statement.EndToken() == EToken::etSEMICOLON);
    CHECK(statement.Name() == "-");
    CHECK_FALSE(statement.Analyser().mustHaveClosingSemicolon());
    CHECK_FALSE(statement.Analyser().mayHaveCompilationErrors());
}

TEST_CASE("PutToken_WhenSqlHasNoSemicolon_CompletesOnTheSlashButNotAtTheEndOfFile")
{
    Statement slash;
    Statement eof;

    slash.Lines({"select 1 from dual", "/"});
    eof.Lines({"select 1 from dual"});
    eof.Eof();

    CHECK(slash.State() == "SQL done empty");
    CHECK(slash.EndToken() == EToken::etEOS);
    CHECK(eof.State() == "SQL open empty");
}

TEST_CASE("PutToken_WhenStatementStartsLikeAProgramUnitButIsNot_KeepsTheMatchedPrefix")
{
    Statement table;
    Statement with;

    table.Lines({"create table t (x number);"});
    with.Lines({"with x as (select 1 from dual) select * from x;"});

    CHECK(table.State() == "SQL done");
    CHECK(table.BaseToken() == "CREATE");
    CHECK(with.State() == "SQL done");
    CHECK(with.BaseToken() == "WITH");
}

TEST_CASE("PutToken_WhenBlockStartsWithBegin_CompletesOnlyOnTheSlash")
{
    Statement statement;

    statement.Lines({"begin", "  null;", "end;"});
    const std::string beforeSlash = statement.State();
    statement.Lines({"/"});

    CHECK(beforeSlash == "BLOCK open");
    CHECK(statement.State() == "BLOCK done");
    CHECK(statement.EndToken() == EToken::etEOS);
    CHECK(statement.Name() == "NULL");
    CHECK(statement.Analyser().mustHaveClosingSemicolon());
    CHECK_FALSE(statement.Analyser().mayHaveCompilationErrors());
}

TEST_CASE("PutToken_WhenBlockStartsWithDeclareOrALabel_IsABlockCompletedAtTheEndOfFile")
{
    Statement declare;
    Statement label;

    declare.Lines({"declare x number; begin null; end;"});
    declare.Eof();
    label.Lines({"<<outer>> begin null; end;"});
    label.Eof();

    CHECK(declare.State() == "BLOCK done");
    CHECK(declare.EndToken() == EToken::etEOF);
    CHECK(label.State() == "BLOCK done");
    CHECK(label.Name() == "OUTER");
}

TEST_CASE("PutToken_WhenPackageBodyIsCreated_ReadsOwnerAndNameAndPointsErrorsAtPackage")
{
    Statement statement;

    statement.Lines({"create or replace package body scott.pkg is", "end;", "/"});

    CHECK(statement.State() == "PACKAGE BODY done");
    CHECK(statement.Name() == "SCOTT.PKG");
    CHECK(statement.BaseToken() == "PACKAGE");
    CHECK(statement.Analyser().mustHaveClosingSemicolon());
    CHECK(statement.Analyser().mayHaveCompilationErrors());
}

TEST_CASE("PutToken_WhenProgramUnitIsCreated_RecognizesEachType")
{
    Statement function;
    Statement procedure;
    Statement package;
    Statement type;
    Statement typeBody;

    function.Lines({"create function f return number is begin return 1; end;"});
    procedure.Lines({"create or replace procedure p as begin null; end;"});
    package.Lines({"create package pkg is end;"});
    type.Lines({"create or replace type t as object (x number);"});
    typeBody.Lines({"create type body t is end;"});

    CHECK(function.State() == "FUNCTION open");
    CHECK(function.Name() == "F");
    CHECK(function.BaseToken() == "FUNCTION");
    CHECK(procedure.State() == "PROCEDURE open");
    CHECK(procedure.BaseToken() == "PROCEDURE");
    CHECK(package.State() == "PACKAGE open");
    CHECK(type.State() == "TYPE open");
    CHECK(type.Name() == "T");
    CHECK(typeBody.State() == "TYPE BODY open");
    CHECK(typeBody.BaseToken() == "TYPE");
}

TEST_CASE("PutToken_WhenNameIsOnTheNextLine_ReadsTheName")
{
    Statement statement;

    statement.Lines({"create procedure", "  hr.p", "is begin null; end;"});

    CHECK(statement.State() == "PROCEDURE open");
    CHECK(statement.Name() == "HR.P");
}

// The end of line, an empty token since anomaly 26 was fixed, is not a word of the statement: neither the
// name after the dot of the owner nor a bind variable after a colon.
TEST_CASE("PutToken_WhenTheNameFollowsTheDotOfTheOwnerOnTheNextLine_ReadsTheName")
{
    Statement statement;

    statement.Lines({"create procedure hr.", "p is begin null; end;"});

    CHECK(statement.Name() == "HR.P");
}

TEST_CASE("PutToken_WhenAColonEndsTheLine_TakesTheBindVariableFromTheNextLine")
{
    Statement statement;

    statement.Lines({"update t set x = :", "new_x;"});

    CHECK(statement.BindVariables() == "NEW_X");
}

TEST_CASE("PutToken_WhenTriggerBodyStarts_PointsErrorsAtItsFirstKeyword")
{
    Statement begin;
    Statement declare;
    Statement compound;

    begin.Lines(
        {"create or replace trigger trg before insert on t for each row", "begin", "  null;", "end;", "/"});
    declare.Lines({"create trigger trg after delete on t declare x number; begin null; end;"});
    compound.Lines({"create trigger trg for insert on t compound trigger", "end;"});

    CHECK(begin.State() == "TRIGGER done");
    CHECK(begin.Name() == "TRG");
    CHECK(begin.BaseToken() == "BEGIN");
    CHECK(declare.BaseToken() == "DECLARE");
    CHECK(compound.BaseToken() == "COMPOUND");
}

TEST_CASE("PutToken_WhenJavaSourceIsCreated_NeedsNoSemicolonButMayHaveErrors")
{
    Statement source;
    Statement java;

    source.Lines(
        {"create or replace and compile java source named \"Hello\" as", "public class Hello {}", "/"});
    java.Lines({"create java class using bfile (dir, 'Hello.class')"});
    java.Eof();

    CHECK(source.State() == "JAVA SOURCE done");
    CHECK(source.Name() == "\"Hello\"");
    CHECK_FALSE(source.Analyser().mustHaveClosingSemicolon());
    CHECK(source.Analyser().mayHaveCompilationErrors());
    CHECK(java.State() == "JAVA done");
    CHECK(java.Name() == "CLASS");
}

TEST_CASE("PutToken_WhenQueryDeclaresAFunction_CompletesOnlyOnTheSlash")
{
    Statement statement;

    statement.Lines({"with function f return number is begin return 1; end;", "select f from dual;"});
    const std::string beforeSlash = statement.State();
    statement.Eof();
    const std::string atEof = statement.State();
    statement.Lines({"/"});

    CHECK(beforeSlash == "WITH_QUERY_12C open");
    CHECK(atEof == "WITH_QUERY_12C open");
    CHECK(statement.State() == "WITH_QUERY_12C done");
    CHECK_FALSE(statement.Analyser().mustHaveClosingSemicolon());
    CHECK_FALSE(statement.Analyser().mayHaveCompilationErrors());
}

TEST_CASE("PutToken_WhenStatementHasBindVariables_CollectsTheNameAfterEachColon")
{
    Statement update;
    Statement block;

    update.Lines({"update t set x = :new_x where id = :id;"});
    block.Lines({"begin :r := f(:p, 'a:b'); end;"});

    CHECK(update.BindVariables() == "NEW_X ID");
    CHECK(block.BindVariables() == "R P");
}

TEST_CASE("PutToken_WhenTokensFollowACompletedStatement_StillCollectsBindVariables")
{
    Statement statement;

    statement.Lines({"select 1 from dual; :x"});

    CHECK(statement.State() == "SQL done empty");
    CHECK(statement.BindVariables() == "X");
}

TEST_CASE("PutToken_WhenCommentsComeFirst_IgnoresThem")
{
    Statement statement;

    statement.Lines({"-- header", "/* note */ create /* x */ procedure p is begin null; end;"});

    CHECK(statement.State() == "PROCEDURE open");
    CHECK(statement.Name() == "P");
}

TEST_CASE("GetCompilationErrorBaseToken_WhenNoTokenWasKept_ReturnsAnEmptyToken")
{
    Statement statement;

    CHECK(statement.Analyser().GetCompilationErrorBaseToken().token == EToken::etNONE);
}

TEST_CASE("Clear_AfterAProgramUnit_ForgetsTypeNameTokensAndBindVariables")
{
    Statement statement;
    statement.Lines({"create package body hr.pkg is x := :v; end;", "/"});

    statement.Analyser().Clear();

    CHECK(statement.State() == "SQL open empty");
    CHECK(statement.Name() == "-");
    CHECK(statement.BindVariables().empty());
    CHECK(statement.BaseToken().empty());
}

TEST_CASE("Clear_AfterAColon_DoesNotTakeTheNextWordForABindVariable")
{
    Statement statement;
    Token colon;
    colon.token = EToken::etCOLON;
    colon.value = ":";
    statement.Analyser().PutToken(colon);

    statement.Analyser().Clear();
    statement.Lines({"select y from dual;"});

    CHECK(statement.BindVariables().empty());
}

// Views and ALTER ... COMPILE, whose errors the worksheet shows since 2026-12-11.

TEST_CASE("PutToken_WhenAForceViewIsCreated_RecognizesTheViewAndItsName")
{
    Statement statement;

    statement.Lines({"create or replace force view app.order_totals as", "select 1 x from dual;"});

    CHECK(statement.State() == "VIEW done");
    CHECK(statement.Name() == "APP.ORDER_TOTALS");
    CHECK(statement.BaseToken() == "VIEW");
    CHECK(statement.EndToken() == EToken::etSEMICOLON);
    CHECK(statement.Analyser().mayHaveCompilationErrors());
    CHECK_FALSE(statement.Analyser().mustHaveClosingSemicolon());
}

TEST_CASE("PutToken_WhenAViewHasEditionAndNoForceModifiers_SkipsThem")
{
    Statement statement;

    statement.Lines({"create or replace no force editionable editioning view v as select 1 x from dual;"});

    CHECK(statement.State() == "VIEW done");
    CHECK(statement.Name() == "V");
}

TEST_CASE("PutToken_WhenAnEditionablePackageIsCreated_RecognizesThePackage")
{
    Statement statement;

    statement.Lines({"create or replace editionable package p is", "end;", "/"});

    CHECK(statement.State() == "PACKAGE done");
    CHECK(statement.Name() == "P");
}

TEST_CASE("GetCompiledUnitType_WhenAlterViewCompiles_ReturnsView")
{
    Statement statement;

    statement.Lines({"alter view app.order_totals compile;"});

    CHECK(statement.State() == "ALTER done");
    CHECK(statement.Name() == "APP.ORDER_TOTALS");
    REQUIRE(statement.Analyser().GetCompiledUnitType() != nullptr);
    CHECK(std::string(statement.Analyser().GetCompiledUnitType()) == "VIEW");
    CHECK_FALSE(statement.Analyser().mayHaveCompilationErrors());
}

TEST_CASE("GetCompiledUnitType_WhenAlterPackageCompilesItsBody_ReturnsPackage")
{
    Statement statement;

    statement.Lines({"alter package payroll compile body;"});

    REQUIRE(statement.Analyser().GetCompiledUnitType() != nullptr);
    CHECK(std::string(statement.Analyser().GetCompiledUnitType()) == "PACKAGE");
}

TEST_CASE("GetCompiledUnitType_WhenAlterDoesNotCompile_ReturnsNull")
{
    Statement view;
    Statement table;

    view.Lines({"alter view v read only;"});
    table.Lines({"alter table t add (n number);"});

    CHECK(view.State() == "ALTER done");
    CHECK(view.Analyser().GetCompiledUnitType() == nullptr);
    CHECK(table.Analyser().GetCompiledUnitType() == nullptr);
}
