#include "FakeDictionarySession.h"
#include "OCI8/ServerVersion.h"
#include "ReportScope/ReportScope.h"
#include "ReportScope/ScopePreview.h"
#include "ReportScope/ScopeTarget.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using ReportScope::DefineTarget;
using ReportScope::PreviewSummary;
using ReportScope::ReadScopePreview;
using ReportScope::ReadScopeTexts;
using ReportScope::Scope;
using ReportScope::ScopePreview;
using ReportScope::ScopeReading;
using ReportScope::ScopeTarget;
using ReportScope::ScopeTexts;
using ReportScope::ScopeWhere;
using ReportScope::SqlCondition;
using ReportScope::TargetDefinition;

namespace {

Scope ScopeOf(const ScopeTexts& texts)
{
    const ScopeReading reading = ReadScopeTexts(texts);
    REQUIRE(reading.error.empty());
    return reading.scope;
}

ScopeTexts SchemasAndObjects(const std::string& schemas, const std::string& objects)
{
    ScopeTexts texts;
    texts.schemas = schemas;
    texts.objects = objects;
    return texts;
}

} // namespace

// Reading the fields.

TEST_CASE("ReadScopeTexts_WhenEveryFieldIsTyped_ReadsEachWithItsRule")
{
    ScopeTexts texts;
    texts.schemas = "hr, app_%";
    texts.tablespaces = "users";
    texts.objects = "hr.emp, audit_log";
    texts.excludedObjects = "%_arch";
    texts.objectTypes = {"VIEW"};

    const Scope scope = ScopeOf(texts);

    REQUIRE(scope.schemas.size() == 2);
    CHECK(scope.tablespaces.at(0).name.text == "USERS");
    REQUIRE(scope.objects.size() == 2);
    CHECK(scope.objects.at(0).owner.has_value());
    CHECK(scope.excludedObjects.at(0).name.text == "%_ARCH");
    CHECK(scope.objectTypes == std::vector<std::string>{"VIEW"});
}

TEST_CASE("ReadScopeTexts_WhenASchemaIsQualified_NamesTheField")
{
    CHECK(ReadScopeTexts(SchemasAndObjects("HR.EMP", "")).error ==
          "Schemas: HR.EMP: a dot is not allowed here.");
    CHECK(ReadScopeTexts(SchemasAndObjects("", "A.B.C")).error == "Objects: A.B.C has more than one dot.");
}

// The targets.

TEST_CASE("DefineTarget_WhenTheTargetIsInvalidObjects_KeepsTheReportConditionAndTypes")
{
    const TargetDefinition target = DefineTarget(ScopeTarget::InvalidObjects, OCI8::esvServer19X);

    CHECK(target.from == "dba_objects o");
    CHECK(target.base.find("o.status = 'INVALID'") != std::string::npos);
    CHECK(target.base.find("oracle_maintained") != std::string::npos);
    CHECK(target.columns.owner == "o.owner");
    CHECK(target.columns.name == "o.object_name");
    CHECK(target.columns.tablespace.empty());
    CHECK(target.columns.type == "o.object_type");
    CHECK_FALSE(target.types.empty());
    CHECK(target.noun == "invalid object");
}

TEST_CASE("DefineTarget_WhenTheTargetIsTablespaces_HasOnlyTheTablespaceAndTypeFields")
{
    const TargetDefinition target = DefineTarget(ScopeTarget::Tablespaces, OCI8::esvServer19X);

    CHECK(target.columns.owner.empty());
    CHECK(target.columns.name.empty());
    CHECK(target.columns.tablespace == "t.tablespace_name");
    CHECK(target.types == std::vector<std::string>{"PERMANENT", "TEMPORARY", "UNDO"});
}

TEST_CASE("DefineTarget_WhenEveryTargetIsDefined_GivesEachAViewAndALabel")
{
    std::vector<std::string> incomplete;
    for (const ScopeTarget each : {ScopeTarget::Segments, ScopeTarget::Tables, ScopeTarget::InvalidObjects,
                                   ScopeTarget::Tablespaces, ScopeTarget::Accounts, ScopeTarget::Sessions}) {
        const TargetDefinition target = DefineTarget(each, OCI8::esvServer11X);
        if (target.from.empty() || target.label.empty() || target.noun.empty()) {
            incomplete.push_back(target.from);
        }
    }

    CHECK(incomplete.empty());
}

TEST_CASE("ScopeWhere_WhenTheScopeIsEmpty_ReturnsTheReportCondition")
{
    const TargetDefinition target = DefineTarget(ScopeTarget::InvalidObjects, OCI8::esvServer19X);

    const SqlCondition where = ScopeWhere(target, Scope{});

    CHECK(where.text == target.base);
    CHECK(where.binds.empty());
}

