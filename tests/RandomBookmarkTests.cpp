#include "OpenEditor/RandomBookmark.h"
#include "OpenEditor/SequenceId.h"

#include <doctest/doctest.h>

#include <type_traits>
#include <vector>

using OpenEditor::MarkedLine;
using OpenEditor::RandomBookmark;
using OpenEditor::RandomBookmarkArray;
using OpenEditor::Sequence;
using OpenEditor::SequenceId;

namespace {

RandomBookmark Last()
{
    return RandomBookmark(static_cast<unsigned char>(9));
}

RandomBookmark PastTheLast()
{
    RandomBookmark bookmark = Last();
    ++bookmark;
    return bookmark;
}

} // namespace

TEST_CASE("RandomBookmark_WhenGivenNothing_IsTheFirstOne")
{
    const RandomBookmark bookmark;

    CHECK(bookmark.Valid());
    CHECK(bookmark.GetId() == 0);
}

TEST_CASE("RandomBookmark_WhenGivenANumber_KeepsIt")
{
    CHECK(RandomBookmark(static_cast<unsigned char>(4)).GetId() == 4);
    CHECK(Last().Valid());
    CHECK(Last().GetId() == 9);
}

TEST_CASE("RandomBookmark_WhenGivenTheRangeBounds_TakesTheirNumbers")
{
    CHECK(RandomBookmark(RandomBookmark::FIRST).GetId() == 0);
    CHECK(RandomBookmark(RandomBookmark::LAST).GetId() == 9);
}

TEST_CASE("Increment_WhenPastTheLastNumber_MakesTheBookmarkInvalid")
{
    const RandomBookmark bookmark = PastTheLast();

    CHECK_FALSE(bookmark.Valid());
    CHECK(bookmark.GetId() == 10);
}

TEST_CASE("Increment_WhenLoopingFromTheFirstWhileValid_VisitsTheTenNumbers")
{
    int count = 0;
    for (RandomBookmark bookmark(RandomBookmark::FIRST); bookmark.Valid(); ++bookmark) {
        CHECK(bookmark.GetId() == count);
        ++count;
    }

    CHECK(count == 10);
}

TEST_CASE("GetLine_WhenNothingWasSet_ReturnsMinusOneForEveryBookmark")
{
    const RandomBookmarkArray bookmarks;

    for (RandomBookmark bookmark(RandomBookmark::FIRST); bookmark.Valid(); ++bookmark) {
        CHECK(bookmarks.GetLine(bookmark) == -1);
    }
}

TEST_CASE("SetLine_WhenTheBookmarkIsValid_RecordsTheLineForThatBookmarkOnly")
{
    RandomBookmarkArray bookmarks;

    bookmarks.SetLine(RandomBookmark(static_cast<unsigned char>(3)), 42);
    bookmarks.SetLine(Last(), 7);

    CHECK(bookmarks.GetLine(RandomBookmark(static_cast<unsigned char>(3))) == 42);
    CHECK(bookmarks.GetLine(Last()) == 7);
    CHECK(bookmarks.GetLine(RandomBookmark()) == -1);
}

TEST_CASE("SetLine_WhenTheBookmarkIsInvalid_ChangesNothing")
{
    RandomBookmarkArray bookmarks;
    bookmarks.SetLine(Last(), 7);

    bookmarks.SetLine(PastTheLast(), 12);

    CHECK(bookmarks.GetLine(PastTheLast()) == -1);
    CHECK(bookmarks.GetLine(Last()) == 7);
}

TEST_CASE("Reset_WhenLinesWereSet_ForgetsThemButKeepsTheStamp")
{
    RandomBookmarkArray bookmarks;
    Sequence stamps;
    ++stamps;
    bookmarks.SetActionNumber(stamps);
    bookmarks.SetLine(RandomBookmark(), 5);

    bookmarks.Reset();

    CHECK(bookmarks.GetLine(RandomBookmark()) == -1);
    CHECK(bookmarks.GetActionId() == stamps);
}

TEST_CASE("SetActionNumber_WhenTheSourceAdvancesAfterwards_KeepsTheStampItWasGiven")
{
    RandomBookmarkArray bookmarks;
    Sequence stamps;

    CHECK(bookmarks.GetActionId() == SequenceId());
    bookmarks.SetActionNumber(stamps);
    ++stamps;

    CHECK(bookmarks.GetActionId().ToUInt() == 1000U);
    CHECK(bookmarks.GetActionId() != stamps);
}

TEST_CASE("RandomBookmarkArray_WhenCopied_IsRefusedAtCompileTime")
{
    CHECK_FALSE(std::is_copy_constructible_v<RandomBookmarkArray>);
    CHECK_FALSE(std::is_copy_assignable_v<RandomBookmarkArray>);
    CHECK(std::is_copy_constructible_v<RandomBookmark>);
}

TEST_CASE("GetMarkedLines_WhenNothingWasSet_IsEmpty")
{
    const RandomBookmarkArray bookmarks;

    CHECK(bookmarks.GetMarkedLines().empty());
}

TEST_CASE("GetMarkedLines_WhenOnlyTheLastNumberIsSet_ReturnsIt")
{
    RandomBookmarkArray bookmarks;
    bookmarks.SetLine(Last(), 41);

    const std::vector<MarkedLine> marked = bookmarks.GetMarkedLines();

    REQUIRE(marked.size() == 1);
    CHECK(marked.at(0).id == 9);
    CHECK(marked.at(0).line == 41);
}

TEST_CASE("GetMarkedLines_WhenSeveralNumbersAreSet_ReturnsThemByNumberWithTheirLines")
{
    RandomBookmarkArray bookmarks;
    bookmarks.SetLine(Last(), 2);
    bookmarks.SetLine(RandomBookmark(static_cast<unsigned char>(1)), 30);
    bookmarks.SetLine(RandomBookmark(), 0);

    const std::vector<MarkedLine> marked = bookmarks.GetMarkedLines();

    REQUIRE(marked.size() == 3);
    CHECK(marked.at(0).id == 0);
    CHECK(marked.at(0).line == 0);
    CHECK(marked.at(1).id == 1);
    CHECK(marked.at(1).line == 30);
    CHECK(marked.at(2).id == 9);
    CHECK(marked.at(2).line == 2);
}
