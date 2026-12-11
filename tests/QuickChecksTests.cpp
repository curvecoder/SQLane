#include "FakeDictionarySession.h"
#include "HealthCheck/AccountStatusCheck.h"
#include "HealthCheck/CheckRunner.h"
#include "HealthCheck/DatabaseIdentity.h"
#include "HealthCheck/Finding.h"
#include "HealthCheck/HealthReportWriter.h"
#include "HealthCheck/InvalidObjectsCheck.h"
#include "HealthCheck/QuickChecks.h"
#include "HealthCheck/TablespaceUsageCheck.h"
#include "HealthCheck/Thresholds.h"
#include "HealthCheck/UnusableIndexesCheck.h"
#include "OCI8/ServerVersion.h"

#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

using HealthCheck::AccountStatusCheck;
using HealthCheck::CheckResult;
using HealthCheck::Finding;
using HealthCheck::InvalidObjectsCheck;
using HealthCheck::ReportContext;
using HealthCheck::Section;
using HealthCheck::Severity;
using HealthCheck::TablespaceUsageCheck;
using HealthCheck::Thresholds;
using HealthCheck::UnusableIndexesCheck;

namespace {

template <typename CheckType>
CheckResult Run(FakeDictionarySession& session, const Thresholds& thresholds = {})
{
    const CheckType check;
    CheckResult result;
    check.Run(session, thresholds, result);
    return result;
}

const Finding* FindingAbout(const CheckResult& result, const std::string& owner, const std::string& name)
{
    for (const Finding& finding : result.findings) {
        if (finding.object.owner == owner && finding.object.name == name) {
            return &finding;
        }
    }
    return nullptr;
}

} // namespace

// Tablespace usage: name, used share in tenths of a percent, used bytes, maximum bytes.

TEST_CASE("TablespaceUsageCheck_WhenUsageCrossesTheThresholds_ReportsWarningAndCritical")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(
        "dba_tablespace_usage_metrics",
        {{FakeValue("SYSAUX"), FakeValue("500"), FakeValue("536870912"), FakeValue("1073741824")},
         {FakeValue("USERS"), FakeValue("873"), FakeValue("937459712"), FakeValue("1073741824")},
         {FakeValue("DATA"), FakeValue("972"), FakeValue("10436770611"), FakeValue("10737418240")}});

    const CheckResult result = Run<TablespaceUsageCheck>(session);

    REQUIRE(result.findings.size() == 2);
    const Finding* users = FindingAbout(result, "", "USERS");
    const Finding* data = FindingAbout(result, "", "DATA");
    REQUIRE(users != nullptr);
    REQUIRE(data != nullptr);
    CHECK(users->severity == Severity::Warning);
    CHECK(users->object.kind == "TABLESPACE");
    CHECK(users->detail == "87.3 % of the maximum size used (894.0 MB of 1.0 GB)");
    CHECK(data->severity == Severity::Critical);
    CHECK(data->detail == "97.2 % of the maximum size used (9.7 GB of 10.0 GB)");
}

TEST_CASE("TablespaceUsageCheck_WhenRun_MeasuresEveryTablespace")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("dba_tablespace_usage_metrics", {{FakeValue("SYSAUX"), FakeValue("500"),
                                                      FakeValue("536870912"), FakeValue("1073741824")}});

    const CheckResult result = Run<TablespaceUsageCheck>(session);

    CHECK(result.findings.empty());
    REQUIRE(result.measures.size() == 3);
    CHECK(result.measures.at(0).name == "used_percent");
    CHECK(result.measures.at(0).value == "50.0");
    CHECK(result.measures.at(0).object.name == "SYSAUX");
    CHECK(result.measures.at(1).name == "used_bytes");
    CHECK(result.measures.at(1).value == "536870912");
    CHECK(result.measures.at(2).name == "max_bytes");
    CHECK(result.measures.at(2).value == "1073741824");
}

