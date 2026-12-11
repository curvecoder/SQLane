#include "HealthCheck/Finding.h"
#include "HealthCheck/HealthReportWriter.h"
#include "HealthCheck/NameMasker.h"
#include "HealthCheck/Thresholds.h"

#include <doctest/doctest.h>

#include <sstream>
#include <string>
#include <vector>

using HealthCheck::CheckMode;
using HealthCheck::CheckResult;
using HealthCheck::CheckStatus;
using HealthCheck::Finding;
using HealthCheck::Measure;
using HealthCheck::NameMasker;
using HealthCheck::ReportContext;
using HealthCheck::Section;
using HealthCheck::Severity;
using HealthCheck::Thresholds;

namespace {

ReportContext Context()
{
    ReportContext context;
    context.database = "FREE";
    context.container = "FREEPDB1";
    context.version = "23.6.0.24.10";
    context.account = "SYSTEM";
    context.generatedAt = "2026-12-07 10:30";
    context.product = "SQLane 1.1.0";
    context.mode = CheckMode::Quick;
    return context;
}

CheckResult TablespaceUsage()
{
    CheckResult result;
    result.id = "tablespace-usage";
    result.title = "Tablespace usage";
    result.section = Section::Storage;
    result.findings.push_back(Finding{
        Severity::Critical, "Tablespace almost full", "97 % of 10 GB used", {"TABLESPACE", "", "USERS"}, ""});
    result.measures.push_back(Measure{"used_percent", {"TABLESPACE", "", "USERS"}, "97", "%"});
    return result;
}

CheckResult InvalidObjects()
{
    CheckResult result;
    result.id = "invalid-objects";
    result.title = "Invalid objects";
    result.section = Section::Objects;
    result.findings.push_back(Finding{Severity::Warning,
                                      "Invalid objects",
                                      "3 invalid objects",
                                      {"SCHEMA", "HR", ""},
                                      "EXEC DBMS_UTILITY.COMPILE_SCHEMA('{owner}', compile_all => FALSE);"});
    result.measures.push_back(Measure{"invalid_objects", {"SCHEMA", "HR", ""}, "3", "objects"});
    return result;
}

CheckResult AccountsNotRun()
{
    CheckResult result;
    result.id = "accounts";
    result.title = "Expired and locked accounts";
    result.section = Section::Security;
    result.status = CheckStatus::NotRun;
    result.notRunReason = "missing privilege (ORA-00942)";
    return result;
}

std::string Report(const ReportContext& context, const std::vector<CheckResult>& results,
                   bool anonymise = false)
{
    std::ostringstream out;
    NameMasker masker(anonymise);
    HealthCheck::WriteHealthReport(out, context, results, Thresholds{}, masker);
    return out.str();
}

std::string Measures(const std::vector<CheckResult>& results, bool anonymise = false)
{
    std::ostringstream out;
    NameMasker masker(anonymise);
    HealthCheck::WriteHealthMeasures(out, Context(), results, masker);
    return out.str();
}

} // namespace

TEST_CASE("WriteHealthReport_WhenChecksRanAndOneDidNot_WritesEverySectionInOrder")
{
    const std::string report = Report(Context(), {TablespaceUsage(), InvalidObjects(), AccountsNotRun()});

    CHECK(report == "# Health report: FREE (23.6.0.24.10, container FREEPDB1)\n"
                    "\n"
                    "Generated on 2026-12-07 10:30 by SQLane 1.1.0, account SYSTEM, quick mode.\n"
                    "\n"
                    "## Summary\n"
                    "\n"
                    "| Severity | Findings |\n"
                    "| --- | ---: |\n"
                    "| Critical | 1 |\n"
                    "| Warning | 1 |\n"
                    "| Information | 0 |\n"
                    "\n"
                    "Most severe findings:\n"
                    "\n"
                    "- **Critical**: Tablespace almost full (TABLESPACE USERS)\n"
                    "- **Warning**: Invalid objects (SCHEMA HR)\n"
                    "\n"
                    "1 check did not run: see \"Checks not run\".\n"
                    "\n"
                    "## Storage and space\n"
                    "\n"
                    "Checks: Tablespace usage.\n"
                    "\n"
                    "| Severity | Object | Finding | Detail |\n"
                    "| --- | --- | --- | --- |\n"
                    "| Critical | TABLESPACE USERS | Tablespace almost full | 97 % of 10 GB used |\n"
                    "\n"
                    "## Users and security\n"
                    "\n"
                    "No check ran in this section: see \"Checks not run\".\n"
                    "\n"
                    "## Sessions and activity (snapshot)\n"
                    "\n"
                    "No check in this version.\n"
                    "\n"
                    "## Objects and maintenance\n"
                    "\n"
                    "Checks: Invalid objects.\n"
                    "\n"
                    "| Severity | Object | Finding | Detail |\n"
                    "| --- | --- | --- | --- |\n"
                    "| Warning | SCHEMA HR | Invalid objects | 3 invalid objects |\n"
                    "\n"
                    "## Instance health\n"
                    "\n"
                    "No check in this version.\n"
                    "\n"
                    "## Checks not run\n"
                    "\n"
                    "| Check | Reason |\n"
                    "| --- | --- |\n"
                    "| Expired and locked accounts | missing privilege (ORA-00942) |\n"
                    "\n"
                    "## Thresholds\n"
                    "\n"
                    "| Threshold | Value |\n"
                    "| --- | ---: |\n"
                    "| Tablespace used, warning | 85 % |\n"
                    "| Tablespace used, critical | 95 % |\n"
                    "| Password expiry, warning | 14 days |\n"
                    "\n"
                    "## Appendix: proposed scripts (not run)\n"
                    "\n"
                    "Invalid objects (SCHEMA HR):\n"
                    "\n"
                    "```sql\n"
                    "EXEC DBMS_UTILITY.COMPILE_SCHEMA('HR', compile_all => FALSE);\n"
                    "```\n");
}

