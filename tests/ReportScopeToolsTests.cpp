#include "FakeDictionarySession.h"
#include "HealthCheck/AccountStatusCheck.h"
#include "HealthCheck/Finding.h"
#include "HealthCheck/HealthReportWriter.h"
#include "HealthCheck/InvalidObjectsCheck.h"
#include "HealthCheck/NameMasker.h"
#include "HealthCheck/TablespaceUsageCheck.h"
#include "HealthCheck/Thresholds.h"
#include "HealthCheck/UnusableIndexesCheck.h"
#include "OCI8/ServerVersion.h"
#include "ReportScope/ReportScope.h"
#include "ReportScope/ScopeTarget.h"
#include "SchemaTools/UnindexedForeignKeys.h"
#include "SessionTools/UserSessions.h"
#include "SpaceTools/ReclaimableSpace.h"
#include "SpaceTools/SpaceUsage.h"
#include "SpaceTools/SpaceUsageReportWriter.h"
#include "SpaceTools/TablespaceScript.h"
#include "UserTools/UserScript.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

using HealthCheck::CheckResult;
using HealthCheck::ReportContext;
using HealthCheck::Thresholds;
using ReportScope::ReadScopeTexts;
using ReportScope::Scope;
using ReportScope::ScopeReading;
using ReportScope::ScopeTexts;

// The scope of the administration tools, added on 2026-12-11: each tool applies the fields it reads, as bind
// variables, to the queries it already runs.

namespace {

Scope ScopeOf(const ScopeTexts& texts)
{
    const ScopeReading reading = ReadScopeTexts(texts);
    REQUIRE(reading.error.empty());
    return reading.scope;
}

Scope Schemas(const std::string& schemas)
{
    ScopeTexts texts;
    texts.schemas = schemas;
    return ScopeOf(texts);
}

Scope Tablespaces(const std::string& tablespaces)
{
    ScopeTexts texts;
    texts.tablespaces = tablespaces;
    return ScopeOf(texts);
}

// HR in schemas, USERS in tablespaces, EMP% in objects.
Scope EveryField()
{
    ScopeTexts texts;
    texts.schemas = "HR";
    texts.tablespaces = "USERS";
    texts.objects = "EMP%";
    return ScopeOf(texts);
}

const FakeQuery& QueryWith(const FakeDictionarySession& session, const std::string& fragment)
{
    const std::vector<FakeQuery>& queries = session.Queries();
    const auto found = std::find_if(queries.begin(), queries.end(), [&fragment](const FakeQuery& query) {
        return query.sql.find(fragment) != std::string::npos;
    });
    if (found == queries.end()) {
        FAIL("no query contains " << fragment);
    }
    return *found;
}

bool Contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

ReportContext Context()
{
    ReportContext context;
    context.database = "FREE";
    context.version = "23.6.0.24.10";
    context.account = "SYSTEM";
    context.generatedAt = "2026-12-11 10:30";
    context.product = "SQLane 3.0.0";
    context.scope = {"Schemas: HR"};
    return context;
}

} // namespace

// The fields a part of a report keeps.

TEST_CASE("SchemasOf_WhenTheScopeHasEveryField_KeepsTheSchemasOnly")
{
    const Scope scope = ReportScope::SchemasOf(EveryField());

    CHECK(scope.schemas.size() == 1);
    CHECK(scope.tablespaces.empty());
    CHECK(scope.objects.empty());
}

TEST_CASE("TablespacesOf_WhenTheScopeHasEveryField_KeepsTheTablespacesOnly")
{
    const Scope scope = ReportScope::TablespacesOf(EveryField());

    CHECK(scope.schemas.empty());
    CHECK(scope.tablespaces.size() == 1);
    CHECK(scope.objects.empty());
}

TEST_CASE("SchemasAndTablespacesOf_WhenTheScopeHasEveryField_LeavesTheObjectsOut")
{
    const Scope scope = ReportScope::SchemasAndTablespacesOf(EveryField());

    CHECK(scope.schemas.size() == 1);
    CHECK(scope.tablespaces.size() == 1);
    CHECK(scope.objects.empty());
}

TEST_CASE("ConditionClause_WhenTheConditionIsEmptyOrNot_WritesTheKeywordOnlyBeforeAText")
{
    CHECK(ReportScope::ConditionClause("AND", ReportScope::SqlCondition{}).empty());
    CHECK(ReportScope::ConditionClause("WHERE", ReportScope::SqlCondition{"(x = :a)", {}}) ==
          "WHERE (x = :a) ");
}

// The targets of the tools.

TEST_CASE("DefineTarget_WhenTheSpaceUsageReadsEverySegment_LeavesNoSchemaOut")
{
    const auto target = ReportScope::DefineTarget(ReportScope::ScopeTarget::AllSegments, OCI8::esvServer19X);

    CHECK(target.base.empty());
    CHECK(target.columns.tablespace == "s.tablespace_name");
}

