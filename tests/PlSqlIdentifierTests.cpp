#include "Common/PlSqlIdentifier.h"

#include <doctest/doctest.h>

using Common::PlsSql::SameIdentifier;

TEST_CASE("SameIdentifier_WhenUnquotedNamesDifferOnlyInCase_ReturnsTrue")
{
    CHECK(SameIdentifier(L"Foo", L"FOO"));
    CHECK(SameIdentifier(L"pkg_util", L"PKG_UTIL"));
}

TEST_CASE("SameIdentifier_WhenUnquotedNamesDiffer_ReturnsFalse")
{
    CHECK_FALSE(SameIdentifier(L"Foo", L"Bar"));
    CHECK_FALSE(SameIdentifier(L"Foo", L"Foo1"));
    CHECK_FALSE(SameIdentifier(L"", L"Foo"));
}

TEST_CASE("SameIdentifier_WhenAQuotedNameIsInUpperCase_MatchesTheUnquotedName")
{
    CHECK(SameIdentifier(L"\"FOO\"", L"foo"));
    CHECK(SameIdentifier(L"Foo", L"\"FOO\""));
}

TEST_CASE("SameIdentifier_WhenAQuotedNameHasLowerCaseLetters_DoesNotMatchTheUnquotedName")
{
    CHECK_FALSE(SameIdentifier(L"\"Foo\"", L"Foo"));
    CHECK_FALSE(SameIdentifier(L"foo", L"\"foo\""));
}

TEST_CASE("SameIdentifier_WhenBothNamesAreQuoted_ComparesThemAsWritten")
{
    CHECK(SameIdentifier(L"\"Foo\"", L"\"Foo\""));
    CHECK_FALSE(SameIdentifier(L"\"Foo\"", L"\"FOO\""));
}
