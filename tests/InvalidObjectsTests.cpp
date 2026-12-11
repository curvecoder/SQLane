#include "FakeDictionarySession.h"
#include "HealthCheck/HealthReportWriter.h"
#include "OCI8/ServerVersion.h"
#include "SchemaTools/InvalidObjects.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <sstream>
#include <string>
#include <vector>

using SchemaTools::InvalidObject;
using SchemaTools::ReadInvalidObjects;
using SchemaTools::WriteRecompileScript;

namespace {

constexpr const char* ObjectRows = "dba_objects";

HealthCheck::ReportContext Context()
{
    HealthCheck::ReportContext context;
    context.database = "FREE";
    context.container = "FREEPDB1";
    context.version = "23.6.0.24.10";
    context.account = "SYSTEM";
    context.generatedAt = "2026-12-07 10:30:00";
    context.product = "SQLane 1.1.0";
    return context;
}

std::string Script(const std::vector<InvalidObject>& objects)
{
    std::ostringstream out;
    WriteRecompileScript(out, Context(), objects);
    return out.str();
}

bool Contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

std::size_t Count(const std::string& text, const std::string& part)
{
    std::size_t count = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) {
        ++count;
    }
    return count;
}

} // namespace

// Reading.

TEST_CASE("ReadInvalidObjects_WhenTheDictionaryListsObjects_ReturnsOwnerTypeAndName")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(ObjectRows, {{FakeValue("APP"), FakeValue("VIEW"), FakeValue("ORDER_TOTALS")},
                                 {FakeValue("HR"), FakeValue("PACKAGE BODY"), FakeValue("PAYROLL")}});

    const std::vector<InvalidObject> objects = ReadInvalidObjects(session);

    REQUIRE(objects.size() == 2);
    CHECK(objects.at(0).owner == "APP");
    CHECK(objects.at(0).type == "VIEW");
    CHECK(objects.at(0).name == "ORDER_TOTALS");
    CHECK(objects.at(1).type == "PACKAGE BODY");
}

TEST_CASE("ReadInvalidObjects_Always_ReadsOnlyInvalidObjectsOfTheUserSchemas")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(ObjectRows, {});

    static_cast<void>(ReadInvalidObjects(session));

    REQUIRE(session.Queries().size() == 1);
    const std::string& sql = session.Queries().at(0).sql;
    CHECK(Contains(sql, "status = 'INVALID'"));
    CHECK(Contains(sql, "oracle_maintained = 'Y'"));
    CHECK(Contains(sql, "NOT LIKE 'BIN$%'"));
}

// Writing.

TEST_CASE("WriteRecompileScript_WhenTwoSchemasHaveInvalidObjects_WritesOneBlockPerSchema")
{
    const std::string script = Script({{"APP", "VIEW", "ORDER_TOTALS"},
                                       {"APP", "PROCEDURE", "CLOSE_DAY"},
                                       {"HR", "PACKAGE BODY", "PAYROLL"}});

    CHECK(Contains(script, "-- 3 invalid objects in 2 schemas.\n"));
    CHECK(Contains(script, "-- APP: 2 objects (VIEW ORDER_TOTALS, PROCEDURE CLOSE_DAY)\n"));
    CHECK(Contains(script, "-- HR: 1 object (PACKAGE BODY PAYROLL)\n"));
    CHECK(Contains(
        script, "BEGIN\n    DBMS_UTILITY.COMPILE_SCHEMA(schema => 'APP', compile_all => FALSE);\nEND;\n/\n"));
    CHECK(Count(script, "DBMS_UTILITY.COMPILE_SCHEMA(") == 2);
}

TEST_CASE("WriteRecompileScript_WhenASchemaHasManyObjects_ListsTenAndCountsTheRest")
{
    std::vector<InvalidObject> objects;
    objects.reserve(12);
    for (int i = 0; i < 12; ++i) {
        objects.push_back({"APP", "VIEW", "V" + std::to_string(i)});
    }

    const std::string script = Script(objects);

    CHECK(Contains(script, "VIEW V9, and 2 more)\n"));
    CHECK_FALSE(Contains(script, "VIEW V10"));
}

TEST_CASE("WriteRecompileScript_WhenObjectsAreInvalid_EndsWithTheQueryOfThoseStillInvalid")
{
    const std::string script = Script({{"APP", "VIEW", "ORDER_TOTALS"}, {"O'NEIL", "VIEW", "V"}});

    CHECK(Contains(script, "WHERE status = 'INVALID' AND owner IN ('APP', 'O''NEIL') ORDER BY"));
}

TEST_CASE("WriteRecompileScript_WhenNoObjectIsInvalid_SaysSoWithoutBlock")
{
    const std::string script = Script({});

    CHECK(Contains(script, "-- Invalid objects: FREE"));
    CHECK(Contains(script, "-- No object of the user schemas is invalid.\n"));
    CHECK_FALSE(Contains(script, "COMPILE_SCHEMA("));
}
