#include "SqlValues/TimeZoneOffsetParser.h"

#include <doctest/doctest.h>

#include <optional>

using SqlValues::ParseTimeZoneOffset;
using SqlValues::TimeZoneOffset;

namespace {

bool HasOffset(const std::optional<TimeZoneOffset>& offset, int hours, int minutes)
{
    return offset.has_value() && offset->hours == hours && offset->minutes == minutes;
}

} // namespace

TEST_CASE("ParseTimeZoneOffset_WhenOffsetIsPositive_ReturnsHoursAndMinutes")
{
    CHECK(HasOffset(ParseTimeZoneOffset("+05:45"), 5, 45));
    CHECK(HasOffset(ParseTimeZoneOffset("+14:00"), 14, 0));
}

TEST_CASE("ParseTimeZoneOffset_WhenOffsetIsZero_ReturnsZero")
{
    CHECK(HasOffset(ParseTimeZoneOffset("+00:00"), 0, 0));
}

TEST_CASE("ParseTimeZoneOffset_WhenOffsetIsNegative_AppliesTheSignToBothParts")
{
    CHECK(HasOffset(ParseTimeZoneOffset("-03:30"), -3, -30));
    CHECK(HasOffset(ParseTimeZoneOffset("-05:00"), -5, 0));
}

TEST_CASE("ParseTimeZoneOffset_WhenNegativeOffsetIsUnderAnHour_ReturnsNegativeMinutes")
{
    CHECK(HasOffset(ParseTimeZoneOffset("-00:30"), 0, -30));
}

TEST_CASE("ParseTimeZoneOffset_WhenTextIsNotASignedOffset_ReturnsNothing")
{
    CHECK_FALSE(ParseTimeZoneOffset("").has_value());
    CHECK_FALSE(ParseTimeZoneOffset("01:00").has_value());
    CHECK_FALSE(ParseTimeZoneOffset("+1:00").has_value());
    CHECK_FALSE(ParseTimeZoneOffset("+01-00").has_value());
    CHECK_FALSE(ParseTimeZoneOffset("+01:0a").has_value());
    CHECK_FALSE(ParseTimeZoneOffset("+01:00 ").has_value());
    CHECK_FALSE(ParseTimeZoneOffset("EUROPE/PARIS").has_value());
}

TEST_CASE("ParseTimeZoneOffset_WhenMinutesReachSixty_ReturnsNothing")
{
    CHECK_FALSE(ParseTimeZoneOffset("+01:60").has_value());
}
