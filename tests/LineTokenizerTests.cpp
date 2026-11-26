#include "OpenEditor/DelimitersMap.h"
#include "OpenEditor/LineTokenizer.h"

#include <doctest/doctest.h>

#include <string>
#include <string_view>

namespace {

using OpenEditor::DelimitersMap;
using OpenEditor::LineTokenizer;

// The marks the editor draws for visible whitespace: '_' for a plain space, '.' for the middle dot of a
// space and '>' for the guillemet of a tab.
char Mark(wchar_t ch)
{
    switch (ch) {
    case 32:
        return '_';
    case 183:
        return '.';
    case 187:
        return '>';
    default:
        return static_cast<char>(ch);
    }
}

std::string Render(std::wstring_view text)
{
    std::string rendered;
    for (const wchar_t ch : text) {
        rendered += Mark(ch);
    }
    return rendered;
}

// Each piece the tokenizer hands out, as text@column, separated by a blank.
std::string Scan(LineTokenizer& tokenizer, const std::wstring& line)
{
    std::string pieces;
    tokenizer.StartScan(line.c_str(), static_cast<int>(line.size()));
    while (!tokenizer.Eol()) {
        const LineTokenizer::Piece piece = tokenizer.GetCurrentWord();
        pieces += (pieces.empty() ? "" : " ") + Render(piece.text) + "@" + std::to_string(piece.column);
        tokenizer.Next();
    }
    return pieces;
}

} // namespace

TEST_CASE("Scan_WhenWhitespaceIsHidden_HandsOutWordsAndDelimitersAtTheirColumns")
{
    LineTokenizer tokenizer(false, 4, DelimitersMap(L",("));

    CHECK(Scan(tokenizer, L"  ab,c(d  e") == "ab@2 ,@4 c@5 (@6 d@7 e@10");
    CHECK(Scan(tokenizer, L"a,,b") == "a@0 ,@1 ,@2 b@3");
}

TEST_CASE("Scan_WhenTheLineHasTabs_CountsColumnsToTheNextTabStop")
{
    LineTokenizer tokenizer(false, 4, DelimitersMap(L","));

    CHECK(Scan(tokenizer, L"\ta\tb") == "a@4 b@8");
    CHECK(Scan(tokenizer, L"abcd\te") == "abcd@0 e@8");
}

TEST_CASE("Scan_WhenTheLineIsEmptyOrBlank_HandsOutNothing")
{
    LineTokenizer tokenizer(false, 4, DelimitersMap(L","));

    CHECK(Scan(tokenizer, L"").empty());
    CHECK(Scan(tokenizer, L" \t ").empty());
}

TEST_CASE("Scan_WhenWhitespaceIsShown_HandsOutBlankRunsWithTheirMarks")
{
    LineTokenizer tokenizer(true, 4, DelimitersMap(L","));

    CHECK(Scan(tokenizer, L"a \tb") == "a@0 .>_@1 b@4");
    CHECK(Scan(tokenizer, L"  a") == "..@0 a@2");
    CHECK(Scan(tokenizer, L"abc\tx") == "abc@0 >@3 x@4");
}

TEST_CASE("Scan_WhenSpacesAreProcessed_HandsOutBlankRunsAsPlainSpaces")
{
    LineTokenizer tokenizer(false, 4, DelimitersMap(L","));
    tokenizer.EnableProcessSpaces(true);

    CHECK(Scan(tokenizer, L" a \tb") == "_@0 a@1 __@2 b@4");
}

TEST_CASE("Scan_WhenTheBlanksAreNotDelimiters_RunsAWordThroughThem")
{
    LineTokenizer tokenizer(false, 4, DelimitersMap());

    CHECK(Scan(tokenizer, L"ab cd") == "ab_cd@0");
}

TEST_CASE("IsSpace_WhenOnABlankRun_ReturnsTrue")
{
    LineTokenizer tokenizer(true, 4, DelimitersMap(L","));
    const std::wstring line = L"a b";
    tokenizer.StartScan(line.c_str(), static_cast<int>(line.size()));

    CHECK_FALSE(tokenizer.IsSpace());
    CHECK(tokenizer.Next());
    CHECK(tokenizer.IsSpace());
    CHECK(tokenizer.Next());
    CHECK_FALSE(tokenizer.IsSpace());
    CHECK_FALSE(tokenizer.Next());
    CHECK(tokenizer.Eol());
}
