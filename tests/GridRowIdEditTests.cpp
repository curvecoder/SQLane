#include "OpenGrid/GridRowIdEdit.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

namespace {

using Headers = std::vector<std::string>;

} // namespace

TEST_CASE("DetectRowIdColumn_WhenNoHeaderIsRowId_ReturnsNone")
{
    CHECK(OG2::DetectRowIdColumn(Headers{"EMPNO", "ENAME"}) == OG2::ercNone);
    CHECK(OG2::DetectRowIdColumn(Headers{}) == OG2::ercNone);
}

TEST_CASE("DetectRowIdColumn_WhenOneHeaderIsRowId_ReturnsItsIndex")
{
    CHECK(OG2::DetectRowIdColumn(Headers{"EMPNO", "ROWID"}) == 1);
    CHECK(OG2::DetectRowIdColumn(Headers{"rowid", "EMPNO"}) == 0);
}

TEST_CASE("DetectRowIdColumn_WhenRowIdIsQualifiedOrQuoted_ReturnsItsIndex")
{
    CHECK(OG2::DetectRowIdColumn(Headers{"EMPNO", "E.ROWID"}) == 1);
    CHECK(OG2::DetectRowIdColumn(Headers{"\"S\".\"T\".\"ROWID\"", "EMPNO"}) == 0);
}

TEST_CASE("DetectRowIdColumn_WhenDotIsInsideQuotes_DoesNotSplitTheName")
{
    CHECK(OG2::DetectRowIdColumn(Headers{"\"A.ROWID\""}) == OG2::ercNone);
}

TEST_CASE("DetectRowIdColumn_WhenTwoHeadersAreRowId_ReturnsAmbiguous")
{
    CHECK(OG2::DetectRowIdColumn(Headers{"ROWID", "E.ROWID"}) == OG2::ercAmbiguous);
}

TEST_CASE("ResolveSingleTable_WhenQueryReadsOneTable_ReturnsTheTable")
{
    CHECK(OG2::ResolveSingleTable("select rowid, e.* from emp e where deptno = 10") == "emp");
    CHECK(OG2::ResolveSingleTable("SELECT * FROM emp") == "emp");
    CHECK(OG2::ResolveSingleTable("SELECT * FROM emp;") == "emp");
    CHECK(OG2::ResolveSingleTable("SELECT * FROM emp ORDER BY 1") == "emp");
}

TEST_CASE("ResolveSingleTable_WhenTableIsQualifiedOrQuoted_ReturnsItVerbatim")
{
    CHECK(OG2::ResolveSingleTable("SELECT * FROM scott.emp") == "scott.emp");
    CHECK(OG2::ResolveSingleTable("SELECT * FROM \"My Schema\".\"Emp\" t") == "\"My Schema\".\"Emp\"");
    CHECK(OG2::ResolveSingleTable("SELECT * FROM \"A\"\"B\"") == "\"A\"\"B\"");
}

TEST_CASE("ResolveSingleTable_WhenAliasFollowsAs_ReturnsTheTable")
{
    CHECK(OG2::ResolveSingleTable("SELECT * FROM emp AS e") == "emp");
    CHECK(OG2::ResolveSingleTable("SELECT * FROM emp AS \"E\" WHERE 1 = 1") == "emp");
}

TEST_CASE("ResolveSingleTable_WhenAsHasNoAlias_ReturnsEmpty")
{
    CHECK(OG2::ResolveSingleTable("SELECT * FROM emp AS").empty());
    CHECK(OG2::ResolveSingleTable("SELECT * FROM emp AS (").empty());
}

TEST_CASE("ResolveSingleTable_WhenQueryReadsSeveralTables_ReturnsEmpty")
{
    CHECK(OG2::ResolveSingleTable("SELECT * FROM emp e, dept d").empty());
    CHECK(OG2::ResolveSingleTable("SELECT * FROM emp e JOIN dept d ON e.deptno = d.deptno").empty());
    CHECK(OG2::ResolveSingleTable("SELECT * FROM emp JOIN dept USING (deptno)").empty());
    CHECK(OG2::ResolveSingleTable("SELECT * FROM emp@remote").empty());
}

TEST_CASE("ResolveSingleTable_WhenQueryHasSetOperator_ReturnsEmpty")
{
    CHECK(OG2::ResolveSingleTable("SELECT * FROM emp UNION SELECT * FROM emp2").empty());
    CHECK(OG2::ResolveSingleTable("SELECT 1 MINUS SELECT 2 FROM dual").empty());
    CHECK(OG2::ResolveSingleTable("SELECT * FROM a INTERSECT SELECT * FROM b").empty());
}

