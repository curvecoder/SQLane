#include "OpenEditor/LineSplitter.h"

#include <doctest/doctest.h>

#include <string>
#include <string_view>

namespace {

using OpenEditor::LineSplitter;

// Every line of text as "[line]", followed by "+" when a line break ended it.
std::wstring Lines(std::wstring_view text)
{
    std::wstring lines;
    LineSplitter splitter(text);
    while (const auto line = splitter.Next()) {
        lines += L'[';
        lines += line->text;
        lines += line->broken ? L"]+" : L"]";
    }
    return lines;
}

} // namespace

TEST_CASE("Next_WhenTextHasNoLineBreak_ReturnsTheWholeTextUnbroken")
{
    CHECK(Lines(L"abc") == L"[abc]");
}

TEST_CASE("Next_WhenLinesEndWithCrLf_SplitsThemAndMarksThemBroken")
{
    CHECK(Lines(L"ab\r\ncd") == L"[ab]+[cd]");
}

TEST_CASE("Next_WhenALoneCrOrLfEndsALine_SplitsThere")
{
    CHECK(Lines(L"a\rb\nc") == L"[a]+[b]+[c]");
    CHECK(Lines(L"\n\r") == L"[]+[]+");
}

TEST_CASE("Next_WhenTextEndsWithALineBreak_HasNoEmptyLastLine")
{
    CHECK(Lines(L"a\n") == L"[a]+");
    CHECK(Lines(L"a\r\n") == L"[a]+");
    CHECK(Lines(L"a\r") == L"[a]+");
}

TEST_CASE("Next_WhenLineBreaksFollowEachOther_ReturnsEmptyBrokenLines")
{
    CHECK(Lines(L"a\n\n\r\nb") == L"[a]+[]+[]+[b]");
}

TEST_CASE("Next_WhenTextIsEmpty_ReturnsNothing")
{
    CHECK(Lines(L"").empty());
}

TEST_CASE("Next_AfterTheLastLine_KeepsReturningNothing")
{
    LineSplitter splitter(L"a");

    CHECK(splitter.Next().has_value());
    CHECK_FALSE(splitter.Next().has_value());
    CHECK_FALSE(splitter.Next().has_value());
}
