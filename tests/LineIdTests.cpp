#include "OpenEditor/LineId.h"

#include <doctest/doctest.h>

#include <climits>

using OpenEditor::LineId;

TEST_CASE("Constructor_WhenGivenNothing_IsInvalid")
{
    const LineId id;

    CHECK_FALSE(id.Valid());
    CHECK(id.GetId() == UINT_MAX);
}

TEST_CASE("Constructor_WhenGivenALineNumber_IsValidAndKeepsIt")
{
    const LineId id(1001U);

    CHECK(id.Valid());
    CHECK(id.GetId() == 1001U);
}

TEST_CASE("Constructor_WhenGivenTheHighestNumber_IsInvalid")
{
    const LineId id(UINT_MAX);

    CHECK_FALSE(id.Valid());
    CHECK(id == LineId());
}

TEST_CASE("Equality_WhenNumbersAreEqual_IsTrue")
{
    CHECK(LineId(7U) == LineId(7U));
    CHECK_FALSE(LineId(7U) != LineId(7U));
}

TEST_CASE("Equality_WhenNumbersDiffer_IsFalse")
{
    CHECK(LineId(7U) != LineId(8U));
    CHECK_FALSE(LineId(7U) == LineId(8U));
    CHECK(LineId(7U) != LineId());
}
