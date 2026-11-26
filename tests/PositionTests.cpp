#include "OpenEditor/Position.h"

#include <doctest/doctest.h>

using OpenEditor::Position;

TEST_CASE("Position_WhenBraceInitialized_TakesTheColumnFirst")
{
    const Position position = {3, 7};

    CHECK(position.column == 3);
    CHECK(position.line == 7);
}

TEST_CASE("Equality_WhenColumnAndLineMatch_IsTrue")
{
    CHECK(Position{3, 7} == Position{3, 7});
    CHECK_FALSE(Position{3, 7} != Position{3, 7});
}

TEST_CASE("Equality_WhenColumnOrLineDiffers_IsFalse")
{
    CHECK(Position{3, 7} != Position{4, 7});
    CHECK(Position{3, 7} != Position{3, 8});
    CHECK_FALSE(Position{3, 7} == Position{4, 7});
    CHECK_FALSE(Position{3, 7} == Position{3, 8});
}

TEST_CASE("Less_WhenLinesDiffer_OrdersByLineWhateverTheColumns")
{
    CHECK(Position{9, 1} < Position{0, 2});
    CHECK_FALSE(Position{0, 2} < Position{9, 1});
}

TEST_CASE("Less_WhenOnTheSameLine_OrdersByColumn")
{
    CHECK(Position{1, 4} < Position{2, 4});
    CHECK_FALSE(Position{2, 4} < Position{1, 4});
    CHECK_FALSE(Position{2, 4} < Position{2, 4});
}