TEST_CASE("ResolveSingleTable_WhenSetOperatorIsInsideParentheses_IgnoresIt")
{
    CHECK(OG2::ResolveSingleTable("SELECT (SELECT 1 FROM a UNION SELECT 2 FROM b) x FROM emp") == "emp");
}

TEST_CASE("ResolveSingleTable_WhenFromIsInsideParentheses_UsesTheOuterFrom")
{
    CHECK(OG2::ResolveSingleTable("SELECT EXTRACT(YEAR FROM hiredate) FROM emp") == "emp");
}

TEST_CASE("ResolveSingleTable_WhenFromReadsASubqueryOrALiteral_ReturnsEmpty")
{
    CHECK(OG2::ResolveSingleTable("SELECT * FROM (SELECT * FROM emp)").empty());
    CHECK(OG2::ResolveSingleTable("SELECT * FROM 'emp'").empty());
}

TEST_CASE("ResolveSingleTable_WhenQueryIsNotASelect_ReturnsEmpty")
{
    CHECK(OG2::ResolveSingleTable("").empty());
    CHECK(OG2::ResolveSingleTable("   ").empty());
    CHECK(OG2::ResolveSingleTable("UPDATE emp SET sal = 1").empty());
    CHECK(OG2::ResolveSingleTable("WITH q AS (SELECT 1 FROM dual) SELECT * FROM q").empty());
}

TEST_CASE("ResolveSingleTable_WhenFromIsMissingOrLast_ReturnsEmpty")
{
    CHECK(OG2::ResolveSingleTable("SELECT 1").empty());
    CHECK(OG2::ResolveSingleTable("SELECT * FROM").empty());
}

TEST_CASE("ResolveSingleTable_WhenParenthesesAreUnbalanced_ReturnsEmpty")
{
    CHECK(OG2::ResolveSingleTable("SELECT ) FROM emp").empty());
    CHECK(OG2::ResolveSingleTable("SELECT ( FROM emp").empty());
    CHECK(OG2::ResolveSingleTable("SELECT * FROM emp )").empty());
}

TEST_CASE("ResolveSingleTable_WhenCommentsSurroundTheQuery_SkipsThem")
{
    CHECK(OG2::ResolveSingleTable("SELECT /* hint */ * -- trailing\n FROM emp -- end") == "emp");
    CHECK(OG2::ResolveSingleTable("SELECT a - b FROM emp") == "emp");
    CHECK(OG2::ResolveSingleTable("SELECT a / b FROM emp") == "emp");
}

TEST_CASE("ResolveSingleTable_WhenCommentOrLiteralIsUnterminated_ReturnsEmpty")
{
    CHECK(OG2::ResolveSingleTable("SELECT * FROM emp /* open").empty());
    CHECK(OG2::ResolveSingleTable("SELECT 'open FROM emp").empty());
    CHECK(OG2::ResolveSingleTable("SELECT * FROM \"emp").empty());
}

TEST_CASE("ResolveSingleTable_WhenLiteralHoldsKeywordsOrEscapedQuotes_IgnoresItsContent")
{
    CHECK(OG2::ResolveSingleTable("SELECT 'it''s FROM dept UNION' FROM emp") == "emp");
}

TEST_CASE("IsUpdatableColumnName_WhenHeaderIsOneBareIdentifier_ReturnsTrue")
{
    CHECK(OG2::IsUpdatableColumnName("SALARY"));
    CHECK(OG2::IsUpdatableColumnName("COL$1#_X"));
    CHECK(OG2::IsUpdatableColumnName("PR\xC3\x89NOM"));
}

TEST_CASE("IsUpdatableColumnName_WhenHeaderIsAnExpressionOrQualified_ReturnsFalse")
{
    CHECK_FALSE(OG2::IsUpdatableColumnName(""));
    CHECK_FALSE(OG2::IsUpdatableColumnName("UPPER(ENAME)"));
    CHECK_FALSE(OG2::IsUpdatableColumnName("E.ENAME"));
    CHECK_FALSE(OG2::IsUpdatableColumnName("FIRST NAME"));
    CHECK_FALSE(OG2::IsUpdatableColumnName("1ST"));
}