TEST_CASE("ScopeWhere_WhenTheHealthReportScopesSchemasAndTablespaces_AppliesEachToItsOwnRows")
{
    const auto target =
        ReportScope::DefineTarget(ReportScope::ScopeTarget::SchemasAndTablespaces, OCI8::esvServer19X);
    ScopeTexts texts;
    texts.schemas = "HR";
    texts.tablespaces = "USERS";

    const ReportScope::SqlCondition where = ReportScope::ScopeWhere(target, ScopeOf(texts));

    CHECK(Contains(where.text, "(x.owner IS NULL OR (x.owner = :sc_s0n))"));
    CHECK(Contains(where.text, "(x.tablespace_name IS NULL OR (x.tablespace_name = :sc_t0n))"));
}

TEST_CASE("DefineTarget_WhenTheForeignKeyScriptIsScoped_ListsOnlyTablesWithAForeignKey")
{
    const auto target = ReportScope::DefineTarget(ReportScope::ScopeTarget::Tables, OCI8::esvServer19X);

    CHECK(Contains(target.base, "c.constraint_type = 'R'"));
    CHECK(target.columns.tablespace.empty());
}

TEST_CASE("DefineTarget_WhenSessionsAreScoped_LeavesTheOwnSessionOutAndOffersTheStatus")
{
    const auto target = ReportScope::DefineTarget(ReportScope::ScopeTarget::Sessions, OCI8::esvServer19X);

    CHECK(Contains(target.base, "SYS_CONTEXT('USERENV', 'SID')"));
    CHECK(target.columns.type == "s.status");
    CHECK(target.types == std::vector<std::string>{"ACTIVE", "INACTIVE"});
}

// Health report.

TEST_CASE("InvalidObjectsCheck_WhenSchemasAreScoped_CountsTheirObjectsOnly")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    CheckResult result;

    HealthCheck::InvalidObjectsCheck(Schemas("HR")).Run(session, Thresholds{}, result);

    const FakeQuery query = QueryWith(session, "dba_objects");
    CHECK(Contains(query.sql, "AND (o.owner = :sc_s0n) GROUP BY"));
    CHECK(query.binds.at("sc_s0n") == "HR");
}

TEST_CASE("UnusableIndexesCheck_WhenSchemasAreScopedOnAnOldServer_StartsTheWhereClause")
{
    FakeDictionarySession session(OCI8::esvServer11X);
    CheckResult result;

    HealthCheck::UnusableIndexesCheck(Schemas("HR")).Run(session, Thresholds{}, result);

    CHECK(Contains(QueryWith(session, "UNUSABLE").sql, ") u WHERE (u.owner = :sc_s0n) ORDER BY"));
}

TEST_CASE("AccountStatusCheck_WhenSchemasAreScoped_ReadsTheirAccountsOnly")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    CheckResult result;

    HealthCheck::AccountStatusCheck(Schemas("HR")).Run(session, Thresholds{}, result);

    CHECK(Contains(QueryWith(session, "dba_users").sql, "AND (u.username = :sc_s0n) ORDER BY"));
}

TEST_CASE("TablespaceUsageCheck_WhenTablespacesAreScoped_MeasuresThemOnly")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    CheckResult result;

    HealthCheck::TablespaceUsageCheck(Tablespaces("USERS")).Run(session, Thresholds{}, result);

    const FakeQuery query = QueryWith(session, "dba_tablespace_usage_metrics");
    CHECK(Contains(query.sql, "AND (m.tablespace_name = :sc_t0n) ORDER BY"));
    CHECK(query.binds.at("sc_t0n") == "USERS");
}

TEST_CASE("WriteHealthReport_WhenTheReportHasAScope_WritesItUnderTheHeader")
{
    std::ostringstream out;
    HealthCheck::NameMasker masker(false);

    HealthCheck::WriteHealthReport(out, Context(), {}, Thresholds{}, masker);

    CHECK(Contains(out.str(), " mode.\n\nScope: Schemas: HR\n\n"));
}

TEST_CASE("WriteHealthReport_WhenNamesAreMasked_HidesThePatternsOfTheScope")
{
    std::ostringstream out;
    HealthCheck::NameMasker masker(true);

    HealthCheck::WriteHealthReport(out, Context(), {}, Thresholds{}, masker);

    CHECK_FALSE(Contains(out.str(), "Schemas: HR"));
    CHECK(Contains(out.str(), "Scope: limited by the user; the patterns are masked with the names.\n"));
}

// Space usage.

