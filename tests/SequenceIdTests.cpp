#include "OpenEditor/SequenceId.h"

#include <doctest/doctest.h>

#include <climits>
#include <type_traits>

using OpenEditor::Sequence;
using OpenEditor::SequenceId;

TEST_CASE("SequenceId_WhenGivenNothing_HoldsTheNoneValue")
{
    const SequenceId id;

    static_assert(SequenceId::NONE_VAL == UINT_MAX);

    CHECK(id.ToUInt() == UINT_MAX);
    CHECK(id == SequenceId());
    CHECK_FALSE(id != SequenceId());
}

TEST_CASE("Sequence_WhenCreated_StartsAtTheStartValue")
{
    const Sequence sequence;

    static_assert(Sequence::START_VAL == 1000U);

    CHECK(sequence.ToUInt() == 1000U);
    CHECK(sequence != SequenceId());
}

TEST_CASE("GetNextVal_WhenCalledTwice_ReturnsTheFollowingValues")
{
    Sequence sequence{};

    CHECK(sequence.GetNextVal() == 1001U);
    CHECK(sequence.GetNextVal() == 1002U);
    CHECK(sequence.ToUInt() == 1002U);
}

TEST_CASE("Increment_WhenCalled_AdvancesByOne")
{
    Sequence sequence{};

    ++sequence;
    ++sequence;

    CHECK(sequence.ToUInt() == 1002U);
}

TEST_CASE("Reset_WhenTheSequenceHasAdvanced_ReturnsToTheStartValue")
{
    Sequence sequence{};
    ++sequence;
    static_cast<void>(sequence.GetNextVal());

    sequence.Reset();

    CHECK(sequence.ToUInt() == 1000U);
}

TEST_CASE("Copy_WhenTheSequenceAdvancesAfterwards_KeepsTheValueItWasTaken")
{
    Sequence sequence{};
    ++sequence;

    const SequenceId taken = sequence;
    ++sequence;

    CHECK(taken.ToUInt() == 1001U);
    CHECK(taken != sequence);
    CHECK(SequenceId(taken) == taken);
}

TEST_CASE("Difference_WhenTheLeftIsLater_ReturnsTheNumberOfSteps")
{
    Sequence sequence{};
    const SequenceId first = sequence;
    ++sequence;
    ++sequence;
    ++sequence;

    CHECK(sequence - first == 3U);
}

TEST_CASE("Difference_WhenTheLeftIsEarlier_WrapsAround")
{
    Sequence sequence{};
    const SequenceId first = sequence;
    ++sequence;

    CHECK(first - sequence == UINT_MAX);
    CHECK(SequenceId() - first == UINT_MAX - 1000U);
}

TEST_CASE("Sequence_WhenCopied_IsRefusedAtCompileTime")
{
    CHECK_FALSE(std::is_copy_constructible_v<Sequence>);
    CHECK_FALSE(std::is_copy_assignable_v<Sequence>);
    CHECK(std::is_copy_constructible_v<SequenceId>);
    CHECK(std::is_copy_assignable_v<SequenceId>);
}
