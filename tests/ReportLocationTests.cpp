#include "HealthCheck/ReportLocation.h"

#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <vector>

using HealthCheck::FindLatestReport;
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

TEST_CASE("FindLatestReport_WhenSeveralReportsOfTheKind_ReturnsTheLatest")
{
    const std::vector<std::string> names{"space-20261207-101500.md", "space-20261208-093723.md",
                                         "space-20261206-235959.md"};

    CHECK(FindLatestReport(names, "space-20261208-120000", ".md") ==
          std::optional<std::string>("space-20261208-093723.md"));
}

TEST_CASE("FindLatestReport_WhenOtherKindsAndExtensions_IgnoresThem")
{
    const std::vector<std::string> names{"health-20261208-093723.md",
                                         "space-20261208-093723.json",
                                         "sessions-20261208-093723.sql",
                                         "spacey-20261208-093723.md",
                                         "space-2026120-0937230.md",
                                         "space-20261208-093723.md.bak",
                                         "notes.md"};

    CHECK_FALSE(FindLatestReport(names, "space-20261208-120000", ".md").has_value());
}

TEST_CASE("FindLatestReport_WhenOnlyTheNewReportExists_ReturnsNone")
{
    const std::vector<std::string> names{"blocking-20261208-120000.sql"};

    CHECK_FALSE(FindLatestReport(names, "blocking-20261208-120000", ".sql").has_value());
}

TEST_CASE("FindLatestReport_WhenNewStemHasNoTime_ReturnsNone")
{
    const std::vector<std::string> names{"space-20261208-093723.md"};

    CHECK_FALSE(FindLatestReport(names, "space", ".md").has_value());
    CHECK_FALSE(FindLatestReport(names, "space-2026x208-093723", ".md").has_value());
}

TEST_CASE("FindLatestReport_WhenPrefixHasDashes_MatchesTheWholePrefix")
{
    const std::vector<std::string> names{"fk-indexes-20261207-174041.sql", "indexes-20261208-093723.sql"};

    CHECK(FindLatestReport(names, "fk-indexes-20261208-120000", ".sql") ==
          std::optional<std::string>("fk-indexes-20261207-174041.sql"));
}
