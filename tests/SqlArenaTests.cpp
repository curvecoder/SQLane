#include "SqlValues/SqlArena.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstring>
#include <limits>

namespace {

using SqlValues::SqlArena;
using Offset = SqlArena::CellOffset;

constexpr Offset Null = SqlArena::NullOffset;
constexpr std::size_t Largest = std::numeric_limits<std::size_t>::max();

// What the first store commits: one block of a reservation, all of a heap block, which is committed
// when it is obtained.
std::size_t FirstCommitOf(const SqlArena& arena)
{
    return arena.IsFallback() ? arena.Reserved() : SqlArena::BlockSize;
}

} // namespace

TEST_CASE("Reserve_WhenBytesAreAtMostOneAlignmentUnit_RefusesAndLeavesTheArenaUnreserved")
{
    SqlArena arena;

    CHECK_FALSE(arena.Reserve(0));
    CHECK_FALSE(arena.Reserve(8));
    CHECK_FALSE(arena.IsReserved());
    CHECK(arena.Reserved() == 0);
}

TEST_CASE("Reserve_WhenBytesPassTheThirtyTwoBitOffsets_Refuses")
{
    SqlArena arena;

    CHECK_FALSE(arena.Reserve(std::size_t{0xFFFFFF01U}));
    CHECK_FALSE(arena.IsReserved());
}

TEST_CASE("Reserve_WhenItSucceeds_StartsTheFirstPayloadOneAlignmentUnitIn")
{
    SqlArena arena;

    REQUIRE(arena.Reserve(4096));

    CHECK(arena.IsReserved());
    CHECK(arena.Reserved() == 4096);
    CHECK(arena.Used() == 8);
    CHECK(arena.Allocate(1) == 8);
}

TEST_CASE("Reserve_WhenArenaIsAlreadyReserved_ReplacesTheRegionAndForgetsItsPayloads")
{
    SqlArena arena;
    REQUIRE(arena.Reserve(4096));
    REQUIRE(arena.Allocate(100) != Null);

    REQUIRE(arena.Reserve(2048));

    CHECK(arena.Reserved() == 2048);
    CHECK(arena.Used() == 8);
}

TEST_CASE("Allocate_WhenArenaIsNotReserved_ReturnsNullOffset")
{
    SqlArena arena;

    CHECK(arena.Allocate(8) == Null);
    CHECK(arena.Used() == 0);
}

TEST_CASE("Allocate_WhenPayloadsAreStored_RoundsEachOneUpToEightBytes")
{
    SqlArena arena;
    REQUIRE(arena.Reserve(4096));

    CHECK(arena.Allocate(1) == 8);
    CHECK(arena.Allocate(9) == 16);
    CHECK(arena.Allocate(0) == 32);
    CHECK(arena.Allocate(8) == 40);
    CHECK(arena.Used() == 48);
}

TEST_CASE("Allocate_WhenPayloadWouldPassTheReservation_ReturnsNullOffsetAndKeepsWhatIsStored")
{
    SqlArena arena;
    REQUIRE(arena.Reserve(64));
    REQUIRE(arena.Allocate(48) == 8);

    CHECK(arena.Allocate(16) == Null);
    CHECK(arena.Used() == 56);
    CHECK(arena.Allocate(8) == 56);
    CHECK(arena.Used() == 64);
}

TEST_CASE("Allocate_WhenRoundingTheSizeWouldOverflow_ReturnsNullOffsetAndKeepsWhatIsStored")
{
    SqlArena arena;
    REQUIRE(arena.Reserve(4096));

    CHECK(arena.Allocate(Largest) == Null);
    CHECK(arena.Allocate(Largest - 6) == Null);
    CHECK(arena.Used() == 8);
}

TEST_CASE("Allocate_WhenRegionSpansSeveralBlocks_CommitsOneBlockOfAReservationOrTheWholeHeapBlock")
{
    SqlArena arena;
    REQUIRE(arena.Reserve(std::size_t{4} << 20U));
    REQUIRE(arena.Allocate(1) != Null);

    CHECK(arena.Committed() == FirstCommitOf(arena));
}

TEST_CASE("Allocate_WhenTheLastBlockIsPartial_CommitsNoMoreThanTheReservation")
{
    SqlArena arena;
    REQUIRE(arena.Reserve(4096));
    REQUIRE(arena.Allocate(1) != Null);

    CHECK(arena.Committed() == 4096);
}

