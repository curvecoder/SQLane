#include "App/RoundedOutline.h"

#include <doctest/doctest.h>

using RoundedOutline::Box;
using RoundedOutline::Corner;
using RoundedOutline::Corners;
using RoundedOutline::FitRadius;
using RoundedOutline::Outline;

namespace {

bool IsArc(const Corner& corner, int left, int top, int diameter, int startAngle)
{
    return corner.left == left && corner.top == top && corner.diameter == diameter &&
           corner.startAngle == startAngle;
}

bool IsPoint(const Corner& corner, int x, int y)
{
    return corner.left == x && corner.top == y && corner.diameter == 0;
}

} // namespace

TEST_CASE("FitRadius_WhenBoxIsLargeEnough_KeepsRadius")
{
    CHECK(FitRadius(Box{0, 0, 40, 20}, 4) == 4);
}

TEST_CASE("FitRadius_WhenBoxIsTooSmall_LimitsRadiusToHalfTheShorterSide")
{
    CHECK(FitRadius(Box{10, 10, 40, 16}, 8) == 3);
    CHECK(FitRadius(Box{10, 10, 15, 40}, 8) == 2);
}

TEST_CASE("FitRadius_WhenBoxIsEmptyOrRadiusNegative_ReturnsZero")
{
    CHECK(FitRadius(Box{10, 10, 10, 30}, 4) == 0);
    CHECK(FitRadius(Box{10, 30, 40, 10}, 4) == 0);
    CHECK(FitRadius(Box{0, 0, 40, 20}, -2) == 0);
}

TEST_CASE("Outline_WhenAllCornersAreRounded_ListsFourArcsClockwiseFromTopLeft")
{
    const auto corners = Outline(Box{10, 20, 50, 40}, 4, Corners::All);

    CHECK(IsArc(corners.at(0), 10, 20, 8, 180));
    CHECK(IsArc(corners.at(1), 42, 20, 8, 270));
    CHECK(IsArc(corners.at(2), 42, 32, 8, 0));
    CHECK(IsArc(corners.at(3), 10, 32, 8, 90));
}

TEST_CASE("Outline_WhenOnlyTopCornersAreRounded_KeepsSquareBottomCorners")
{
    const auto corners = Outline(Box{10, 20, 50, 40}, 4, Corners::Top);

    CHECK(IsArc(corners.at(0), 10, 20, 8, 180));
    CHECK(IsArc(corners.at(1), 42, 20, 8, 270));
    CHECK(IsPoint(corners.at(2), 50, 40));
    CHECK(IsPoint(corners.at(3), 10, 40));
}

TEST_CASE("Outline_WhenOnlyBottomCornersAreRounded_KeepsSquareTopCorners")
{
    const auto corners = Outline(Box{10, 20, 50, 40}, 4, Corners::Bottom);

    CHECK(IsPoint(corners.at(0), 10, 20));
    CHECK(IsPoint(corners.at(1), 50, 20));
    CHECK(IsArc(corners.at(2), 42, 32, 8, 0));
    CHECK(IsArc(corners.at(3), 10, 32, 8, 90));
}

TEST_CASE("Outline_WhenRadiusDoesNotFit_UsesTheFittedRadius")
{
    const auto corners = Outline(Box{0, 0, 30, 6}, 10, Corners::All);

    CHECK(IsArc(corners.at(0), 0, 0, 6, 180));
    CHECK(IsArc(corners.at(2), 24, 0, 6, 0));
}

TEST_CASE("Outline_WhenRadiusIsZero_ListsTheFourPoints")
{
    const auto corners = Outline(Box{10, 20, 50, 40}, 0, Corners::All);

    CHECK(IsPoint(corners.at(0), 10, 20));
    CHECK(IsPoint(corners.at(1), 50, 20));
    CHECK(IsPoint(corners.at(2), 50, 40));
    CHECK(IsPoint(corners.at(3), 10, 40));
}