TEST_CASE("IsUpdatableColumnName_WhenHeaderIsQuoted_AcceptsOnlyAPlainQuotedName")
{
    CHECK(OG2::IsUpdatableColumnName("\"First Name\""));
    CHECK_FALSE(OG2::IsUpdatableColumnName("\""));
    CHECK_FALSE(OG2::IsUpdatableColumnName("\"\""));
    CHECK_FALSE(OG2::IsUpdatableColumnName("\"open"));
    CHECK_FALSE(OG2::IsUpdatableColumnName("\"A\"\"B\""));
}

TEST_CASE("IsUpdatableColumnName_WhenHeaderIsRowId_ReturnsFalse")
{
    CHECK_FALSE(OG2::IsUpdatableColumnName("ROWID"));
    CHECK_FALSE(OG2::IsUpdatableColumnName("rowid"));
    CHECK_FALSE(OG2::IsUpdatableColumnName("\"ROWID\""));
}

TEST_CASE("BuildValueExpr_WhenBindOrFunctionIsEmpty_ReturnsTheBindUnchanged")
{
    CHECK(OG2::BuildValueExpr("", "TO_DATE", "YYYY").empty());
    CHECK(OG2::BuildValueExpr(":newval", "", "YYYY") == ":newval");
}

TEST_CASE("BuildValueExpr_WhenPictureIsEmpty_WrapsTheBindAlone")
{
    CHECK(OG2::BuildValueExpr(":newval", "TO_NUMBER", "") == "TO_NUMBER(:newval)");
}

TEST_CASE("BuildValueExpr_WhenPictureIsGiven_PassesItAsAQuotedLiteral")
{
    CHECK(OG2::BuildValueExpr(":newval", "TO_DATE", "YYYY-MM-DD") == "TO_DATE(:newval, 'YYYY-MM-DD')");
    CHECK(OG2::BuildValueExpr(":v", "TO_DATE", "DD \"d'\" MM") == "TO_DATE(:v, 'DD \"d''\" MM')");
}

TEST_CASE("BuildValueExpr_WhenNlsParameterIsGiven_AppendsItAsAQuotedLiteral")
{
    CHECK(OG2::BuildValueExpr(":v", "TO_NUMBER", "9G999D99", "NLS_NUMERIC_CHARACTERS=',.'") ==
          "TO_NUMBER(:v, '9G999D99', 'NLS_NUMERIC_CHARACTERS='',.''')");
}

TEST_CASE("BuildUpdateSql_WhenTableOrColumnIsEmpty_ReturnsEmpty")
{
    CHECK(OG2::BuildUpdateSql("", "SAL", false).empty());
    CHECK(OG2::BuildUpdateSql("emp", "", true).empty());
}

TEST_CASE("BuildUpdateSql_WhenNoValueExpression_BindsTheNewValueDirectly")
{
    CHECK(OG2::BuildUpdateSql("emp", "SAL", false) ==
          "UPDATE emp SET SAL = :newval WHERE ROWID = CHARTOROWID(:rid)");
}

TEST_CASE("BuildUpdateSql_WhenReturningRowId_AppendsTheReturningClause")
{
    CHECK(OG2::BuildUpdateSql("emp", "SAL", true, "TO_NUMBER(:newval)") ==
          "UPDATE emp SET SAL = TO_NUMBER(:newval) WHERE ROWID = CHARTOROWID(:rid)"
          " RETURNING ROWIDTOCHAR(ROWID) INTO :newrid");
}

TEST_CASE("BuildDeleteSql_WhenTableIsGiven_AddressesTheRowByRowId")
{
    CHECK(OG2::BuildDeleteSql("").empty());
    CHECK(OG2::BuildDeleteSql("scott.emp") == "DELETE FROM scott.emp WHERE ROWID = CHARTOROWID(:rid)");
}

TEST_CASE("BuildLockSql_WhenTableIsGiven_LocksTheRowWithoutWaiting")
{
    CHECK(OG2::BuildLockSql("").empty());
    CHECK(OG2::BuildLockSql("emp") ==
          "SELECT ROWID FROM emp WHERE ROWID = CHARTOROWID(:rid) FOR UPDATE NOWAIT");
}

TEST_CASE("BuildInsertSql_WhenTableOrColumnsAreMissing_ReturnsEmpty")
{
    CHECK(OG2::BuildInsertSql("", Headers{"A"}).empty());
    CHECK(OG2::BuildInsertSql("emp", Headers{}).empty());
    CHECK(OG2::BuildInsertSql("emp", Headers{"A", ""}).empty());
}