TEST_CASE("TablespaceUsageCheck_WhenThresholdsAreLowered_ReportsAgainstTheGivenThresholds")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("dba_tablespace_usage_metrics", {{FakeValue("SYSAUX"), FakeValue("500"),
                                                      FakeValue("536870912"), FakeValue("1073741824")}});
    Thresholds thresholds;
    thresholds.tablespaceWarningPercent = 40;
    thresholds.tablespaceCriticalPercent = 50;

    const CheckResult result = Run<TablespaceUsageCheck>(session, thresholds);

    REQUIRE(result.findings.size() == 1);
    CHECK(result.findings.at(0).severity == Severity::Critical);
}

TEST_CASE("TablespaceUsageCheck_WhenQueried_LeavesUndoAndTemporaryTablespacesOut")
{
    FakeDictionarySession session(OCI8::esvServer19X);

    static_cast<void>(Run<TablespaceUsageCheck>(session));

    REQUIRE(session.Queries().size() == 1);
    CHECK(session.Queries().at(0).sql.find("contents = 'PERMANENT'") != std::string::npos);
}

// Invalid objects: owner, object type, count.

TEST_CASE("InvalidObjectsCheck_WhenSchemasHoldInvalidObjects_ReportsOneFindingPerSchemaWithItsTypes")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("dba_objects", {{FakeValue("HR"), FakeValue("PACKAGE BODY"), FakeValue("3")},
                                    {FakeValue("HR"), FakeValue("VIEW"), FakeValue("2")},
                                    {FakeValue("SCOTT"), FakeValue("PROCEDURE"), FakeValue("1")}});

    const CheckResult result = Run<InvalidObjectsCheck>(session);

    REQUIRE(result.findings.size() == 2);
    const Finding* hr = FindingAbout(result, "HR", "");
    REQUIRE(hr != nullptr);
    CHECK(hr->severity == Severity::Warning);
    CHECK(hr->object.kind == "SCHEMA");
    CHECK(hr->title == "Invalid objects");
    CHECK(hr->detail == "5 invalid: 3 PACKAGE BODY, 2 VIEW");
    CHECK(hr->script == "EXEC DBMS_UTILITY.COMPILE_SCHEMA(schema => '{owner}', compile_all => FALSE);");
    const Finding* scott = FindingAbout(result, "SCOTT", "");
    REQUIRE(scott != nullptr);
    CHECK(scott->detail == "1 invalid: 1 PROCEDURE");
    REQUIRE(result.measures.size() == 2);
    CHECK(result.measures.at(0).value == "5");
}

TEST_CASE("InvalidObjectsCheck_WhenTheServerKnowsOracleMaintainedUsers_LeavesThemOut")
{
    FakeDictionarySession session(OCI8::esvServer19X);

    static_cast<void>(Run<InvalidObjectsCheck>(session));

    REQUIRE(session.Queries().size() == 1);
    CHECK(session.Queries().at(0).sql.find("oracle_maintained") != std::string::npos);
}

TEST_CASE("InvalidObjectsCheck_WhenTheServerIsOlderThan12c_QueriesWithoutOracleMaintained")
{
    FakeDictionarySession session(OCI8::esvServer112);

    static_cast<void>(Run<InvalidObjectsCheck>(session));

    REQUIRE(session.Queries().size() == 1);
    CHECK(session.Queries().at(0).sql.find("oracle_maintained") == std::string::npos);
}

// Unusable indexes: owner, index, partition, subpartition.

TEST_CASE("UnusableIndexesCheck_WhenTheServerKnowsOracleMaintainedUsers_LeavesThemOut")
{
    FakeDictionarySession session(OCI8::esvServer19X);

    static_cast<void>(Run<UnusableIndexesCheck>(session));

    REQUIRE(session.Queries().size() == 1);
    CHECK(session.Queries().at(0).sql.find("oracle_maintained") != std::string::npos);
}

TEST_CASE("UnusableIndexesCheck_WhenTheServerIsOlderThan12c_QueriesWithoutOracleMaintained")
{
    FakeDictionarySession session(OCI8::esvServer112);

    static_cast<void>(Run<UnusableIndexesCheck>(session));

    REQUIRE(session.Queries().size() == 1);
    CHECK(session.Queries().at(0).sql.find("oracle_maintained") == std::string::npos);
}

