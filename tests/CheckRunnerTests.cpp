#include "FakeDictionarySession.h"
#include "HealthCheck/CheckRunner.h"
#include "HealthCheck/Finding.h"
#include "HealthCheck/NameMasker.h"
#include "HealthCheck/Thresholds.h"
#include "MetaDictionary/DictionarySession.h"
#include "OCI8/ServerVersion.h"

#include <doctest/doctest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using HealthCheck::Check;
using HealthCheck::CheckResult;
using HealthCheck::CheckStatus;
using HealthCheck::Finding;
using HealthCheck::NameMasker;
using HealthCheck::RunChecks;
using HealthCheck::Section;
using HealthCheck::Severity;
using HealthCheck::Thresholds;

namespace {

// A check that queries the view it is given, then reports one finding per row.
class ViewCheck final : public Check {
public:
    ViewCheck(std::string id, std::string view) : m_id(std::move(id)), m_view(std::move(view)) {}

    [[nodiscard]] std::string Id() const override { return m_id; }
    [[nodiscard]] std::string Title() const override { return "Title of " + m_id; }
    [[nodiscard]] Section GetSection() const override { return Section::Objects; }
    void Run(OraMetaDict::DictionarySession& session, const Thresholds& /*thresholds*/,
             CheckResult& result) const override
    {
        OraMetaDict::DictionaryQuery query(session, "SELECT name FROM " + m_view);
        query.Execute();
        while (query.Fetch()) {
            Finding finding;
            finding.severity = Severity::Warning;
            finding.title = query.ToString(0);
            result.findings.push_back(finding);
        }
    }

private:
    std::string m_id;
    std::string m_view;
};

// A check that fails without involving the server.
class BrokenCheck final : public Check {
public:
    [[nodiscard]] std::string Id() const override { return "broken"; }
    [[nodiscard]] std::string Title() const override { return "Broken"; }
    [[nodiscard]] Section GetSection() const override { return Section::Instance; }
    void Run(OraMetaDict::DictionarySession& /*session*/, const Thresholds& /*thresholds*/,
             CheckResult& /*result*/) const override
    {
        throw std::logic_error("defect in the check");
    }
};

std::vector<std::unique_ptr<Check>> Checks(std::unique_ptr<Check> first, std::unique_ptr<Check> second)
{
    std::vector<std::unique_ptr<Check>> checks;
    checks.push_back(std::move(first));
    checks.push_back(std::move(second));
    return checks;
}

} // namespace

TEST_CASE("RunChecks_WhenEveryCheckRuns_ReturnsOneDoneResultPerCheckWithItsIdentity")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("dba_a", {{FakeValue("first")}, {FakeValue("second")}});
    const auto checks =
        Checks(std::make_unique<ViewCheck>("a", "dba_a"), std::make_unique<ViewCheck>("b", "dba_b"));

    const std::vector<CheckResult> results = RunChecks(session, checks, Thresholds{});

    REQUIRE(results.size() == 2);
    CHECK(results.at(0).id == "a");
    CHECK(results.at(0).title == "Title of a");
    CHECK(results.at(0).section == Section::Objects);
    CHECK(results.at(0).status == CheckStatus::Done);
    CHECK(results.at(0).findings.size() == 2);
    CHECK(results.at(1).id == "b");
    CHECK(results.at(1).findings.empty());
}

TEST_CASE("RunChecks_WhenAViewIsNotGranted_MarksTheCheckNotRunAndRunsTheNextOne")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.FailOn("dba_a", 942);
    session.AddRows("dba_b", {{FakeValue("found")}});
    const auto checks =
        Checks(std::make_unique<ViewCheck>("a", "dba_a"), std::make_unique<ViewCheck>("b", "dba_b"));

    const std::vector<CheckResult> results = RunChecks(session, checks, Thresholds{});

    REQUIRE(results.size() == 2);
    CHECK(results.at(0).status == CheckStatus::NotRun);
    CHECK(results.at(0).notRunReason == "missing privilege (ORA-00942)");
    CHECK(results.at(0).findings.empty());
    CHECK(results.at(1).status == CheckStatus::Done);
    CHECK(results.at(1).findings.size() == 1);
}

