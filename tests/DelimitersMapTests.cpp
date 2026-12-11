#include "OpenEditor/DelimitersMap.h"

#include <doctest/doctest.h>

using OpenEditor::DelimitersMap;

TEST_CASE("Constructor_WhenGivenNothing_HasNoDelimiterAtAll")
{
    const DelimitersMap map;

    CHECK_FALSE(map.Contains(L' '));
    CHECK_FALSE(map.Contains(L'\t'));
    CHECK_FALSE(map.Contains(L','));
}

TEST_CASE("Constructor_WhenGivenCharacters_MakesThemAndTheFourBlanksDelimiters")
{
    const DelimitersMap map(L",(");

    CHECK(map.Contains(L','));
    CHECK(map.Contains(L'('));
    CHECK(map.Contains(L' '));
    CHECK(map.Contains(L'\t'));
    CHECK(map.Contains(L'\n'));
    CHECK(map.Contains(L'\r'));
    CHECK_FALSE(map.Contains(L'a'));
    CHECK_FALSE(map.Contains(L')'));
    CHECK_FALSE(map.Contains(0U));
}

TEST_CASE("Constructor_WhenGivenCharactersAbove255_MakesThemDelimiters")
{
    const DelimitersMap map(L"\u00E9\u20AC");

    CHECK(map.Contains(0xE9U));
    CHECK(map.Contains(0x20ACU));
    CHECK_FALSE(map.Contains(0xC3U));
    CHECK_FALSE(map.Contains(0x20ADU));
}

TEST_CASE("Set_WhenCalledAgain_ReplacesThePreviousCharacters")
{
    DelimitersMap map(L",\u20AC");

    map.Set(L"+");

    CHECK(map.Contains(L'+'));
    CHECK(map.Contains(L' '));
    CHECK_FALSE(map.Contains(L','));
    CHECK_FALSE(map.Contains(0x20ACU));
}

TEST_CASE("Set_WhenGivenAnEmptyString_KeepsOnlyTheFourBlanks")
{
    DelimitersMap map(L",");

    map.Set(L"");

    CHECK(map.Contains(L' '));
    CHECK(map.Contains(L'\r'));
    CHECK_FALSE(map.Contains(L','));
}

TEST_CASE("Add_WhenGivenACharacter_MakesItADelimiter")
{
    DelimitersMap map(L",");

    map.Add(0);
    map.Add(0x20AC);

    CHECK(map.Contains(0U));
    CHECK(map.Contains(0x20ACU));
    CHECK(map.Contains(L','));
}

TEST_CASE("Contains_WhenGivenANegativeCharConvertedToUnsigned_FindsNothing")
{
    // TextOutputInMEM::TrimRight looks up plain chars, which arrive here sign-extended.
    const DelimitersMap map(L"\u00E9");

    CHECK(map.Contains(0xE9U));
    CHECK_FALSE(map.Contains(static_cast<unsigned int>(static_cast<int>(static_cast<signed char>(0xE9)))));
}