TEST_CASE("ScopeWhere_WhenTheScopeIsSet_AddsItAfterTheReportCondition")
{
    const TargetDefinition target = DefineTarget(ScopeTarget::InvalidObjects, OCI8::esvServer19X);

    const SqlCondition where = ScopeWhere(target, ScopeOf(SchemasAndObjects("HR", "")));

    CHECK(where.text == target.base + " AND (o.owner = :sc_s0n)");
    REQUIRE(where.binds.size() == 1);
}

TEST_CASE("ScopeWhere_WhenTheReportHasNoCondition_ReturnsTheScopeAlone")
{
    const TargetDefinition target = DefineTarget(ScopeTarget::Tablespaces, OCI8::esvServer19X);
    ScopeTexts texts;
    texts.tablespaces = "USERS";

    CHECK(ScopeWhere(target, ScopeOf(texts)).text == "(t.tablespace_name = :sc_t0n)");
}

// The preview.

TEST_CASE("ReadScopePreview_WhenTheScopeMatchesRows_ReadsItemsTotalsAndCounts")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("ROWNUM <= :pv_limit", {{"HR.EMP_V", "VIEW"}, {"HR.PKG", "PACKAGE BODY"}});
    session.AddRows("COUNT(DISTINCT", {{"2", "1"}});
    session.AddRows("SUM(CASE", {{"2", "0"}});
    const TargetDefinition target = DefineTarget(ScopeTarget::InvalidObjects, OCI8::esvServer19X);

    const ScopePreview preview =
        ReadScopePreview(session, target, ScopeOf(SchemasAndObjects("HR", "NOPE")), 200);

    REQUIRE(preview.items.size() == 2);
    CHECK(preview.items.at(1).name == "HR.PKG");
    CHECK(preview.items.at(1).type == "PACKAGE BODY");
    CHECK(preview.total == 2);
    CHECK(preview.owners == 1);
    REQUIRE(preview.counts.size() == 2);
    CHECK(preview.counts.at(0).field == "Schemas");
    CHECK(preview.counts.at(0).pattern == "HR");
    CHECK(preview.counts.at(0).count == 2);
    CHECK(preview.counts.at(1).field == "Objects");
    CHECK(preview.counts.at(1).count == 0);
}

TEST_CASE("ReadScopePreview_WhenTheScopeIsSet_RunsTheReportConditionWithItsBinds")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    const TargetDefinition target = DefineTarget(ScopeTarget::InvalidObjects, OCI8::esvServer19X);

    static_cast<void>(ReadScopePreview(session, target, ScopeOf(SchemasAndObjects("HR", "")), 50));

    REQUIRE(session.Queries().size() == 3);
    const auto& items = session.Queries().at(0);
    CHECK(items.sql.find("FROM dba_objects o WHERE " + target.base + " AND (o.owner = :sc_s0n)") !=
          std::string::npos);
    CHECK(items.binds.at("sc_s0n") == "HR");
    CHECK(items.binds.at("pv_limit") == "50");
    CHECK(session.Queries().at(1).binds.at("sc_s0n") == "HR");
    const auto& counts = session.Queries().at(2);
    CHECK(counts.sql.find("SUM(CASE WHEN o.owner = :pv0n THEN 1 ELSE 0 END)") != std::string::npos);
    CHECK(counts.binds.at("pv0n") == "HR");
}

TEST_CASE("ReadScopePreview_WhenTheScopeHasNoPattern_SkipsTheCounts")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    const TargetDefinition target = DefineTarget(ScopeTarget::Tablespaces, OCI8::esvServer19X);

    const ScopePreview preview = ReadScopePreview(session, target, Scope{}, 200);

    CHECK(session.Queries().size() == 2);
    CHECK(session.Queries().at(0).sql.find("WHERE  AND") == std::string::npos);
    CHECK(preview.counts.empty());
}

TEST_CASE("PreviewSummary_WhenTheListIsCut_SaysHowManyAreListed")
{
    ScopePreview preview;
    preview.items.resize(2);
    preview.total = 15;
    preview.owners = 3;

    const TargetDefinition target = DefineTarget(ScopeTarget::Segments, OCI8::esvServer19X);

    CHECK(PreviewSummary(preview, target) == "15 segments in 3 schemas, the first 2 listed.");
}

TEST_CASE("PreviewSummary_WhenOneRowIsKept_UsesTheSingular")
{
    ScopePreview preview;
    preview.items.resize(1);
    preview.total = 1;
    preview.owners = 1;

    CHECK(PreviewSummary(preview, DefineTarget(ScopeTarget::InvalidObjects, OCI8::esvServer19X)) ==
          "1 invalid object in 1 schema.");
    CHECK(PreviewSummary(preview, DefineTarget(ScopeTarget::Tablespaces, OCI8::esvServer19X)) ==
          "1 tablespace.");
}

TEST_CASE("PreviewSummary_WhenNothingIsKept_SaysSo")
{
    CHECK(PreviewSummary(ScopePreview{}, DefineTarget(ScopeTarget::Tables, OCI8::esvServer19X)) ==
          "No table is kept.");
}