TEST_CASE("At_WhenOffsetHoldsAPayload_ReadsBackWhatWasWritten")
{
    SqlArena arena;
    REQUIRE(arena.Reserve(4096));
    const Offset offset = arena.Allocate(4);
    REQUIRE(offset != Null);
    void* writable = arena.At(offset);
    REQUIRE(writable != nullptr);
    std::memcpy(writable, "abc", 4);

    const SqlArena& readOnly = arena;
    const void* readable = readOnly.At(offset);

    REQUIRE(readable != nullptr);
    CHECK(std::memcmp(readable, "abc", 4) == 0);
}

TEST_CASE("At_WhenArenaIsNotReserved_ReturnsNullptr")
{
    SqlArena arena;
    const SqlArena& readOnly = arena;

    CHECK(arena.At(8) == nullptr);
    CHECK(readOnly.At(8) == nullptr);
}

TEST_CASE("At_WhenOffsetIsNullOrPastWhatIsUsed_ReturnsNullptr")
{
    SqlArena arena;
    const SqlArena& readOnly = arena;
    REQUIRE(arena.Reserve(4096));
    REQUIRE(arena.Allocate(8) == 8);

    CHECK(arena.At(Null) == nullptr);
    CHECK(readOnly.At(Null) == nullptr);
    CHECK(arena.At(16) == nullptr);
    CHECK(readOnly.At(16) == nullptr);
    CHECK(arena.At(15) != nullptr);
}

TEST_CASE("Reset_WhenArenaHoldsPayloads_KeepsTheReservationAndStartsOverOneAlignmentUnitIn")
{
    SqlArena arena;
    REQUIRE(arena.Reserve(4096));
    REQUIRE(arena.Allocate(100) != Null);

    arena.Reset();

    CHECK(arena.IsReserved());
    CHECK(arena.Used() == 8);
    CHECK(arena.At(8) == nullptr);
    CHECK(arena.Allocate(1) == 8);
}

TEST_CASE("Reset_WhenArenaIsNotReserved_ChangesNothing")
{
    SqlArena arena;

    arena.Reset();

    CHECK(arena.Used() == 0);
}

TEST_CASE("Retract_WhenMarkIsBelowWhatIsUsed_HandsTheBytesBackForTheNextPayload")
{
    SqlArena arena;
    REQUIRE(arena.Reserve(4096));
    REQUIRE(arena.Allocate(8) == 8);
    const std::size_t mark = arena.Mark();
    REQUIRE(arena.Allocate(24) == 16);

    arena.Retract(mark);

    CHECK(arena.Used() == mark);
    CHECK(arena.Allocate(8) == 16);
}

TEST_CASE("Retract_WhenMarkIsAtOrAboveWhatIsUsed_ChangesNothing")
{
    SqlArena arena;
    REQUIRE(arena.Reserve(4096));
    REQUIRE(arena.Allocate(40) != Null);
    const std::size_t staleMark = arena.Mark();
    arena.Reset();

    arena.Retract(staleMark);
    arena.Retract(arena.Mark());

    CHECK(arena.Used() == 8);
}

TEST_CASE("Retract_WhenMarkWasTakenBeforeTheReservation_KeepsTheNextPayloadOffTheNullOffset")
{
    SqlArena arena;
    const std::size_t markBeforeReserve = arena.Mark();
    REQUIRE(arena.Reserve(4096));

    arena.Retract(markBeforeReserve);

    CHECK(arena.Used() == 8);
    CHECK(arena.Allocate(1) == 8);
}

TEST_CASE("Retract_WhenArenaIsNotReserved_ChangesNothing")
{
    SqlArena arena;

    arena.Retract(0);

    CHECK(arena.Used() == 0);
    CHECK_FALSE(arena.IsReserved());
}

TEST_CASE("Free_WhenArenaIsReserved_ReleasesTheRegionAndAllowsANewReservation")
{
    SqlArena arena;
    REQUIRE(arena.Reserve(4096));
    REQUIRE(arena.Allocate(8) != Null);

    arena.Free();

    CHECK_FALSE(arena.IsReserved());
    CHECK_FALSE(arena.IsFallback());
    CHECK(arena.Reserved() == 0);
    CHECK(arena.Committed() == 0);
    CHECK(arena.Used() == 0);
    CHECK(arena.Allocate(8) == Null);
    CHECK(arena.Reserve(4096));
}
