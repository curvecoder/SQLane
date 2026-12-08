#include "Text/PasswordClauseMasker.h"

#include <doctest/doctest.h>

#include <string>

using Text::MaskPasswordClauses;

TEST_CASE("MaskPasswordClauses_WhenIdentifiedByPlainPassword_ReplacesPassword")
{
    CHECK(MaskPasswordClauses("ALTER USER app IDENTIFIED BY Secret1;") ==
          "ALTER USER app IDENTIFIED BY <password>;");
}

TEST_CASE("MaskPasswordClauses_WhenPasswordIsQuoted_ReplacesQuotedPassword")
{
    CHECK(MaskPasswordClauses("ALTER USER app IDENTIFIED BY \"p w;d\" ACCOUNT UNLOCK") ==
          "ALTER USER app IDENTIFIED BY <password> ACCOUNT UNLOCK");
}

TEST_CASE("MaskPasswordClauses_WhenLowerCaseOverSeveralLines_KeepsLayout")
{
    CHECK(MaskPasswordClauses("create user a\n identified\n by  s3cr3t default tablespace users") ==
          "create user a\n identified\n by  <password> default tablespace users");
}

TEST_CASE("MaskPasswordClauses_WhenReplaceFollows_ReplacesBothPasswords")
{
    CHECK(MaskPasswordClauses("ALTER USER a IDENTIFIED BY new1 REPLACE old1") ==
          "ALTER USER a IDENTIFIED BY <password> REPLACE <password>");
}

TEST_CASE("MaskPasswordClauses_WhenValuesForm_ReplacesHash")
{
    CHECK(MaskPasswordClauses("CREATE USER a IDENTIFIED BY VALUES 'S:ABC;T:DEF'") ==
          "CREATE USER a IDENTIFIED BY VALUES <password>");
}

TEST_CASE("MaskPasswordClauses_WhenDatabaseLink_ReplacesPasswordOnly")
{
    CHECK(MaskPasswordClauses("CREATE DATABASE LINK l CONNECT TO u IDENTIFIED BY pw USING 'db'") ==
          "CREATE DATABASE LINK l CONNECT TO u IDENTIFIED BY <password> USING 'db'");
}

TEST_CASE("MaskPasswordClauses_WhenClauseIsInStringLiteral_LeavesStatement")
{
    const std::string sql = "SELECT 'it''s identified by x' FROM dual";

    CHECK(MaskPasswordClauses(sql) == sql);
}

TEST_CASE("MaskPasswordClauses_WhenNoPasswordClause_LeavesStatement")
{
    const std::string external = "CREATE USER ops$a IDENTIFIED EXTERNALLY";
    const std::string words = "SELECT unidentified by_col FROM t";

    CHECK(MaskPasswordClauses(external) == external);
    CHECK(MaskPasswordClauses(words) == words);
}

TEST_CASE("MaskPasswordClauses_WhenClauseEndsStatement_LeavesKeywords")
{
    CHECK(MaskPasswordClauses("ALTER USER a IDENTIFIED BY") == "ALTER USER a IDENTIFIED BY");
}

TEST_CASE("MaskPasswordClauses_WhenSeveralStatements_MasksEach")
{
    CHECK(MaskPasswordClauses("ALTER USER a IDENTIFIED BY x;\nALTER USER b IDENTIFIED BY y;") ==
          "ALTER USER a IDENTIFIED BY <password>;\nALTER USER b IDENTIFIED BY <password>;");
}
