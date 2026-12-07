#include "HealthCheck/ReportLocation.h"

#include <doctest/doctest.h>

using HealthCheck::ReportFolderName;

TEST_CASE("ReportFolderName_WhenTheNameIsAnOracleDatabaseName_KeepsIt")
{
    CHECK(ReportFolderName("FREEPDB1") == "FREEPDB1");
    CHECK(ReportFolderName("prod_db$2#") == "prod_db$2#");
}

TEST_CASE("ReportFolderName_WhenTheNameHasPathCharacters_ReplacesThemWithUnderscores")
{
    CHECK(ReportFolderName("../x") == "___x");
    CHECK(ReportFolderName("a\\b:c") == "a_b_c");
}

TEST_CASE("ReportFolderName_WhenTheNameIsEmpty_ReturnsUnknown")
{
    CHECK(ReportFolderName("") == "UNKNOWN");
}

TEST_CASE("ReportFolderName_WhenTheNameHasNonAsciiBytes_ReplacesEachByte")
{
    CHECK(ReportFolderName("B\xC3\xA9") == "B__");
}
