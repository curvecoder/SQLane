#include "OpenEditor/DelimitersMap.h"
#include "OpenEditor/WordBounds.h"

#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <string_view>

using OpenEditor::DelimiterRun;
using OpenEditor::DelimitersMap;
using OpenEditor::IndexSpan;
using OpenEditor::WordBounds;

namespace {

// The literals the tests pass end with a null character, as the editor's line buffers do.
class WordBoundsFixture {
public:
    WordBoundsFixture() : m_delimiters(L"(),;.+=") {}

    [[nodiscard]] WordBounds On(std::wstring_view line) const { return {line, m_delimiters}; }

    [[nodiscard]] std::string WordAt(std::wstring_view line, int index) const
    {
        return Text(On(line).WordAt(index));
    }

    [[nodiscard]] std::string RunAt(std::wstring_view line, int index) const
    {
        return Text(On(line).RunAroundDelimiter(index));
    }

private:
    [[nodiscard]] static std::string Text(const std::optional<IndexSpan>& span)
    {
        if (!span) {
            return "none";
        }
        return std::to_string(span->start) + ".." + std::to_string(span->end);
    }

    DelimitersMap m_delimiters;
};

} // namespace

TEST_CASE_FIXTURE(WordBoundsFixture, "AfterBlanks_WhenBlanksFollow_ReturnsTheIndexAfterThem")
{
    CHECK(On(L"  \tab").AfterBlanks(0) == 3);
    CHECK(On(L"ab").AfterBlanks(0) == 0);
    CHECK(On(L"ab  ").AfterBlanks(2) == 4);
}

TEST_CASE_FIXTURE(WordBoundsFixture, "NextWordStart_WhenOnAWord_ReturnsTheStartOfTheNextWord")
{
    CHECK(On(L"abc  def").NextWordStart(0, DelimiterRun::Single) == 5);
    CHECK(On(L"abc  def").NextWordStart(1, DelimiterRun::Single) == 5);
    CHECK(On(L"abc(d").NextWordStart(0, DelimiterRun::Single) == 3);
    CHECK(On(L"abc").NextWordStart(1, DelimiterRun::Single) == 3);
}

TEST_CASE_FIXTURE(WordBoundsFixture, "NextWordStart_WhenOnBlanks_StopsAfterThem")
{
    CHECK(On(L"abc  def").NextWordStart(3, DelimiterRun::Single) == 5);
    CHECK(On(L"abc  def").NextWordStart(3, DelimiterRun::Whole) == 5);
}

TEST_CASE_FIXTURE(WordBoundsFixture, "NextWordStart_WhenOnDelimiters_CrossesOneOrAllThenTheBlanks")
{
    CHECK(On(L"a+=b").NextWordStart(1, DelimiterRun::Single) == 2);
    CHECK(On(L"a+=b").NextWordStart(1, DelimiterRun::Whole) == 3);
    CHECK(On(L"a+ b").NextWordStart(1, DelimiterRun::Single) == 3);
    CHECK(On(L"a+= b").NextWordStart(1, DelimiterRun::Whole) == 4);
}

TEST_CASE_FIXTURE(WordBoundsFixture, "NextWordStart_WhenAtTheEnd_StaysThere")
{
    CHECK(On(L"abc").NextWordStart(3, DelimiterRun::Single) == 3);
    CHECK(On(L"").NextWordStart(0, DelimiterRun::Whole) == 0);
}

TEST_CASE_FIXTURE(WordBoundsFixture, "PreviousWordStart_WhenOnAWord_ReturnsItsStart")
{
    CHECK(On(L"abc def").PreviousWordStart(6, DelimiterRun::Single) == 4);
    CHECK(On(L"abc def").PreviousWordStart(4, DelimiterRun::Single) == 4);
    CHECK(On(L"abc").PreviousWordStart(0, DelimiterRun::Single) == 0);
}

TEST_CASE_FIXTURE(WordBoundsFixture, "PreviousWordStart_WhenOnBlanks_ReturnsTheStartOfTheWordBefore")
{
    CHECK(On(L"abc def").PreviousWordStart(3, DelimiterRun::Single) == 0);
    CHECK(On(L"  abc").PreviousWordStart(1, DelimiterRun::Single) == 0);
}

