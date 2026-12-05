#include "SqlValues/SqlArena.h"
#include "SqlValues/SqlValue.h"
#include "SqlValues/ValueDict.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace {

using SqlValues::SqlArena;
using SqlValues::SqlValue;
using SqlValues::SqlValueKind;
using SqlValues::ValueDict;
using Offset = SqlArena::CellOffset;

using Fresh = ValueDict::FreshPayload;

// One arena and one dictionary, as a ValueTable owns them, with column 0 internable.
class Interning {
public:
    explicit Interning(std::size_t maxSlots = ValueDict::MaxSlots) : m_dict(maxSlots)
    {
        REQUIRE(m_arena.Reserve(std::size_t{1} << 24U));
        m_dict.BeginColumn(0, true);
    }

    SqlArena& Arena() { return m_arena; }
    ValueDict& Dict() { return m_dict; }

    Offset Intern(std::string_view text, unsigned col = 0, SqlValueKind kind = SqlValueKind::Text,
                  unsigned flags = SqlValues::evfNone)
    {
        return m_dict.Intern(m_arena, col, text.data(), text.size(), kind, flags);
    }

    Fresh Store(std::string_view text, unsigned flags = SqlValues::evfNone)
    {
        const std::size_t mark = m_arena.Mark();
        const Offset offset = SqlValue::StoreText(m_arena, text.data(), text.size(), flags);
        REQUIRE(offset != SqlArena::NullOffset);
        return Fresh{offset, mark};
    }

    Offset InternStored(const Fresh& fresh, unsigned col = 0)
    {
        return m_dict.InternStored(m_arena, col, fresh);
    }

    std::vector<Offset> InternAll(const std::vector<std::string>& values)
    {
        std::vector<Offset> offsets;
        offsets.reserve(values.size());
        for (const std::string& value : values) {
            offsets.push_back(Intern(value));
        }
        return offsets;
    }

    // Each value stored first, then offered to the dictionary, as the fetch path does.
    std::vector<Offset> InternAllStored(const std::vector<std::string>& values)
    {
        std::vector<Offset> offsets;
        offsets.reserve(values.size());
        for (const std::string& value : values) {
            offsets.push_back(InternStored(Store(value)));
        }
        return offsets;
    }

    unsigned FlagsAt(Offset offset)
    {
        const SqlValue value(m_arena.At(offset));
        REQUIRE(value.Header() != nullptr);
        return value.Header()->flags;
    }

    std::string TextAt(Offset offset)
    {
        std::size_t length = 0;
        const char* text = SqlValue(m_arena.At(offset)).Text(length);
        REQUIRE(text != nullptr);
        return {text, length};
    }

private:
    SqlArena m_arena;
    ValueDict m_dict;
};

// Distinct short values, enough of them to make the table grow.
std::vector<std::string> DistinctValues(std::size_t count)
{
    std::vector<std::string> values;
    values.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        values.push_back("v" + std::to_string(i));
    }
    return values;
}

// The 768th entry (three quarters of the initial 1024 slots) is the one that doubles the table.
constexpr std::size_t EntriesBeforeFirstGrowth = 767;

// Enough distinct values to fill every slot of a table that is not allowed to grow.
constexpr std::size_t EnoughToFillACappedTable = ValueDict::InitialSlots;

} // namespace

TEST_CASE("ValueDict_WhenNew_HasNoTableNoCountersAndNoInternableColumn")
{
    const ValueDict dict;

    CHECK(dict.Entries() == 0);
    CHECK(dict.Slots() == 0);
    CHECK(dict.Hits() == 0);
    CHECK(dict.Misses() == 0);
    CHECK(dict.Stored() == 0);
    CHECK_FALSE(dict.IsInternable(0));
}

TEST_CASE("BeginColumn_WhenColumnsAreDeclared_RemembersEachSwitchSeparately")
{
    ValueDict dict;

    dict.BeginColumn(5, true);
    dict.BeginColumn(2, false);

    CHECK(dict.IsInternable(5));
    CHECK_FALSE(dict.IsInternable(2));
    CHECK_FALSE(dict.IsInternable(4));
    CHECK_FALSE(dict.IsInternable(6));

    dict.BeginColumn(5, false);
    CHECK_FALSE(dict.IsInternable(5));
}

