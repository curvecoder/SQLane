#include "OpenEditor/LineTransforms.h"

#include <doctest/doctest.h>

#include <string>

using OpenEditor::Capitalize;
using OpenEditor::CollapseSpaces;
using OpenEditor::InvertCase;
using OpenEditor::JustifyCenter;
using OpenEditor::JustifyLeft;
using OpenEditor::JustifyRight;
using OpenEditor::ToLowerCase;
using OpenEditor::ToUpperCase;
using OpenEditor::TrimLeadingBlanks;
using OpenEditor::TrimTrailingBlanks;

TEST_CASE("ToLowerCase_WhenTextMixesCase_LowersEveryLetter")
{
    CHECK(ToLowerCase(L"SeLeCt 1, X_Y") == L"select 1, x_y");
    CHECK(ToLowerCase(L"").empty());
}

TEST_CASE("ToUpperCase_WhenTextMixesCase_RaisesEveryLetter")
{
    CHECK(ToUpperCase(L"SeLeCt 1, x_y") == L"SELECT 1, X_Y");
    CHECK(ToUpperCase(L"").empty());
}

TEST_CASE("Capitalize_WhenLettersFollowOtherCharacters_RaisesTheFirstLetterOfEachWord")
{
    CHECK(Capitalize(L"hELLO wORLD_x1y") == L"Hello World_X1Y");
    CHECK(Capitalize(L"  a") == L"  A");
}

TEST_CASE("Capitalize_WhenTextIsEmpty_ReturnsEmpty")
{
    CHECK(Capitalize(L"").empty());
}

TEST_CASE("InvertCase_WhenTextMixesCase_SwapsTheCaseOfEachLetter")
{
    CHECK(InvertCase(L"Select x_Y 1") == L"sELECT X_y 1");
}

TEST_CASE("JustifyLeft_WhenTextHasLeadingBlanks_MovesThemToTheEnd")
{
    CHECK(JustifyLeft(L"  ab c") == L"ab c  ");
    CHECK(JustifyLeft(L"\t ab") == L"ab  ");
    CHECK(JustifyLeft(L"ab ") == L"ab ");
}

TEST_CASE("JustifyLeft_WhenTextHoldsBlanksOnly_ReturnsItAsIs")
{
    CHECK(JustifyLeft(L" \t ") == L" \t ");
    CHECK(JustifyLeft(L"").empty());
}

TEST_CASE("JustifyCenter_WhenTextIsShorterThanWidth_CentresItWithTheExtraColumnOnTheRight")
{
    CHECK(JustifyCenter(L"ab", 6) == L"  ab  ");
    CHECK(JustifyCenter(L"ab", 5) == L" ab  ");
    CHECK(JustifyCenter(L"  ab c ", 9) == L"  ab c   ");
    CHECK(JustifyCenter(L"\tab", 4) == L" ab ");
}

TEST_CASE("JustifyCenter_WhenTextFillsTheWidth_ReturnsItTrimmedAndPadded")
{
    CHECK(JustifyCenter(L"abcd", 4) == L"abcd");
    CHECK(JustifyCenter(L" abc", 4) == L"abc ");
}

TEST_CASE("JustifyCenter_WhenTextHoldsBlanksOnly_ReturnsWidthSpaces")
{
    CHECK(JustifyCenter(L"   ", 5) == L"     ");
    CHECK(JustifyCenter(L"", 3) == L"   ");
}

TEST_CASE("JustifyCenter_WhenTextIsWiderThanWidth_ReturnsItTrimmed")
{
    CHECK(JustifyCenter(L" abc ", 2) == L"abc");
    CHECK(JustifyCenter(L"    ", 2) == L"    ");
}

TEST_CASE("JustifyRight_WhenTextHasTrailingBlanks_MovesThemToTheFront")
{
    CHECK(JustifyRight(L"ab  ", 4) == L"  ab");
    CHECK(JustifyRight(L"a \t", 2) == L"  a");
}

TEST_CASE("JustifyRight_WhenTextIsShorterThanWidth_PadsItOnTheLeft")
{
    CHECK(JustifyRight(L"ab ", 6) == L"    ab");
    CHECK(JustifyRight(L"ab", 3) == L" ab");
}

TEST_CASE("JustifyRight_WhenTextIsWiderThanWidth_KeepsItsLength")
{
    CHECK(JustifyRight(L"abc", 2) == L"abc");
    CHECK(JustifyRight(L" abc", 0) == L" abc");
}

TEST_CASE("JustifyRight_WhenTextHoldsBlanksOnly_PadsItToWidth")
{
    CHECK(JustifyRight(L"  ", 4) == L"    ");
    CHECK(JustifyRight(L"\t", 2) == L" \t");
    CHECK(JustifyRight(L"", 0).empty());
}

TEST_CASE("TrimLeadingBlanks_WhenTextStartsWithBlanks_RemovesThem")
{
    CHECK(TrimLeadingBlanks(L" \tab ") == L"ab ");
    CHECK(TrimLeadingBlanks(L"ab") == L"ab");
}

TEST_CASE("TrimLeadingBlanks_WhenTextHoldsBlanksOnly_ReturnsEmpty")
{
    CHECK(TrimLeadingBlanks(L" \t ").empty());
    CHECK(TrimLeadingBlanks(L"").empty());
}

TEST_CASE("TrimTrailingBlanks_WhenTextEndsWithBlanks_RemovesThem")
{
    CHECK(TrimTrailingBlanks(L" ab \t") == L" ab");
    CHECK(TrimTrailingBlanks(L"ab") == L"ab");
}

TEST_CASE("TrimTrailingBlanks_WhenTextHoldsBlanksOnly_ReturnsEmpty")
{
    CHECK(TrimTrailingBlanks(L"\t  ").empty());
    CHECK(TrimTrailingBlanks(L"").empty());
}

TEST_CASE("CollapseSpaces_WhenInnerRunsOfSpaces_KeepsTheFirstCharacterOfEach")
{
    CHECK(CollapseSpaces(L"  a   b \t c  ") == L"  a b c");
    CHECK(CollapseSpaces(L"a\t  b") == L"a\tb");
    CHECK(CollapseSpaces(L"\t a  b") == L"\t a b");
}

TEST_CASE("CollapseSpaces_WhenTextHasNoInnerRun_RemovesOnlyTheTrailingBlanks")
{
    CHECK(CollapseSpaces(L"a b ") == L"a b");
    CHECK(CollapseSpaces(L"ab") == L"ab");
}

TEST_CASE("CollapseSpaces_WhenOnlyWhiteSpaceOtherThanBlanksRemains_KeepsIt")
{
    CHECK(CollapseSpaces(L" \v ") == L" \v");
}

TEST_CASE("CollapseSpaces_WhenTextHoldsBlanksOnly_ReturnsEmpty")
{
    CHECK(CollapseSpaces(L" \t ").empty());
    CHECK(CollapseSpaces(L"").empty());
}