TEST_CASE("BuildInsertSql_WhenNoValueExpressions_NumbersTheBindsFromOne")
{
    CHECK(OG2::BuildInsertSql("emp", Headers{"A", "B"}) ==
          "INSERT INTO emp (A, B) VALUES (:v1, :v2) RETURNING ROWIDTOCHAR(ROWID) INTO :newrid");
}

TEST_CASE("BuildInsertSql_WhenSomeValueExpressionsAreGiven_UsesThemAndFallsBackToTheBind")
{
    CHECK(OG2::BuildInsertSql("emp", Headers{"A", "B", "C"}, Headers{"TO_DATE(:v1, 'YYYY')", ""}) ==
          "INSERT INTO emp (A, B, C) VALUES (TO_DATE(:v1, 'YYYY'), :v2, :v3)"
          " RETURNING ROWIDTOCHAR(ROWID) INTO :newrid");
}

TEST_CASE("SelectInsertColumns_WhenValuesAreStaged_KeepsOnlyFilledUpdatableColumns")
{
    const Headers headers{"ROWID", "ENAME", "UPPER(JOB)", "SAL", "COMM"};
    const Headers staged{"AAAB", "SMITH", "CLERK", "", "10"};
    const OG2::WritableColumnPolicy policy("SELECT ROWID, ENAME, UPPER(JOB), SAL, COMM FROM emp");

    CHECK(OG2::SelectInsertColumns(headers, 0, staged, policy) == std::vector<int>{1, 4});
}

TEST_CASE("SelectInsertColumns_WhenStagedRowIsShorterThanHeaders_StopsAtItsEnd")
{
    const Headers headers{"ENAME", "SAL", "COMM"};
    const Headers staged{"SMITH"};
    const OG2::WritableColumnPolicy policy("SELECT ENAME, SAL, COMM FROM emp");

    CHECK(OG2::SelectInsertColumns(headers, OG2::ercNone, staged, policy) == std::vector<int>{0});
    CHECK(OG2::SelectInsertColumns(headers, OG2::ercNone, Headers{}, policy).empty());
}

TEST_CASE("SelectInsertColumns_WhenAHeaderIsTheAliasOfAnotherColumn_LeavesItOut")
{
    const Headers headers{"ROWID", "SAL", "COMM"};
    const Headers staged{"AAAB", "10", "20"};
    const OG2::WritableColumnPolicy policy("SELECT ROWID, comm AS sal, comm FROM emp");

    CHECK(OG2::SelectInsertColumns(headers, 0, staged, policy) == std::vector<int>{2});
}

TEST_CASE("WritableColumnPolicy_WhenAnItemRenamesAColumn_RefusesTheAlias")
{
    const OG2::WritableColumnPolicy policy("SELECT ROWID, a AS b, b a FROM t");

    CHECK_FALSE(policy.Allows("B"));
    CHECK_FALSE(policy.Allows("A"));
}

TEST_CASE("WritableColumnPolicy_WhenAnExpressionHasAnAlias_RefusesTheAliasOnly")
{
    const OG2::WritableColumnPolicy policy("select rowid, upper(ename) up, e.*, sal + 1 \"Next\" from emp e");

    CHECK_FALSE(policy.Allows("UP"));
    CHECK_FALSE(policy.Allows("Next"));
    CHECK(policy.Allows("ENAME"));
    CHECK(policy.Allows("SAL"));
}

TEST_CASE("WritableColumnPolicy_WhenTheAliasRepeatsTheColumnName_AllowsIt")
{
    const OG2::WritableColumnPolicy policy(
        R"(SELECT ROWID, sal AS sal, e.ename ENAME, "Mixed" "Mixed" FROM scott.emp e)");

    CHECK(policy.Allows("SAL"));
    CHECK(policy.Allows("ENAME"));
    CHECK(policy.Allows("Mixed"));
}

TEST_CASE("WritableColumnPolicy_WhenTheAliasIsQuoted_ComparesItsExactCase")
{
    const OG2::WritableColumnPolicy policy(R"(SELECT ROWID, a "a", b "B" FROM t)");

    CHECK_FALSE(policy.Allows("a"));
    CHECK_FALSE(policy.Allows("\"a\""));
    CHECK(policy.Allows("B"));
}