TEST_CASE("Intern_WhenTheSameValueComesTwice_ReturnsTheFirstPayloadFlaggedAsShared")
{
    Interning interning;

    const Offset first = interning.Intern("abc");
    const std::size_t used = interning.Arena().Used();
    const Offset second = interning.Intern("abc");

    CHECK(second == first);
    CHECK(interning.Arena().Used() == used);
    CHECK(interning.FlagsAt(first) == SqlValues::evfInterned);
    CHECK(interning.TextAt(first) == "abc");
    CHECK(interning.Dict().Hits() == 1);
    CHECK(interning.Dict().Misses() == 1);
    CHECK(interning.Dict().Stored() == 1);
    CHECK(interning.Dict().Entries() == 1);
    CHECK(interning.Dict().Slots() == ValueDict::InitialSlots);
}

TEST_CASE("Intern_WhenValuesDifferInBytesColumnKindOrTruncation_KeepsThemApart")
{
    Interning interning;
    interning.Dict().BeginColumn(1, true);

    const Offset base = interning.Intern("abc");

    CHECK(interning.Intern("abd") != base);
    CHECK(interning.Intern("ab") != base);
    CHECK(interning.Intern("abc", 1) != base);
    CHECK(interning.Intern("abc", 0, SqlValueKind::Raw) != base);
    const Offset truncated = interning.Intern("abc", 0, SqlValueKind::Text, SqlValues::evfTruncated);
    CHECK(truncated != base);
    CHECK(interning.FlagsAt(truncated) == (SqlValues::evfTruncated | SqlValues::evfInterned));
    CHECK(interning.Dict().Hits() == 0);
    CHECK(interning.Dict().Misses() == 6);
}

TEST_CASE("Intern_WhenCallerPassesTheInternedFlag_LeavesItOutOfTheKey")
{
    Interning interning;

    const Offset first = interning.Intern("abc", 0, SqlValueKind::Text, SqlValues::evfInterned);

    CHECK(interning.Intern("abc") == first);
}

TEST_CASE("Intern_WhenValueIsEmpty_InternsItLikeAnyOther")
{
    Interning interning;

    const Offset first = interning.Intern("");

    CHECK(interning.Intern("") == first);
    CHECK(interning.Dict().Hits() == 1);
}

TEST_CASE("Intern_WhenColumnIsNotInternable_StoresOnePayloadPerCellWithoutTheSharedFlag")
{
    Interning interning;
    interning.Dict().BeginColumn(3, false);

    const Offset first =
        interning.Intern("abc", 3, SqlValueKind::Text, SqlValues::evfTruncated | SqlValues::evfInterned);
    const Offset second = interning.Intern("abc", 3);
    const Offset undeclared = interning.Intern("abc", 9);

    CHECK(first != second);
    CHECK(undeclared != second);
    CHECK(interning.FlagsAt(first) == SqlValues::evfTruncated);
    CHECK(interning.Dict().Stored() == 3);
    CHECK(interning.Dict().Misses() == 0);
    CHECK(interning.Dict().Slots() == 0);
}

TEST_CASE("Intern_WhenValueIsLongerThanTheInternLimit_StoresOnePayloadPerCell")
{
    Interning interning;
    const std::string atLimit(ValueDict::MaxInternLen, 'x');
    const std::string pastLimit(std::size_t{ValueDict::MaxInternLen} + 1, 'x');

    const Offset shared = interning.Intern(atLimit);
    CHECK(interning.Intern(atLimit) == shared);

    const Offset alone = interning.Intern(pastLimit);
    CHECK(interning.Intern(pastLimit) != alone);
    CHECK(interning.FlagsAt(alone) == SqlValues::evfNone);
    CHECK(interning.Dict().Stored() == 3);
}

TEST_CASE("Intern_WhenKindIsNull_StoresNothing")
{
    Interning interning;

    CHECK(interning.Intern("", 0, SqlValueKind::Null) == SqlArena::NullOffset);
    CHECK(interning.Dict().Stored() == 0);
    CHECK(interning.Dict().Slots() == 0);
}

TEST_CASE("Intern_WhenArenaIsExhausted_ReturnsTheNullOffsetAndCountsNothing")
{
    SqlArena arena;
    ValueDict dict;
    dict.BeginColumn(0, true);
    const std::string text = "abc";

    CHECK(dict.Intern(arena, 0, text.data(), text.size(), SqlValueKind::Text) == SqlArena::NullOffset);
    CHECK(dict.Intern(arena, 1, text.data(), text.size(), SqlValueKind::Text) == SqlArena::NullOffset);
    CHECK(dict.Stored() == 0);
    CHECK(dict.Misses() == 0);
    CHECK(dict.Entries() == 0);
}

