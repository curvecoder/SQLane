#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"

#include <doctest/doctest.h>

using OpenEditor::Position;
using OpenEditor::Square;

namespace {

bool SameAs(const Square& square, Position start, Position end)
{
    return square.start == start && square.end == end;
}

} // namespace

TEST_CASE("Square_WhenBraceInitialized_TakesStartThenEndColumnFirst")
{
    const Square square = {{1, 2}, {3, 4}};

    CHECK(SameAs(square, Position{1, 2}, Position{3, 4}));
}

TEST_CASE("Clear_WhenSet_ZeroesBothEnds")
{
    Square square{Position{1, 2}, Position{3, 4}};

    square.clear();

    CHECK(SameAs(square, Position{0, 0}, Position{0, 0}));
}

TEST_CASE("IsEmpty_WhenBothEndsAreEqual_IsTrue")
{
    CHECK(Square{Position{5, 6}, Position{5, 6}}.is_empty());
    CHECK_FALSE(Square{Position{5, 6}, Position{6, 6}}.is_empty());
    CHECK_FALSE(Square{Position{5, 6}, Position{5, 7}}.is_empty());
}

TEST_CASE("Normalize_WhenStartIsBeforeEnd_KeepsTheOrderAndReturnsFalse")
{
    Square square{Position{9, 1}, Position{0, 2}};

    CHECK_FALSE(square.normalize());
    CHECK(SameAs(square, Position{9, 1}, Position{0, 2}));
}

TEST_CASE("Normalize_WhenStartIsAfterEnd_SwapsThemAndReturnsTrue")
{
    Square square{Position{0, 2}, Position{9, 1}};

    CHECK(square.normalize());
    CHECK(SameAs(square, Position{9, 1}, Position{0, 2}));
}

TEST_CASE("Normalize_WhenBothEndsAreEqual_ReturnsTrue")
{
    Square square{Position{4, 4}, Position{4, 4}};

    CHECK(square.normalize());
    CHECK(SameAs(square, Position{4, 4}, Position{4, 4}));
}

TEST_CASE("Swap_WhenCalled_ExchangesTheEnds")
{
    Square square{Position{1, 2}, Position{3, 4}};

    square.swap();

    CHECK(SameAs(square, Position{3, 4}, Position{1, 2}));
}

TEST_CASE("NormalizeColumns_WhenStartColumnIsGreater_SwapsTheColumnsOnly")
{
    Square square{Position{8, 1}, Position{2, 5}};

    square.normalize_columns();

    CHECK(SameAs(square, Position{2, 1}, Position{8, 5}));
}

TEST_CASE("NormalizeColumns_WhenStartColumnIsSmaller_ChangesNothing")
{
    Square square{Position{2, 5}, Position{8, 1}};

    square.normalize_columns();

    CHECK(SameAs(square, Position{2, 5}, Position{8, 1}));
}

TEST_CASE("InRect_WhenOnABound_CountsItAsInside")
{
    const Square square{Position{2, 10}, Position{6, 20}};

    CHECK(square.line_in_rect(10));
    CHECK(square.line_in_rect(20));
    CHECK_FALSE(square.line_in_rect(9));
    CHECK_FALSE(square.line_in_rect(21));
    CHECK(square.column_in_rect(2));
    CHECK(square.column_in_rect(6));
    CHECK_FALSE(square.column_in_rect(1));
    CHECK_FALSE(square.column_in_rect(7));
}

TEST_CASE("Inequality_WhenEitherEndDiffers_IsTrue")
{
    const Square square{Position{1, 2}, Position{3, 4}};

    CHECK_FALSE(square != Square{Position{1, 2}, Position{3, 4}});
    CHECK(square != Square{Position{0, 2}, Position{3, 4}});
    CHECK(square != Square{Position{1, 2}, Position{3, 5}});
}

TEST_CASE("Intersects_WhenTheRectanglesOverlap_IsTrueBothWays")
{
    const Square outer{Position{0, 0}, Position{10, 10}};
    const Square inner{Position{4, 4}, Position{6, 6}};
    const Square corner{Position{10, 10}, Position{12, 12}};

    CHECK(outer.intersects(inner));
    CHECK(inner.intersects(outer));
    CHECK(outer.intersects(corner));
}

TEST_CASE("Intersects_WhenLinesOrColumnsAreApart_IsFalse")
{
    const Square square{Position{0, 0}, Position{10, 10}};

    CHECK_FALSE(square.intersects(Square{Position{4, 11}, Position{6, 12}}));
    CHECK_FALSE(square.intersects(Square{Position{11, 4}, Position{12, 6}}));
}
