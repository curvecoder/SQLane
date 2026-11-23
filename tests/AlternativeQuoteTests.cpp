#include "Common/AlternativeQuote.h"

#include <doctest/doctest.h>

using Common::q_closer_for;

TEST_CASE("q_closer_for_WhenOpenIsABracket_ReturnsTheMatchingBracket")
{
    CHECK(q_closer_for(L'[') == L']');
    CHECK(q_closer_for(L'{') == L'}');
    CHECK(q_closer_for(L'(') == L')');
    CHECK(q_closer_for(L'<') == L'>');
    CHECK(q_closer_for('[') == ']');
    CHECK(q_closer_for('<') == '>');
}

TEST_CASE("q_closer_for_WhenOpenIsAClosingBracket_ReturnsItself")
{
    CHECK(q_closer_for(L']') == L']');
    CHECK(q_closer_for('>') == '>');
}

TEST_CASE("q_closer_for_WhenOpenIsAQuoteOrABlank_ReturnsZero")
{
    CHECK(q_closer_for(L'\'') == L'\0');
    CHECK(q_closer_for(L' ') == L'\0');
    CHECK(q_closer_for(L'\t') == L'\0');
    CHECK(q_closer_for(L'\n') == L'\0');
    CHECK(q_closer_for('\'') == '\0');
    CHECK(q_closer_for(' ') == '\0');
}

TEST_CASE("q_closer_for_WhenOpenIsAnyOtherCharacter_ReturnsIt")
{
    CHECK(q_closer_for(L'!') == L'!');
    CHECK(q_closer_for(L'#') == L'#');
    CHECK(q_closer_for(L'"') == L'"');
    CHECK(q_closer_for('x') == 'x');
}

TEST_CASE("q_closer_for_WhenANarrowByteIsAboveAscii_ReturnsTheSameByte")
{
    const char accented = static_cast<char>(0xE9);

    CHECK(q_closer_for(accented) == accented);
}
