#include "FakeDictionarySession.h"
#include "OCI8/ServerVersion.h"
#include "SchemaTools/CompilationErrors.h"

#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <utility>
#include <vector>

using SchemaTools::CompilationError;
using SchemaTools::CompilationOutcome;
using SchemaTools::CompiledObject;
using SchemaTools::ErrorPlace;
using SchemaTools::ReadCompilationOutcome;
using SchemaTools::SummarizeOutcomes;

namespace {

constexpr const char* OutcomeRows = "all_errors";

bool Contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

FakeRow Row(const char* type, const char* status, std::optional<int> line, std::optional<int> position,
            FakeValue text)
{
    return {FakeValue(type), FakeValue(status), line ? FakeValue(std::to_string(*line)) : FakeValue(),
            position ? FakeValue(std::to_string(*position)) : FakeValue(), std::move(text)};
}

CompilationOutcome Outcome(bool valid)
{
    return CompilationOutcome{CompiledObject{"APP", "VIEW", "ORDER_TOTALS"}, valid, {}};
}

} // namespace

// Reading.

TEST_CASE("ReadCompilationOutcome_WhenAViewKeepsAnError_ReturnsInvalidWithTheOracleMessage")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(OutcomeRows,
                    {Row("VIEW", "INVALID", 0, 0, FakeValue(R"(ORA-00904: "ZZ": invalid identifier)"))});

    const CompilationOutcome outcome = ReadCompilationOutcome(session, {"APP", "VIEW", "ORDER_TOTALS"});

    CHECK_FALSE(outcome.valid);
    CHECK(outcome.object.name == "ORDER_TOTALS");
    REQUIRE(outcome.errors.size() == 1);
    CHECK(outcome.errors.at(0).type == "VIEW");
    CHECK(outcome.errors.at(0).line == 0);
    CHECK(outcome.errors.at(0).text == R"(ORA-00904: "ZZ": invalid identifier)");
}

TEST_CASE("ReadCompilationOutcome_WhenTheObjectIsValid_ReturnsValidWithoutError")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(OutcomeRows, {Row("VIEW", "VALID", std::nullopt, std::nullopt, FakeValue())});

    const CompilationOutcome outcome = ReadCompilationOutcome(session, {"APP", "VIEW", "ORDER_TOTALS"});

    CHECK(outcome.valid);
    CHECK(outcome.errors.empty());
}

TEST_CASE("ReadCompilationOutcome_WhenAPackageBodyHasErrors_ReadsTheSpecificationAndTheBody")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(OutcomeRows,
                    {Row("PACKAGE", "VALID", std::nullopt, std::nullopt, FakeValue()),
                     Row("PACKAGE BODY", "INVALID", 12, 5, FakeValue("PLS-00201: identifier 'X'")),
                     Row("PACKAGE BODY", "INVALID", 12, 5, FakeValue("PL/SQL: Statement ignored"))});

    const CompilationOutcome outcome = ReadCompilationOutcome(session, {"HR", "PACKAGE", "PAYROLL"});

    CHECK_FALSE(outcome.valid);
    REQUIRE(outcome.errors.size() == 2);
    CHECK(outcome.errors.at(0).type == "PACKAGE BODY");
    CHECK(outcome.errors.at(0).line == 12);
    CHECK(outcome.errors.at(0).position == 5);
    REQUIRE(session.Queries().size() == 1);
    CHECK(session.Queries().at(0).binds.at(":owner") == "HR");
    CHECK(session.Queries().at(0).binds.at(":name") == "PAYROLL");
    CHECK(session.Queries().at(0).binds.at(":type") == "PACKAGE");
    CHECK(session.Queries().at(0).binds.at(":body") == "PACKAGE BODY");
}