TEST_CASE("WritableColumnPolicy_WhenTheItemHasNoAlias_KeepsTheHeaderRules")
{
    const OG2::WritableColumnPolicy policy(
        "SELECT DISTINCT ROWID, t.a, b, CASE WHEN c = 1 THEN 'x' END FROM t");

    CHECK(policy.Allows("A"));
    CHECK(policy.Allows("B"));
    CHECK_FALSE(policy.Allows("ROWID"));
    CHECK_FALSE(policy.Allows("T.A"));
}

TEST_CASE("WritableColumnPolicy_WhenTheQueryCannotBeRead_RefusesEveryHeader")
{
    CHECK_FALSE(OG2::WritableColumnPolicy("SELECT a 'open FROM t").Allows("A"));
    CHECK_FALSE(OG2::WritableColumnPolicy("SELECT a FROM t UNION SELECT b FROM u").Allows("A"));
    CHECK_FALSE(OG2::WritableColumnPolicy("DELETE FROM t").Allows("A"));
}

TEST_CASE("TablesWhoseRowIdsChange_WhenATableIsShrunk_ReturnsTheTable")
{
    CHECK(OG2::TablesWhoseRowIdsChange("ALTER TABLE \"APP\".\"ORDERS\" SHRINK SPACE CASCADE;") ==
          Headers{"\"APP\".\"ORDERS\""});
    CHECK(OG2::TablesWhoseRowIdsChange("alter table orders shrink space compact") == Headers{"orders"});
    CHECK(OG2::TablesWhoseRowIdsChange("ALTER TABLE orders MODIFY PARTITION p1 SHRINK SPACE") ==
          Headers{"orders"});
}

TEST_CASE("TablesWhoseRowIdsChange_WhenATableIsMoved_ReturnsTheTable")
{
    CHECK(OG2::TablesWhoseRowIdsChange("ALTER TABLE app.orders MOVE ONLINE") == Headers{"app.orders"});
    CHECK(OG2::TablesWhoseRowIdsChange("ALTER TABLE orders MOVE PARTITION p1 TABLESPACE users") ==
          Headers{"orders"});
}

TEST_CASE("TablesWhoseRowIdsChange_WhenTablesAreFlashedBack_ReturnsEachOfThem")
{
    CHECK(OG2::TablesWhoseRowIdsChange("FLASHBACK TABLE orders, app.lines TO SCN 12345") ==
          Headers{"orders", "app.lines"});
}

TEST_CASE("TablesWhoseRowIdsChange_WhenTheStatementKeepsTheRows_ReturnsNothing")
{
    CHECK(OG2::TablesWhoseRowIdsChange("ALTER TABLE orders ENABLE ROW MOVEMENT").empty());
    CHECK(OG2::TablesWhoseRowIdsChange("ALTER INDEX orders_pk SHRINK SPACE").empty());
    CHECK(OG2::TablesWhoseRowIdsChange("ALTER TABLE orders ADD (move NUMBER)").empty());
    CHECK(OG2::TablesWhoseRowIdsChange("UPDATE orders SET status = 'MOVE'").empty());
    CHECK(OG2::TablesWhoseRowIdsChange("-- ALTER TABLE orders MOVE\nSELECT 1 FROM dual").empty());
    CHECK(OG2::TablesWhoseRowIdsChange("ALTER TABLE 'orders MOVE").empty());
    CHECK(OG2::TablesWhoseRowIdsChange("").empty());
}

TEST_CASE("SameTableName_WhenBothNameTheSameTable_ReturnsTrue")
{
    CHECK(OG2::SameTableName("orders", "\"ORDERS\""));
    CHECK(OG2::SameTableName("app.orders", "\"APP\".\"ORDERS\""));
    CHECK(OG2::SameTableName("\"Mixed\"", "\"Mixed\""));
}

TEST_CASE("SameTableName_WhenOnlyOneNamesASchema_ComparesTheTableAlone")
{
    // Without the session's current schema the two cannot be told apart, and a grid left read-only
    // by mistake costs a re-run, where one left writable could update another row.
    CHECK(OG2::SameTableName("orders", "app.orders"));
    CHECK(OG2::SameTableName("\"APP\".\"ORDERS\"", "orders"));
}

TEST_CASE("SameTableName_WhenTheNamesDiffer_ReturnsFalse")
{
    CHECK_FALSE(OG2::SameTableName("orders", "lines"));
    CHECK_FALSE(OG2::SameTableName("app.orders", "hr.orders"));
    CHECK_FALSE(OG2::SameTableName("\"Mixed\"", "mixed"));
    CHECK_FALSE(OG2::SameTableName("", "orders"));
}