TEST_CASE("WriteHealthReport_WhenNoFindingAndEveryCheckRan_SaysSoInsteadOfLeavingSectionsEmpty")
{
    CheckResult clean = TablespaceUsage();
    clean.findings.clear();

    const std::string report = Report(Context(), {clean});

    CHECK(report.find("No finding in the checks that ran.\n") != std::string::npos);
    CHECK(report.find("Checks: Tablespace usage.\n\nNo finding.\n") != std::string::npos);
    CHECK(report.find("## Checks not run\n\nAll checks ran.\n") != std::string::npos);
    CHECK(report.find("## Appendix: proposed scripts (not run)\n\nNone.\n") != std::string::npos);
}

TEST_CASE("WriteHealthReport_WhenTheDatabaseIsNotAContainer_LeavesTheContainerOutOfTheTitle")
{
    ReportContext context = Context();
    context.container.clear();
    context.mode = CheckMode::Full;

    const std::string report = Report(context, {});

    CHECK(
        report.rfind("# Health report: FREE (23.6.0.24.10)\n\nGenerated on 2026-12-07 10:30 by SQLane 1.1.0, "
                     "account SYSTEM, full mode.\n",
                     0) == 0);
}

TEST_CASE("WriteHealthReport_WhenSeveralFindingsShareASection_ListsTheMostSevereFirst")
{
    CheckResult result = InvalidObjects();
    result.findings.insert(
        result.findings.begin(),
        Finding{Severity::Information, "Recompiled recently", "", {"SCHEMA", "SCOTT", ""}, ""});
    result.findings.push_back(
        Finding{Severity::Critical, "Broken body", "", {"PACKAGE BODY", "HR", "PKG"}, ""});

    const std::string report = Report(Context(), {result});

    const auto critical = report.find("| Critical | PACKAGE BODY HR.PKG |");
    const auto warning = report.find("| Warning | SCHEMA HR |");
    const auto information = report.find("| Information | SCHEMA SCOTT |");
    REQUIRE(critical != std::string::npos);
    CHECK(critical < warning);
    CHECK(warning < information);
}

TEST_CASE("WriteHealthReport_WhenThereAreMoreThanFiveFindings_SummarisesTheFiveMostSevere")
{
    CheckResult result = InvalidObjects();
    result.findings.clear();
    for (int index = 0; index < 6; ++index) {
        result.findings.push_back(
            Finding{Severity::Warning, "Finding " + std::to_string(index), "", {"SCHEMA", "HR", ""}, ""});
    }

    const std::string report = Report(Context(), {result});

    CHECK(report.find("- **Warning**: Finding 4 (SCHEMA HR)\n") != std::string::npos);
    CHECK(report.find("- **Warning**: Finding 5 (SCHEMA HR)\n") == std::string::npos);
}

TEST_CASE("WriteHealthReport_WhenACellHoldsAPipe_EscapesIt")
{
    CheckResult result = TablespaceUsage();
    result.findings.at(0).detail = "a|b";

    const std::string report = Report(Context(), {result});

    CHECK(report.find("| a\\|b |") != std::string::npos);
}

TEST_CASE("WriteHealthReport_WhenAnonymised_MasksUsersDatabasesAndTheOwnerInScripts")
{
    const std::string report = Report(Context(), {TablespaceUsage(), InvalidObjects()}, true);

    CHECK(report.rfind("# Health report: DATABASE_1 (23.6.0.24.10, container DATABASE_2)\n", 0) == 0);
    CHECK(report.find("account USER_1, quick mode.") != std::string::npos);
    CHECK(report.find("| Warning | SCHEMA USER_2 | Invalid objects |") != std::string::npos);
    CHECK(report.find("COMPILE_SCHEMA('USER_2'") != std::string::npos);
    CHECK(report.find("HR") == std::string::npos);
    CHECK(report.find("SYSTEM") == std::string::npos);
    CHECK(report.find("TABLESPACE USERS") != std::string::npos);
}