TEST_CASE("ReadCompilationOutcome_WhenTheObjectIsAView_BindsItsTypeTwice")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(OutcomeRows, {});

    static_cast<void>(ReadCompilationOutcome(session, {"APP", "VIEW", "ORDER_TOTALS"}));

    REQUIRE(session.Queries().size() == 1);
    CHECK(session.Queries().at(0).binds.at(":type") == "VIEW");
    CHECK(session.Queries().at(0).binds.at(":body") == "VIEW");
}

TEST_CASE("ReadCompilationOutcome_WhenInvalidWithoutRecordedError_ReturnsInvalidWithoutError")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(OutcomeRows, {Row("SYNONYM", "INVALID", std::nullopt, std::nullopt, FakeValue())});

    const CompilationOutcome outcome = ReadCompilationOutcome(session, {"APP", "SYNONYM", "ORDERS"});

    CHECK_FALSE(outcome.valid);
    CHECK(outcome.errors.empty());
}

TEST_CASE("ReadCompilationOutcome_WhenTheObjectNoLongerExists_ReturnsInvalid")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(OutcomeRows, {});

    const CompilationOutcome outcome = ReadCompilationOutcome(session, {"APP", "VIEW", "DROPPED"});

    CHECK_FALSE(outcome.valid);
    CHECK(outcome.errors.empty());
}

TEST_CASE("ReadCompilationOutcome_WhenTheOwnerIsEmpty_ReadsTheCurrentSchema")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(OutcomeRows, {});

    static_cast<void>(ReadCompilationOutcome(session, {"", "VIEW", "ORDER_TOTALS"}));

    REQUIRE(session.Queries().size() == 1);
    CHECK(Contains(session.Queries().at(0).sql, "NVL(:owner, SYS_CONTEXT('USERENV', 'CURRENT_SCHEMA'))"));
}

TEST_CASE("ReadCompilationOutcome_OnOracle10gAndLater_ReadsErrorsAndNotWarnings")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(OutcomeRows, {});

    static_cast<void>(ReadCompilationOutcome(session, {"APP", "VIEW", "ORDER_TOTALS"}));

    REQUIRE(session.Queries().size() == 1);
    CHECK(Contains(session.Queries().at(0).sql, "attribute = 'ERROR'"));
}

TEST_CASE("ReadCompilationOutcome_OnOracle9i_ReadsErrorsWithoutTheirAttribute")
{
    FakeDictionarySession session(OCI8::esvServer9X);
    session.AddRows(OutcomeRows, {});

    static_cast<void>(ReadCompilationOutcome(session, {"APP", "VIEW", "ORDER_TOTALS"}));

    REQUIRE(session.Queries().size() == 1);
    CHECK_FALSE(Contains(session.Queries().at(0).sql, "attribute"));
}

// Writing.

TEST_CASE("ErrorPlace_WhenTheErrorHasALine_ReturnsLineAndColumn")
{
    CHECK(ErrorPlace(CompilationError{"PACKAGE BODY", 4, 31, "PLS-00201"}) == "line 4, column 31");
}

TEST_CASE("ErrorPlace_WhenTheLineIsZero_ReturnsAnEmptyText")
{
    CHECK(ErrorPlace(CompilationError{"VIEW", 0, 0, "ORA-00904"}).empty());
}

TEST_CASE("SummarizeOutcomes_WhenSomeObjectsStayInvalid_CountsThemAmongTheCompiled")
{
    CHECK(SummarizeOutcomes({Outcome(true), Outcome(false), Outcome(true)}) ==
          "1 of 3 compiled objects is still invalid.");
    CHECK(SummarizeOutcomes({Outcome(false), Outcome(false)}) ==
          "2 of 2 compiled objects are still invalid.");
}

TEST_CASE("SummarizeOutcomes_WhenEveryObjectIsValid_SaysSo")
{
    CHECK(SummarizeOutcomes({Outcome(true), Outcome(true)}) == "The 2 compiled objects are valid.");
    CHECK(SummarizeOutcomes({Outcome(true)}) == "The compiled object is valid.");
}