TEST_CASE("RunChecks_WhenThePrivilegeIsInsufficient_GivesTheMissingPrivilegeReason")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.FailOn("dba_a", 1031);
    const auto checks =
        Checks(std::make_unique<ViewCheck>("a", "dba_a"), std::make_unique<ViewCheck>("b", "dba_b"));

    const std::vector<CheckResult> results = RunChecks(session, checks, Thresholds{});

    CHECK(results.at(0).notRunReason == "missing privilege (ORA-01031)");
}

TEST_CASE("RunChecks_WhenAnotherServerErrorOccurs_MarksTheCheckNotRunWithTheErrorNumber")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.FailOn("dba_a", 1555);
    const auto checks =
        Checks(std::make_unique<ViewCheck>("a", "dba_a"), std::make_unique<ViewCheck>("b", "dba_b"));

    const std::vector<CheckResult> results = RunChecks(session, checks, Thresholds{});

    CHECK(results.at(0).status == CheckStatus::NotRun);
    CHECK(results.at(0).notRunReason == "failed with ORA-01555");
    CHECK(results.at(1).status == CheckStatus::Done);
}

TEST_CASE("RunChecks_WhenAFindingWasAddedBeforeTheError_DropsThePartialFindings")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.FailOn("dba_b", 942);
    // The first check succeeds; the second, failing, must not leave anything half read in its result.
    session.AddRows("dba_a", {{FakeValue("first")}});
    const auto checks =
        Checks(std::make_unique<ViewCheck>("a", "dba_a"), std::make_unique<ViewCheck>("b", "dba_b"));

    const std::vector<CheckResult> results = RunChecks(session, checks, Thresholds{});

    CHECK(results.at(1).status == CheckStatus::NotRun);
    CHECK(results.at(1).findings.empty());
    CHECK(results.at(1).measures.empty());
}

TEST_CASE("RunChecks_WhenTheUserCancels_PropagatesTheCancel")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.FailOn("dba_a", 1013);
    const auto checks =
        Checks(std::make_unique<ViewCheck>("a", "dba_a"), std::make_unique<ViewCheck>("b", "dba_b"));

    CHECK_THROWS_AS(static_cast<void>(RunChecks(session, checks, Thresholds{})), FakeServerError);
}

TEST_CASE("RunChecks_WhenACheckFailsOutsideTheServer_PropagatesTheError")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    const auto checks = Checks(std::make_unique<BrokenCheck>(), std::make_unique<ViewCheck>("b", "dba_b"));

    CHECK_THROWS_AS(static_cast<void>(RunChecks(session, checks, Thresholds{})), std::logic_error);
}

TEST_CASE("MaskUser_WhenEnabled_NumbersEachNameInOrderOfFirstAppearance")
{
    NameMasker masker(true);

    const std::string hr = masker.MaskUser("HR");
    const std::string scott = masker.MaskUser("SCOTT");
    const std::string hrAgain = masker.MaskUser("HR");

    CHECK(hr == "USER_1");
    CHECK(scott == "USER_2");
    CHECK(hrAgain == "USER_1");
}

TEST_CASE("MaskDatabase_WhenEnabled_NumbersDatabasesApartFromUsers")
{
    NameMasker masker(true);
    static_cast<void>(masker.MaskUser("HR"));

    CHECK(masker.MaskDatabase("FREEPDB1") == "DATABASE_1");
}

TEST_CASE("MaskUser_WhenTheNameIsEmpty_KeepsItEmpty")
{
    NameMasker masker(true);

    CHECK(masker.MaskUser("").empty());
}

TEST_CASE("MaskUser_WhenDisabled_ReturnsTheNameUnchanged")
{
    NameMasker masker(false);

    CHECK(masker.MaskUser("HR") == "HR");
    CHECK(masker.MaskDatabase("FREE") == "FREE");
}
