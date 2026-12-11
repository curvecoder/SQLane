#include "OpenEditor/LineStatusMap.h"
#include "OpenEditor/SequenceId.h"

#include <doctest/doctest.h>

#include <stdexcept>
#include <type_traits>

using OpenEditor::LineStatus;
using OpenEditor::LineStatusMap;
using OpenEditor::Sequence;
using OpenEditor::SequenceId;

namespace {

constexpr const char* OutOfRangeMessage = "invalid vector<T> subscript, class::object = LineStatusMap";

bool IsUntouched(const LineStatus& status)
{
    return !status.syntaxError && status.beginCounter == 0 && status.endCounter == 0 && status.level == 0 &&
           !status.unparsed && !status.unparsedBoundary;
}

} // namespace

TEST_CASE("LineStatus_WhenCreated_SaysNothingAboutTheLine")
{
    const LineStatus status;

    CHECK(IsUntouched(status));
}

TEST_CASE("LineStatusMap_WhenGivenNothing_CoversNoLine")
{
    const LineStatusMap map;

    CHECK(map.GetBaseLine() == -1);
    CHECK(map.GetLineCount() == 0);
    CHECK_THROWS_WITH_AS(static_cast<void>(map.At(-1)), OutOfRangeMessage, std::out_of_range);
    CHECK_THROWS_WITH_AS(static_cast<void>(map.At(0)), OutOfRangeMessage, std::out_of_range);
}

TEST_CASE("Reset_WhenGivenAWindow_CoversItsLinesWithUntouchedStatuses")
{
    LineStatusMap map;

    map.Reset({10, 3});

    CHECK(map.GetBaseLine() == 10);
    CHECK(map.GetLineCount() == 3);
    CHECK(IsUntouched(map.At(10)));
    CHECK(IsUntouched(map.At(12)));
}

TEST_CASE("At_WhenOutsideTheWindow_ThrowsOutOfRange")
{
    LineStatusMap map;
    map.Reset({10, 3});
    const LineStatusMap& view = map;

    CHECK_THROWS_WITH_AS(static_cast<void>(map.At(9)), OutOfRangeMessage, std::out_of_range);
    CHECK_THROWS_WITH_AS(static_cast<void>(map.At(13)), OutOfRangeMessage, std::out_of_range);
    CHECK_THROWS_WITH_AS(static_cast<void>(view.At(9)), OutOfRangeMessage, std::out_of_range);
    CHECK_THROWS_WITH_AS(static_cast<void>(view.At(13)), OutOfRangeMessage, std::out_of_range);
}

TEST_CASE("At_WhenWritten_KeepsTheStatusOfThatLineOnly")
{
    LineStatusMap map;
    map.Reset({10, 3});

    map.At(11).level = 2;
    map.At(11).syntaxError = true;
    map.At(12).unparsed = true;
    map.At(12).unparsedBoundary = true;

    const LineStatusMap& view = map;
    CHECK(IsUntouched(view.At(10)));
    CHECK(view.At(11).level == 2);
    CHECK(view.At(11).syntaxError);
    CHECK_FALSE(view.At(11).unparsed);
    CHECK(view.At(12).unparsed);
    CHECK(view.At(12).unparsedBoundary);
}

TEST_CASE("Reset_WhenStatusesWereWritten_StartsAgainFromUntouchedStatuses")
{
    LineStatusMap map;
    map.Reset({10, 3});
    map.At(11).beginCounter = 4;
    map.At(11).endCounter = 5;

    map.Reset({11, 2});

    CHECK(map.GetBaseLine() == 11);
    CHECK(map.GetLineCount() == 2);
    CHECK(IsUntouched(map.At(11)));
    CHECK(IsUntouched(map.At(12)));
    CHECK_THROWS_AS(static_cast<void>(map.At(10)), std::out_of_range);
}

TEST_CASE("IsSameProviderAction_WhenNothingWasSet_MatchesNoProviderAndNoStamp")
{
    const LineStatusMap map;
    const Sequence stamps;

    CHECK(map.IsSameProviderAction(nullptr, SequenceId()));
    CHECK_FALSE(map.IsSameProviderAction(nullptr, stamps));
}

TEST_CASE("IsSameProviderAction_WhenSet_MatchesOnlyTheSameProviderAndStamp")
{
    LineStatusMap map;
    Sequence stamps;
    const int provider = 0;
    const int other = 0;

    map.SetProviderAction(&provider, stamps);

    CHECK(map.IsSameProviderAction(&provider, stamps));
    CHECK_FALSE(map.IsSameProviderAction(&other, stamps));
    ++stamps;
    CHECK_FALSE(map.IsSameProviderAction(&provider, stamps));
}

TEST_CASE("Reset_WhenAProviderActionWasSet_KeepsIt")
{
    LineStatusMap map;
    const Sequence stamps;
    const int provider = 0;
    map.SetProviderAction(&provider, stamps);

    map.Reset({0, 1});

    CHECK(map.IsSameProviderAction(&provider, stamps));
}

TEST_CASE("LineStatusMap_WhenCopied_IsRefusedAtCompileTime")
{
    CHECK_FALSE(std::is_copy_constructible_v<LineStatusMap>);
    CHECK_FALSE(std::is_copy_assignable_v<LineStatusMap>);
}