TEST_CASE("Intern_WhenTableReachesThreeQuarters_DoublesItAndKeepsEveryEntry")
{
    Interning interning;
    const std::vector<std::string> before = DistinctValues(EntriesBeforeFirstGrowth);
    const std::vector<Offset> offsets = interning.InternAll(before);
    CHECK(interning.Dict().Slots() == ValueDict::InitialSlots);

    const Offset last = interning.Intern("last");

    CHECK(interning.Dict().Slots() == 2 * ValueDict::InitialSlots);
    CHECK(interning.Dict().Entries() == EntriesBeforeFirstGrowth + 1);
    CHECK(interning.InternAll(before) == offsets);
    CHECK(interning.Intern("last") == last);
    CHECK(interning.Dict().Hits() == EntriesBeforeFirstGrowth + 1);
}

TEST_CASE("Clear_WhenCalled_DropsTheTableAndSwitchesButKeepsThePayloads")
{
    Interning interning;
    const Offset first = interning.Intern("abc");
    CHECK(interning.Intern("abc") == first);

    interning.Dict().Clear();

    CHECK(interning.Dict().Entries() == 0);
    CHECK(interning.Dict().Slots() == 0);
    CHECK(interning.Dict().Hits() == 0);
    CHECK(interning.Dict().Misses() == 0);
    CHECK(interning.Dict().Stored() == 0);
    CHECK_FALSE(interning.Dict().IsInternable(0));
    CHECK(interning.TextAt(first) == "abc");
}

TEST_CASE("InternStored_WhenOffsetIsNull_PassesItThroughUncounted")
{
    Interning interning;

    CHECK(interning.InternStored(Fresh{}) == SqlArena::NullOffset);
    CHECK(interning.Dict().Stored() == 0);
}

TEST_CASE("InternStored_WhenOffsetIsOutsideTheArena_ReturnsItUncounted")
{
    Interning interning;
    const Offset beyond = 1U << 20U;

    CHECK(interning.InternStored(Fresh{beyond, 0}) == beyond);
    CHECK(interning.Dict().Stored() == 0);
}

TEST_CASE("InternStored_WhenValueIsNew_KeepsThePayloadAndFlagsItShared")
{
    Interning interning;
    const Fresh fresh = interning.Store("abc", SqlValues::evfTruncated);

    CHECK(interning.InternStored(fresh) == fresh.offset);

    CHECK(interning.FlagsAt(fresh.offset) == (SqlValues::evfTruncated | SqlValues::evfInterned));
    CHECK(interning.Dict().Misses() == 1);
    CHECK(interning.Dict().Stored() == 1);
    CHECK(interning.Dict().Entries() == 1);
}

TEST_CASE("InternStored_WhenValueIsARepeat_GivesTheDuplicateBackToTheArena")
{
    Interning interning;
    const Fresh first = interning.Store("abc");
    REQUIRE(interning.InternStored(first) == first.offset);
    const Fresh repeat = interning.Store("abc");

    CHECK(interning.InternStored(repeat) == first.offset);

    CHECK(interning.Arena().Used() == repeat.mark);
    CHECK(interning.Dict().Hits() == 1);
    CHECK(interning.Dict().Stored() == 1);
}

TEST_CASE("InternStored_WhenValueWasInternedByIntern_FindsTheSameEntry")
{
    Interning interning;
    const Offset interned = interning.Intern("abc");

    CHECK(interning.InternStored(interning.Store("abc")) == interned);
}

TEST_CASE("InternStored_WhenOnlyTheTruncationDiffers_KeepsThemApart")
{
    Interning interning;
    const Offset complete = interning.Intern("abc");
    const Fresh truncated = interning.Store("abc", SqlValues::evfTruncated);

    CHECK(interning.InternStored(truncated) == truncated.offset);
    CHECK(complete != truncated.offset);
}