TEST_CASE_FIXTURE(WordBoundsFixture, "PreviousWordStart_WhenOnDelimiters_CrossesOneOrAll")
{
    CHECK(On(L"a+=b").PreviousWordStart(2, DelimiterRun::Single) == 2);
    CHECK(On(L"a+=b").PreviousWordStart(2, DelimiterRun::Whole) == 1);
    CHECK(On(L"a += b").PreviousWordStart(4, DelimiterRun::Whole) == 2);
}

TEST_CASE_FIXTURE(WordBoundsFixture, "PreviousWordStart_WhenFromTheEndOfTheLine_ReadsTheNullAsALetter")
{
    CHECK(On(L"abc def").PreviousWordStart(7, DelimiterRun::Single) == 4);
    CHECK(On(L"abc  ").PreviousWordStart(5, DelimiterRun::Single) == 5);
    CHECK(On(L"abc;").PreviousWordStart(4, DelimiterRun::Single) == 4);
    CHECK(On(L"").PreviousWordStart(0, DelimiterRun::Single) == 0);
}

TEST_CASE_FIXTURE(WordBoundsFixture, "WordAt_WhenOnAWord_ReturnsTheWord")
{
    CHECK(WordAt(L"abc def", 0) == "0..3");
    CHECK(WordAt(L"abc def", 4) == "4..7");
    CHECK(WordAt(L"abc def", 5) == "4..7");
    CHECK(WordAt(L"a+bc", 2) == "2..4");
}

TEST_CASE_FIXTURE(WordBoundsFixture, "WordAt_WhenRightAfterAWord_ReturnsThatWord")
{
    CHECK(WordAt(L"abc def", 3) == "0..3");
    CHECK(WordAt(L"abc def", 7) == "4..7");
}

TEST_CASE_FIXTURE(WordBoundsFixture, "WordAt_WhenOnADelimiter_ReturnsTheDelimiterAlone")
{
    CHECK(WordAt(L"a+=b", 1) == "1..2");
    CHECK(WordAt(L"a+ b", 2) == "1..2");
    CHECK(WordAt(L"a;", 2) == "1..2");
}

TEST_CASE_FIXTURE(WordBoundsFixture, "WordAt_WhenAmongBlanksOrOnAnEmptyLine_ReturnsNothing")
{
    CHECK(WordAt(L"", 0) == "none");
    CHECK(WordAt(L"  ab", 0) == "none");
    CHECK(WordAt(L"ab  ", 4) == "none");
    CHECK(WordAt(L"ab  cd", 3) == "none");
}

TEST_CASE_FIXTURE(WordBoundsFixture, "RunAroundDelimiter_WhenOnBlanksAfterBlanks_ReturnsTheBlanks")
{
    CHECK(RunAt(L"ab   cd", 3) == "2..5");
    CHECK(RunAt(L"  ab", 0) == "0..2");
    CHECK(RunAt(L"a(  b", 3) == "2..4");
}

TEST_CASE_FIXTURE(WordBoundsFixture,
                  "RunAroundDelimiter_WhenOnAnotherDelimiter_ReturnsTheCharactersBetweenBlanks")
{
    CHECK(RunAt(L"a+b c", 1) == "0..3");
    CHECK(RunAt(L"x (a) y", 2) == "2..5");
}

TEST_CASE_FIXTURE(WordBoundsFixture,
                  "RunAroundDelimiter_WhenPastTheEndOfALineEndingWithBlanks_ReturnsTheLastBlanks")
{
    CHECK(RunAt(L"ab  ", 9) == "2..4");
    CHECK(RunAt(L"ab", 5) == "none");
}

TEST_CASE_FIXTURE(WordBoundsFixture, "RunAroundDelimiter_WhenOnABlankAfterAWordOrOnALetter_ReturnsNothing")
{
    CHECK(RunAt(L"ab cd", 2) == "none");
    CHECK(RunAt(L"ab cd", 0) == "none");
    CHECK(RunAt(L"", 0) == "none");
}