TEST_CASE("UnusableIndexesCheck_WhenIndexesOrPartitionsAreUnusable_ProposesTheMatchingRebuild")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("dba_indexes",
                    {{FakeValue("HR"), FakeValue("EMP_PK"), std::nullopt, std::nullopt},
                     {FakeValue("HR"), FakeValue("SALES_IX"), FakeValue("P2026"), std::nullopt},
                     {FakeValue("HR"), FakeValue("LOG_IX"), FakeValue("P1"), FakeValue("P1_S2")}});

    const CheckResult result = Run<UnusableIndexesCheck>(session);

    REQUIRE(result.findings.size() == 3);
    CHECK(result.findings.at(0).severity == Severity::Warning);
    CHECK(result.findings.at(0).object.kind == "INDEX");
    CHECK(result.findings.at(0).object.name == "EMP_PK");
    CHECK(result.findings.at(0).detail == "Unusable: queries skip it and DML on a unique index fails");
    CHECK(result.findings.at(0).script == "ALTER INDEX \"{owner}\".\"EMP_PK\" REBUILD;");
    CHECK(result.findings.at(1).detail == "Partition P2026 unusable");
    CHECK(result.findings.at(1).script ==
          "ALTER INDEX \"{owner}\".\"SALES_IX\" REBUILD PARTITION \"P2026\";");
    CHECK(result.findings.at(2).detail == "Subpartition P1_S2 unusable");
    CHECK(result.findings.at(2).script ==
          "ALTER INDEX \"{owner}\".\"LOG_IX\" REBUILD SUBPARTITION \"P1_S2\";");
    REQUIRE(result.measures.size() == 1);
    CHECK(result.measures.at(0).name == "unusable_indexes");
    CHECK(result.measures.at(0).value == "3");
}

TEST_CASE("UnusableIndexesCheck_WhenANameHoldsAQuote_DoublesItInTheScript")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("dba_indexes", {{FakeValue("HR"), FakeValue("ODD\"IX"), std::nullopt, std::nullopt}});

    const CheckResult result = Run<UnusableIndexesCheck>(session);

    REQUIRE(result.findings.size() == 1);
    CHECK(result.findings.at(0).script == "ALTER INDEX \"{owner}\".\"ODD\"\"IX\" REBUILD;");
}

// Account status: user, account status, expiry date, whole days left before expiry.

namespace {

// One account of each kind the check tells apart.
CheckResult RunAccountStatusOnMixedAccounts()
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(
        "dba_users",
        {{FakeValue("APP"), FakeValue("EXPIRED"), FakeValue("2026-11-30"), FakeValue("-7")},
         {FakeValue("OLD"), FakeValue("LOCKED"), std::nullopt, std::nullopt},
         {FakeValue("SOON"), FakeValue("OPEN"), FakeValue("2026-12-12"), FakeValue("5")},
         {FakeValue("BOTH"), FakeValue("EXPIRED & LOCKED"), FakeValue("2026-10-01"), FakeValue("-67")}});
    return Run<AccountStatusCheck>(session);
}

} // namespace

TEST_CASE("AccountStatusCheck_WhenThePasswordHasExpired_ReportsAWarningAboutTheUser")
{
    const CheckResult result = RunAccountStatusOnMixedAccounts();

    const Finding* app = FindingAbout(result, "APP", "");
    REQUIRE(app != nullptr);
    CHECK(app->severity == Severity::Warning);
    CHECK(app->object.kind == "USER");
    CHECK(app->title == "Password expired");
    CHECK(app->detail == "Expired on 2026-11-30");
}

TEST_CASE("AccountStatusCheck_WhenTheAccountIsLocked_ReportsAnInformation")
{
    const CheckResult result = RunAccountStatusOnMixedAccounts();

    const Finding* old = FindingAbout(result, "OLD", "");
    REQUIRE(old != nullptr);
    CHECK(old->severity == Severity::Information);
    CHECK(old->title == "Account locked");
    CHECK(old->detail == "Status LOCKED");
}

TEST_CASE("AccountStatusCheck_WhenThePasswordExpiresWithinTheThreshold_ReportsTheDaysLeft")
{
    const CheckResult result = RunAccountStatusOnMixedAccounts();

    const Finding* soon = FindingAbout(result, "SOON", "");
    REQUIRE(soon != nullptr);
    CHECK(soon->severity == Severity::Warning);
    CHECK(soon->title == "Password expires soon");
    CHECK(soon->detail == "Expires on 2026-12-12, in 5 days");
}