TEST_CASE("InternStored_WhenThePolicyRefusesTheValue_KeepsThePayloadAsStored")
{
    Interning interning;
    interning.Dict().BeginColumn(3, false);
    const Fresh notInternable = interning.Store("abc");
    const Fresh tooLong = interning.Store(std::string(std::size_t{ValueDict::MaxInternLen} + 1, 'x'));
    const Offset nullPayload = SqlValue::StoreNull(interning.Arena(), SqlValues::evfNone);

    CHECK(interning.InternStored(notInternable, 3) == notInternable.offset);
    CHECK(interning.InternStored(tooLong) == tooLong.offset);
    CHECK(interning.InternStored(Fresh{nullPayload, 0}) == nullPayload);

    CHECK(interning.FlagsAt(notInternable.offset) == SqlValues::evfNone);
    CHECK(interning.FlagsAt(tooLong.offset) == SqlValues::evfNone);
    CHECK(interning.Dict().Stored() == 3);
    CHECK(interning.Dict().Misses() == 0);
    CHECK(interning.Dict().Slots() == 0);
}

TEST_CASE("InternStored_WhenTableReachesThreeQuarters_DoublesItAndKeepsEveryEntry")
{
    Interning interning;
    const std::vector<std::string> values = DistinctValues(EntriesBeforeFirstGrowth + 1);

    const std::vector<Offset> offsets = interning.InternAllStored(values);

    CHECK(interning.Dict().Slots() == 2 * ValueDict::InitialSlots);
    CHECK(interning.InternAllStored(values) == offsets);
}

TEST_CASE("Intern_WhenTheTableCannotGrowAnyMore_KeepsAnEmptySlotAndStoresNewValuesAlone")
{
    Interning interning(ValueDict::InitialSlots);
    const std::vector<std::string> values = DistinctValues(EnoughToFillACappedTable);
    const std::vector<Offset> offsets = interning.InternAll(values);

    // Checked before probing for an absent value: with no empty slot left that probe never ends.
    REQUIRE(interning.Dict().Entries() < interning.Dict().Slots());
    CHECK(interning.Dict().Slots() == ValueDict::InitialSlots);
    CHECK(interning.Dict().Entries() == EntriesBeforeFirstGrowth);

    const Offset first = interning.Intern("absent");
    const Offset second = interning.Intern("absent");

    CHECK(first != SqlArena::NullOffset);
    CHECK(second != SqlArena::NullOffset);
    CHECK(second != first);
    CHECK(interning.TextAt(first) == "absent");
    CHECK((interning.FlagsAt(first) & SqlValues::evfInterned) == 0U);
    CHECK(interning.Dict().Entries() == EntriesBeforeFirstGrowth);
    CHECK(interning.Dict().Stored() == EnoughToFillACappedTable + 2);
    CHECK(interning.Dict().Misses() == EntriesBeforeFirstGrowth);
    CHECK(interning.Intern(values.front()) == offsets.front());
}

TEST_CASE("InternStored_WhenTheTableCannotGrowAnyMore_KeepsAnEmptySlotAndTheFreshPayloadUnshared")
{
    Interning interning(ValueDict::InitialSlots);
    const std::vector<std::string> values = DistinctValues(EnoughToFillACappedTable);
    const std::vector<Offset> offsets = interning.InternAllStored(values);

    // Checked before probing for an absent value: with no empty slot left that probe never ends.
    REQUIRE(interning.Dict().Entries() < interning.Dict().Slots());
    CHECK(interning.Dict().Entries() == EntriesBeforeFirstGrowth);

    const Fresh fresh = interning.Store("absent");
    const Offset kept = interning.InternStored(fresh);

    CHECK(kept == fresh.offset);
    CHECK((interning.FlagsAt(kept) & SqlValues::evfInterned) == 0U);
    CHECK(interning.Dict().Entries() == EntriesBeforeFirstGrowth);
    CHECK(interning.Dict().Stored() == EnoughToFillACappedTable + 1);
    CHECK(interning.InternStored(interning.Store(values.front())) == offsets.front());
}

TEST_CASE("Clear_WhenTheTableIsCapped_KeepsTheCap")
{
    Interning interning(ValueDict::InitialSlots);
    interning.Dict().Clear();
    interning.Dict().BeginColumn(0, true);

    const std::vector<Offset> offsets = interning.InternAll(DistinctValues(EnoughToFillACappedTable));

    CHECK(offsets.size() == EnoughToFillACappedTable);
    CHECK(interning.Dict().Slots() == ValueDict::InitialSlots);
    CHECK(interning.Dict().Entries() == EntriesBeforeFirstGrowth);
}