TEST_CASE("ReadSpaceUsage_WhenEveryFieldIsScoped_AppliesTheTablespacesToTheTotalsAndAllToTheSegments")
{
    FakeDictionarySession session(OCI8::esvServer19X);

    static_cast<void>(SpaceTools::ReadSpaceUsage(session, 5, EveryField()));

    const std::string tablespaces = QueryWith(session, "dba_free_space").sql;
    CHECK(Contains(tablespaces, "WHERE t.contents <> 'TEMPORARY' AND (t.tablespace_name = :sc_t0n) "));
    CHECK(Contains(tablespaces, "WHERE t.contents = 'TEMPORARY' AND (t.tablespace_name = :sc_t0n) "));
    CHECK_FALSE(Contains(tablespaces, "sc_s0n"));
    CHECK(Contains(QueryWith(session, "GROUP BY s.owner").sql,
                   "WHERE (s.owner = :sc_s0n) AND (s.tablespace_name = :sc_t0n) AND (s.segment_name LIKE "
                   ":sc_o0n ESCAPE '\\') GROUP BY"));
    CHECK(Contains(QueryWith(session, "ROWNUM").sql, "WHERE (s.owner = :sc_s0n)"));
}

TEST_CASE("WriteSpaceUsageReport_WhenTheReportHasAScope_WritesItUnderTheHeader")
{
    std::ostringstream out;

    SpaceTools::WriteSpaceUsageReport(out, Context(), SpaceTools::SpaceUsage{});

    CHECK(Contains(out.str(), "account SYSTEM.\n\nScope: Schemas: HR\n\n"));
}

// Reclaimable space.

TEST_CASE("ReadReclaimableSpace_WhenEveryFieldIsScoped_AppliesToEachPartWhatItReads")
{
    FakeDictionarySession session(OCI8::esvServer19X);

    static_cast<void>(SpaceTools::ReadReclaimableSpace(session, HealthCheck::CheckMode::Quick,
                                                       SpaceTools::ReclaimLimits{}, EveryField()));

    CHECK(Contains(QueryWith(session, "dba_segments").sql,
                   "AND (s.owner = :sc_s0n) AND (s.tablespace_name = :sc_t0n) AND (s.segment_name LIKE "
                   ":sc_o0n ESCAPE '\\') ORDER BY"));
    const std::string recycleBin = QueryWith(session, "dba_recyclebin").sql;
    CHECK(Contains(recycleBin, "WHERE (r.owner = :sc_s0n) AND (r.ts_name = :sc_t0n) GROUP BY"));
    const std::string files = QueryWith(session, "dba_extents").sql;
    CHECK(Contains(files, "AND (f.tablespace_name = :sc_t0n) GROUP BY"));
    CHECK_FALSE(Contains(files, "sc_s0n"));
}

// Unindexed foreign keys.

TEST_CASE("ReadUnindexedForeignKeys_WhenSchemasAndObjectsAreScoped_ReadsTheirKeysAndIndexes")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    ScopeTexts texts;
    texts.schemas = "HR";
    texts.objects = "EMP%";

    static_cast<void>(SchemaTools::ReadUnindexedForeignKeys(session, ScopeOf(texts)));

    const std::string condition = "(c.owner = :sc_s0n) AND (c.table_name LIKE :sc_o0n ESCAPE '\\')";
    CHECK(Contains(QueryWith(session, "dba_cons_columns").sql, "AND " + condition + " ORDER BY"));
    CHECK(Contains(QueryWith(session, "dba_ind_columns").sql, "AND " + condition + " ) ORDER BY"));
}

// Tablespaces, accounts and sessions.

TEST_CASE("ReadTablespaceSetup_WhenTablespacesAndContentsAreScoped_ReadsThoseTablespacesOnly")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    ScopeTexts texts;
    texts.tablespaces = "USERS";
    texts.objectTypes = {"PERMANENT"};

    static_cast<void>(SpaceTools::ReadTablespaceSetup(session, ScopeOf(texts)));

    CHECK(Contains(QueryWith(session, "t.bigfile").sql,
                   "FROM dba_tablespaces t WHERE (t.tablespace_name = :sc_t0n) AND t.contents IN (:sc_y0) "
                   "ORDER BY"));
}

TEST_CASE("ReadUserSetup_WhenAccountsAreScoped_ReadsThoseAccountsOnly")
{
    FakeDictionarySession session(OCI8::esvServer19X);

    static_cast<void>(UserTools::ReadUserSetup(session, Schemas("APP_%")));

    const FakeQuery query = QueryWith(session, "u.authentication_type");
    CHECK(Contains(query.sql, "AND (u.username LIKE :sc_s0n ESCAPE '\\') ORDER BY"));
    CHECK(query.binds.at("sc_s0n") == "APP\\_%");
}

TEST_CASE("ReadUserSessions_WhenUsersAndStatusAreScoped_ReadsThoseSessionsOnly")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    ScopeTexts texts;
    texts.schemas = "HR";
    texts.objectTypes = {"ACTIVE"};

    static_cast<void>(SessionTools::ReadUserSessions(session, ScopeOf(texts)));

    CHECK(Contains(
        QueryWith(session, "v$session").sql,
        "SYS_CONTEXT('USERENV', 'SID') AND (s.username = :sc_s0n) AND s.status IN (:sc_y0) ORDER BY"));
}
