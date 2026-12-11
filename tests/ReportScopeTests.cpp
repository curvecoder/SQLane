#include "ReportScope/ReportScope.h"

#include <doctest/doctest.h>

#include <stdexcept>
#include <string>
#include <vector>

using ReportScope::BindValue;
using ReportScope::DescribeScope;
using ReportScope::ParsePatterns;
using ReportScope::PatternCondition;
using ReportScope::PatternList;
using ReportScope::Scope;
using ReportScope::ScopeColumns;
using ReportScope::ScopeCondition;
using ReportScope::ScopePattern;
using ReportScope::SqlCondition;

namespace {

std::vector<ScopePattern> Patterns(const std::string& text, bool qualified = true)
{
    const PatternList list = ParsePatterns(text, qualified);
    REQUIRE(list.error.empty());
    return list.patterns;
}

std::string Binds(const SqlCondition& condition)
{
    std::string text;
    for (const BindValue& bind : condition.binds) {
        text += bind.name + "=" + bind.value + ";";
    }
    return text;
}

ScopeColumns SegmentColumns()
{
    return ScopeColumns{"s.owner", "s.segment_name", "s.tablespace_name", "s.segment_type"};
}

} // namespace

// Reading the patterns.

TEST_CASE("ParsePatterns_WhenSeveralPatternsAreSeparatedByCommas_ReadsEachUpperCased")
{
    const std::vector<ScopePattern> patterns = Patterns(" hr , App_% ,,compta, ");

    REQUIRE(patterns.size() == 3);
    CHECK(patterns.at(0).name.text == "HR");
    CHECK(patterns.at(0).source == "hr");
    CHECK(patterns.at(1).name.text == "APP_%");
    CHECK(patterns.at(2).name.text == "COMPTA");
    CHECK_FALSE(patterns.at(0).owner.has_value());
}

TEST_CASE("ParsePatterns_WhenAPatternIsQualified_ReadsItsSchemaAndName")
{
    const std::vector<ScopePattern> patterns = Patterns("hr.employees, APP_%.ORDERS_*");

    REQUIRE(patterns.size() == 2);
    REQUIRE(patterns.at(0).owner.has_value());
    CHECK(patterns.at(0).owner.value_or(ReportScope::NamePattern{}).text == "HR");
    CHECK(patterns.at(0).name.text == "EMPLOYEES");
    CHECK(patterns.at(1).owner.value_or(ReportScope::NamePattern{}).text == "APP_%");
    CHECK(patterns.at(1).name.text == "ORDERS_%");
}

TEST_CASE("ParsePatterns_WhenANameIsQuoted_KeepsItsCaseCommasAndDots")
{
    const std::vector<ScopePattern> patterns = Patterns(R"("Hr"."My.Table, 2", "50%")");

    REQUIRE(patterns.size() == 2);
    CHECK(patterns.at(0).owner.value_or(ReportScope::NamePattern{}).text == "Hr");
    CHECK(patterns.at(0).owner.value_or(ReportScope::NamePattern{}).quoted);
    CHECK(patterns.at(0).name.text == "My.Table, 2");
    CHECK(patterns.at(0).name.quoted);
    CHECK(patterns.at(1).name.text == "50%");
    CHECK(patterns.at(1).source == R"("50%")");
}

TEST_CASE("ParsePatterns_WhenTheTextIsBlank_ReadsNoPattern")
{
    const PatternList list = ParsePatterns("  , ", true);

    CHECK(list.error.empty());
    CHECK(list.patterns.empty());
}

TEST_CASE("ParsePatterns_WhenAPatternIsMalformed_NamesIt")
{
    CHECK(ParsePatterns("HR, \"Open", true).error == "The double quote of \"Open is not closed.");
    CHECK(ParsePatterns("HR.", true).error == "HR. has no name after the dot.");
    CHECK(ParsePatterns(".EMP", true).error == ".EMP has no schema before the dot.");
    CHECK(ParsePatterns("A.B.C", true).error == "A.B.C has more than one dot.");
    CHECK(ParsePatterns("HR.EMP", false).error == "HR.EMP: a dot is not allowed here.");
    CHECK(ParsePatterns("\"\"", true).error == "\"\" is an empty name.");
    CHECK(ParsePatterns("HR EMP", true).error == "HR EMP: a space is not allowed outside double quotes.");
}

TEST_CASE("ParsePatterns_WhenAPatternIsMalformed_ReadsNoPattern")
{
    CHECK(ParsePatterns("HR, A.B.C", true).patterns.empty());
}

// The SQL condition.

TEST_CASE("ScopeCondition_WhenTheScopeIsEmpty_ReturnsNoCondition")
{
    const SqlCondition condition = ScopeCondition(Scope{}, SegmentColumns());

    CHECK(condition.text.empty());
    CHECK(condition.binds.empty());
}

