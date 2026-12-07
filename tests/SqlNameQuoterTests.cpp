#include "Text/SqlNameQuoter.h"

#include <doctest/doctest.h>

TEST_CASE("QuoteSqlName_WhenTheNameHasMixedCase_KeepsItBetweenDoubleQuotes")
{
    CHECK(Text::QuoteSqlName("Orders") == "\"Orders\"");
}

TEST_CASE("QualifySqlName_WhenGivenAnOwnerAndAName_JoinsThemQuoted")
{
    CHECK(Text::QualifySqlName("APP", "ORDERS") == "\"APP\".\"ORDERS\"");
}

TEST_CASE("QuoteSqlLiteral_WhenTheTextHasAQuote_DoublesIt")
{
    CHECK(Text::QuoteSqlLiteral("O'NEIL") == "'O''NEIL'");
    CHECK(Text::QuoteSqlLiteral("") == "''");
}