TEST_CASE("AccountStatusCheck_WhenExpiredAndLocked_ReportsTheExpiryWithTheStatus")
{
    const CheckResult result = RunAccountStatusOnMixedAccounts();

    const Finding* both = FindingAbout(result, "BOTH", "");
    REQUIRE(both != nullptr);
    CHECK(both->title == "Password expired");
    CHECK(both->detail == "Expired on 2026-10-01, status EXPIRED & LOCKED");
}

TEST_CASE("AccountStatusCheck_WhenAccountsNeedAttention_ReportsOneFindingEachWithoutScript")
{
    const CheckResult result = RunAccountStatusOnMixedAccounts();

    REQUIRE(result.findings.size() == 4);
    for (const Finding& finding : result.findings) {
        CHECK(finding.script.empty());
    }
}

TEST_CASE("AccountStatusCheck_WhenRun_BindsTheExpiryThresholdAndSkipsOracleMaintainedUsers")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    Thresholds thresholds;
    thresholds.passwordExpiryWarningDays = 30;

    static_cast<void>(Run<AccountStatusCheck>(session, thresholds));

    REQUIRE(session.Queries().size() == 1);
    CHECK(session.Queries().at(0).binds.at(":days") == "30");
    CHECK(session.Queries().at(0).sql.find("oracle_maintained") != std::string::npos);
}

TEST_CASE("AccountStatusCheck_WhenAnExpiringAccountHasOneDayLeft_SaysDayInTheSingular")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("dba_users",
                    {{FakeValue("SOON"), FakeValue("OPEN"), FakeValue("2026-12-08"), FakeValue("1")}});

    const CheckResult result = Run<AccountStatusCheck>(session);

    REQUIRE(result.findings.size() == 1);
    CHECK(result.findings.at(0).detail == "Expires on 2026-12-08, in 1 day");
}

// The identity written in the header of the report.

TEST_CASE("ReadDatabaseIdentity_WhenConnectedToAPluggableDatabase_NamesTheContainer")
{
    FakeDictionarySession session(OCI8::esvServer23X);
    session.AddRows("USERENV", {{FakeValue("FREE"), FakeValue("FREEPDB1"), FakeValue("SYSTEM")}});
    session.AddRows("product_component_version", {{FakeValue("23.6.0.24.10")}});
    ReportContext context;

    HealthCheck::ReadDatabaseIdentity(session, context);

    CHECK(context.database == "FREE");
    CHECK(context.container == "FREEPDB1");
    CHECK(context.account == "SYSTEM");
    CHECK(context.version == "23.6.0.24.10");
}

TEST_CASE("ReadDatabaseIdentity_WhenTheContainerIsTheDatabaseItself_LeavesTheContainerEmpty")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("USERENV", {{FakeValue("ORCL"), FakeValue("ORCL"), FakeValue("SYSTEM")}});
    ReportContext context;

    HealthCheck::ReadDatabaseIdentity(session, context);

    CHECK(context.database == "ORCL");
    CHECK(context.container.empty());
}

TEST_CASE("ReadDatabaseIdentity_WhenTheServerIsOlderThan18c_ReadsTheShortVersion")
{
    FakeDictionarySession session(OCI8::esvServer12X);
    ReportContext context;

    HealthCheck::ReadDatabaseIdentity(session, context);

    REQUIRE(session.Queries().size() == 2);
    CHECK(session.Queries().at(1).sql.find("version_full") == std::string::npos);
}

TEST_CASE("MakeQuickChecks_WhenCalled_ReturnsTheFourChecksInReportOrder")
{
    const std::vector<std::unique_ptr<HealthCheck::Check>> checks = HealthCheck::MakeQuickChecks();

    REQUIRE(checks.size() == 4);
    CHECK(checks.at(0)->GetSection() == Section::Storage);
    CHECK(checks.at(1)->GetSection() == Section::Security);
    CHECK(checks.at(2)->GetSection() == Section::Objects);
    CHECK(checks.at(3)->GetSection() == Section::Objects);
}