TEST_CASE("ScopeCondition_WhenSchemasHaveNamesAndWildcards_UsesEqualityAndLikeWithBinds")
{
    Scope scope;
    scope.schemas = Patterns("HR, APP_%");

    const SqlCondition condition = ScopeCondition(scope, SegmentColumns());

    CHECK(condition.text == "(s.owner = :sc_s0n OR s.owner LIKE :sc_s1n ESCAPE '\\')");
    CHECK(Binds(condition) == "sc_s0n=HR;sc_s1n=APP\\_%;");
}

TEST_CASE("ScopeCondition_WhenAQuotedNameHasAPercentSign_ComparesItAsIs")
{
    Scope scope;
    scope.objects = Patterns(R"("50%")");

    const SqlCondition condition = ScopeCondition(scope, SegmentColumns());

    CHECK(condition.text == "(s.segment_name = :sc_o0n)");
    CHECK(Binds(condition) == "sc_o0n=50%;");
}

TEST_CASE("ScopeCondition_WhenObjectsAreQualified_PairsEachSchemaWithItsName")
{
    Scope scope;
    scope.objects = Patterns("HR.EMPLOYEES, AUDIT_LOG");

    const SqlCondition condition = ScopeCondition(scope, SegmentColumns());

    CHECK(condition.text == "((s.owner = :sc_o0o AND s.segment_name = :sc_o0n) OR s.segment_name = :sc_o1n)");
    CHECK(Binds(condition) == "sc_o0o=HR;sc_o0n=EMPLOYEES;sc_o1n=AUDIT_LOG;");
}

TEST_CASE("ScopeCondition_WhenEveryFieldIsSet_JoinsThemWithAnd")
{
    Scope scope;
    scope.schemas = Patterns("APP_%", false);
    scope.tablespaces = Patterns("USERS", false);
    scope.objects = Patterns("ORDERS_%");
    scope.excludedObjects = Patterns("%_ARCH, HR.TMP_%");
    scope.objectTypes = {"TABLE", "INDEX"};

    const SqlCondition condition = ScopeCondition(scope, SegmentColumns());

    CHECK(condition.text == "(s.owner LIKE :sc_s0n ESCAPE '\\') AND (s.tablespace_name = :sc_t0n) AND "
                            "(s.segment_name LIKE :sc_o0n ESCAPE '\\') AND "
                            "NOT (s.segment_name LIKE :sc_x0n ESCAPE '\\' OR "
                            "(s.owner = :sc_x1o AND s.segment_name LIKE :sc_x1n ESCAPE '\\')) AND "
                            "s.segment_type IN (:sc_y0, :sc_y1)");
    CHECK(Binds(condition) == "sc_s0n=APP\\_%;sc_t0n=USERS;sc_o0n=ORDERS\\_%;sc_x0n=%\\_ARCH;sc_x1o=HR;"
                              "sc_x1n=TMP\\_%;sc_y0=TABLE;sc_y1=INDEX;");
}

TEST_CASE("ScopeCondition_WhenAFieldHasNoColumn_Throws")
{
    Scope scope;
    scope.tablespaces = Patterns("USERS", false);

    CHECK_THROWS_AS(static_cast<void>(ScopeCondition(scope, ScopeColumns{"u.username", "", "", ""})),
                    std::logic_error);
}

TEST_CASE("ScopeCondition_WhenAFieldWithoutColumnIsEmpty_ReturnsTheOthers")
{
    Scope scope;
    scope.schemas = Patterns("HR", false);

    const SqlCondition condition = ScopeCondition(scope, ScopeColumns{"u.username", "", "", ""});

    CHECK(condition.text == "(u.username = :sc_s0n)");
}

TEST_CASE("PatternCondition_WhenThePatternIsQualified_UsesThePrefixForItsBinds")
{
    const SqlCondition condition =
        PatternCondition(Patterns("APP_%.ORDERS").at(0), "o.owner", "o.object_name", "pv");

    CHECK(condition.text == "(o.owner LIKE :pvo ESCAPE '\\' AND o.object_name = :pvn)");
    CHECK(Binds(condition) == "pvo=APP\\_%;pvn=ORDERS;");
}

TEST_CASE("PatternCondition_WhenThereIsNoOwnerColumn_UsesTheNameOnly")
{
    const SqlCondition condition =
        PatternCondition(Patterns("USERS", false).at(0), "", "t.tablespace_name", "pv");

    CHECK(condition.text == "t.tablespace_name = :pvn");
}

// The description.

TEST_CASE("DescribeScope_WhenFieldsAreSet_WritesOneLinePerFieldAsTyped")
{
    Scope scope;
    scope.schemas = Patterns("hr, App_%", false);
    scope.excludedObjects = Patterns("%_arch");
    scope.objectTypes = {"TABLE", "INDEX"};

    const std::vector<std::string> lines = DescribeScope(scope);

    REQUIRE(lines.size() == 3);
    CHECK(lines.at(0) == "Schemas: hr, App_%");
    CHECK(lines.at(1) == "Excluded objects: %_arch");
    CHECK(lines.at(2) == "Types: TABLE, INDEX");
}

TEST_CASE("DescribeScope_WhenTheScopeIsEmpty_WritesNothing")
{
    CHECK(DescribeScope(Scope{}).empty());
}