TEST_CASE("WriteHealthMeasures_WhenChecksRan_WritesTheContextAndEachMeasureAsANumber")
{
    const std::string json = Measures({TablespaceUsage(), AccountsNotRun()});

    CHECK(json.find("\"format\": \"sqlane-health-measures\"") != std::string::npos);
    CHECK(json.find("\"formatVersion\": 1") != std::string::npos);
    CHECK(json.find("\"database\": \"FREE\"") != std::string::npos);
    CHECK(json.find("\"generatedAt\": \"2026-12-07 10:30\"") != std::string::npos);
    CHECK(json.find("\"mode\": \"quick\"") != std::string::npos);
    CHECK(json.find("\"id\": \"tablespace-usage\"") != std::string::npos);
    CHECK(json.find("\"status\": \"done\"") != std::string::npos);
    CHECK(json.find("\"object\": \"USERS\"") != std::string::npos);
    CHECK(json.find("\"value\": 97") != std::string::npos);
    CHECK(json.find("\"unit\": \"%\"") != std::string::npos);
    CHECK(json.find("\"status\": \"not-run\"") != std::string::npos);
    CHECK(json.find("\"reason\": \"missing privilege (ORA-00942)\"") != std::string::npos);
}

TEST_CASE("WriteHealthMeasures_WhenAValueIsNotANumber_WritesItAsAString")
{
    CheckResult result = TablespaceUsage();
    result.measures.at(0).value = "n/a";

    const std::string json = Measures({result});

    CHECK(json.find("\"value\": \"n/a\"") != std::string::npos);
}

TEST_CASE("WriteHealthMeasures_WhenAnonymised_MasksTheOwnersAndTheDatabase")
{
    const std::string json = Measures({InvalidObjects()}, true);

    CHECK(json.find("\"database\": \"DATABASE_1\"") != std::string::npos);
    CHECK(json.find("\"owner\": \"USER_1\"") != std::string::npos);
    CHECK(json.find("HR") == std::string::npos);
}

TEST_CASE("ThresholdsProblem_WhenTheDefaultsAreUsed_ReturnsNothing")
{
    CHECK(HealthCheck::ThresholdsProblem(HealthCheck::Thresholds()).empty());
}

TEST_CASE("ThresholdsProblem_WhenTheCriticalLevelIsNotAboveTheWarningLevel_NamesBothLevels")
{
    HealthCheck::Thresholds thresholds;
    thresholds.tablespaceWarningPercent = 90;
    thresholds.tablespaceCriticalPercent = 90;

    CHECK(HealthCheck::ThresholdsProblem(thresholds) ==
          "The critical level of a tablespace (90%) must be above its warning level (90%).");
}

TEST_CASE("ThresholdsProblem_WhenALevelIsOutsideItsRange_NamesTheRange")
{
    HealthCheck::Thresholds thresholds;
    thresholds.tablespaceCriticalPercent = 120;

    CHECK(HealthCheck::ThresholdsProblem(thresholds) ==
          "The critical level of a tablespace must be between 2% and 100%, not 120%.");
}

TEST_CASE("ThresholdsProblem_WhenThePasswordWarningIsNotPositive_NamesTheRange")
{
    HealthCheck::Thresholds thresholds;
    thresholds.passwordExpiryWarningDays = 0;

    CHECK(HealthCheck::ThresholdsProblem(thresholds) ==
          "The warning before a password expires must be between 1 and 365 days, not 0.");
}

TEST_CASE("UsableThresholds_WhenTheThresholdsAreUsable_ReturnsThem")
{
    HealthCheck::Thresholds thresholds;
    thresholds.tablespaceWarningPercent = 70;
    thresholds.tablespaceCriticalPercent = 80;
    thresholds.passwordExpiryWarningDays = 30;

    const HealthCheck::Thresholds usable = HealthCheck::UsableThresholds(thresholds);

    CHECK(usable.tablespaceWarningPercent == 70);
    CHECK(usable.tablespaceCriticalPercent == 80);
    CHECK(usable.passwordExpiryWarningDays == 30);
}

TEST_CASE("UsableThresholds_WhenTheThresholdsAreUnusable_ReturnsTheDefaults")
{
    HealthCheck::Thresholds thresholds;
    thresholds.tablespaceWarningPercent = 96;
    thresholds.passwordExpiryWarningDays = 30;

    const HealthCheck::Thresholds usable = HealthCheck::UsableThresholds(thresholds);

    CHECK(usable.tablespaceWarningPercent == HealthCheck::Thresholds().tablespaceWarningPercent);
    CHECK(usable.passwordExpiryWarningDays == HealthCheck::Thresholds().passwordExpiryWarningDays);
}
