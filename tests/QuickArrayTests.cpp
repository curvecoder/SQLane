#include "Containers/QuickArray.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <stdexcept>
#include <vector>

using Containers::GrowthStep;
using Containers::QuickArray;

namespace {

constexpr const char* BadSubscript = "invalid QuickArray<T> subscript";

// An element that counts its live copies, to see which elements the array builds and destroys.
class Item {
public:
    Item() = default;

    Item(int value, int& live) : m_value(value), m_live(&live) { ++live; }

    Item(const Item& other) : m_value(other.m_value), m_live(other.m_live)
    {
        if (m_live != nullptr) {
            ++*m_live;
        }
    }

    Item(Item&& other) noexcept : m_value(other.m_value), m_live(other.m_live) { other.m_live = nullptr; }

    Item& operator=(const Item& other)
    {
        if (this != &other) {
            Release();
            m_value = other.m_value;
            m_live = other.m_live;
            if (m_live != nullptr) {
                ++*m_live;
            }
        }
        return *this;
    }

    Item& operator=(Item&& other) noexcept
    {
        if (this != &other) {
            Release();
            m_value = other.m_value;
            m_live = other.m_live;
            other.m_live = nullptr;
        }
        return *this;
    }

    ~Item() { Release(); }

    [[nodiscard]] int Value() const { return m_value; }

private:
    void Release() noexcept
    {
        if (m_live != nullptr) {
            --*m_live;
            m_live = nullptr;
        }
    }

    int m_value = 0;
    int* m_live = nullptr;
};

QuickArray<int> Numbers(std::initializer_list<int> values, std::size_t growBy = 0)
{
    QuickArray<int> array(0, GrowthStep{growBy});
    for (const int value : values) {
        array.append(value);
    }
    return array;
}

std::vector<int> Values(const QuickArray<int>& array)
{
    std::vector<int> values;
    values.reserve(array.size());
    for (std::size_t i = 0; i < array.size(); ++i) {
        values.push_back(array.at(i));
    }
    return values;
}

std::vector<int> Values(const QuickArray<Item>& array)
{
    std::vector<int> values;
    values.reserve(array.size());
    for (std::size_t i = 0; i < array.size(); ++i) {
        values.push_back(array.at(i).Value());
    }
    return values;
}

// Elements 0 to count - 1, counted in `live`.
QuickArray<Item> Items(int count, int& live)
{
    QuickArray<Item> array;
    for (int i = 0; i < count; ++i) {
        array.append(Item(i, live));
    }
    return array;
}

QuickArray<int> CopyOf(const QuickArray<int>& array)
{
    return array;
}

// The successive capacities of the array while `count` elements are appended to it.
std::vector<std::size_t> CapacitiesWhileAppending(QuickArray<int>& array, int count)
{
    std::vector<std::size_t> capacities;
    capacities.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        array.append(i);
        capacities.push_back(array.capacity());
    }
    capacities.erase(std::unique(capacities.begin(), capacities.end()), capacities.end());
    return capacities;
}

} // namespace

TEST_CASE("QuickArray_WhenDefault_IsEmptyWithoutCapacity")
{
    const QuickArray<int> array;

    CHECK(array.size() == 0);
    CHECK(array.capacity() == 0);
}

TEST_CASE("QuickArray_WhenGivenACapacityBelowFour_ReservesFour")
{
    const QuickArray<int> array(1);

    CHECK(array.size() == 0);
    CHECK(array.capacity() == 4);
}

TEST_CASE("QuickArray_WhenGivenACapacityOfFourOrMore_ReservesExactlyIt")
{
    const QuickArray<int> array(10);

    CHECK(array.capacity() == 10);
}

TEST_CASE("QuickArray_WhenGivenAGrowthStepOnly_ReservesNothing")
{
    QuickArray<int> array(0, GrowthStep{100});

    CHECK(array.capacity() == 0);
    CHECK(array.increment() == 100);
}

TEST_CASE("Append_WhenEmptyWithoutGrowthStep_ReservesFour")
{
    QuickArray<int> array;

    array.append(7);

    CHECK(Values(array) == std::vector<int>{7});
    CHECK(array.capacity() == 4);
}

TEST_CASE("Append_WhenFullWithoutGrowthStep_GrowsByAnEighthOfTheSizeButAtLeastFour")
{
    QuickArray<int> array;

    const std::vector<std::size_t> capacities = CapacitiesWhileAppending(array, 41);

    CHECK(capacities == std::vector<std::size_t>{4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 45});
    CHECK(array.size() == 41);
    CHECK(array.at(40) == 40);
}

TEST_CASE("Append_WhenFullWithoutGrowthStep_GrowsByAtMost1024")
{
    QuickArray<int> array(9000);
    array.expand(9000);

    array.append(1);

    CHECK(array.capacity() == 9000 + 1024);
}

TEST_CASE("Append_WhenFullWithAGrowthStep_GrowsByThatStep")
{
    QuickArray<int> array(0, GrowthStep{10});

    for (int i = 0; i < 11; ++i) {
        array.append(i);
    }

    CHECK(array.capacity() == 20);
}

TEST_CASE("Increment_WhenAssigned_ChangesTheGrowthStep")
{
    QuickArray<int> array;

    array.increment() = 6;
    array.append(1);

    CHECK(array.capacity() == 6);
}

TEST_CASE("Append_WhenCalled_ReturnsTheNewElement")
{
    QuickArray<int> array = Numbers({1, 2});

    int& added = array.append(3);
    added = 30;

    CHECK(Values(array) == std::vector<int>{1, 2, 30});
}

TEST_CASE("Append_WithoutValue_AddsADefaultElement")
{
    QuickArray<int> array = Numbers({1});

    const int& added = array.append();

    CHECK(added == 0);
    CHECK(Values(array) == std::vector<int>{1, 0});
}

TEST_CASE("PushBack_WhenCalled_AppendsLikeAppend")
{
    QuickArray<int> array = Numbers({1});

    int& added = array.push_back(2);
    added = 20;

    CHECK(Values(array) == std::vector<int>{1, 20});
}

TEST_CASE("At_WhenIndexIsInRange_ReturnsTheElement")
{
    QuickArray<int> array = Numbers({1, 2, 3});
    const QuickArray<int>& view = array;

    array.at(1) = 20;

    CHECK(view.at(1) == 20);
    CHECK(view.at(2) == 3);
}

TEST_CASE("At_WhenIndexIsPastTheEnd_ThrowsOutOfRange")
{
    QuickArray<int> array = Numbers({1, 2});
    const QuickArray<int>& view = array;

    CHECK_THROWS_WITH_AS(array.at(2), BadSubscript, std::out_of_range);
    CHECK_THROWS_WITH_AS(static_cast<void>(view.at(2)), BadSubscript, std::out_of_range);
}

TEST_CASE("At_WhenEmpty_ThrowsOutOfRange")
{
    const QuickArray<int> array(10);

    CHECK_THROWS_WITH_AS(static_cast<void>(array.at(0)), BadSubscript, std::out_of_range);
}

TEST_CASE("Last_WhenNotEmpty_ReturnsTheLastElement")
{
    QuickArray<int> array = Numbers({1, 2, 3});

    array.last() = 30;

    CHECK(Values(array) == std::vector<int>{1, 2, 30});
}

TEST_CASE("Insert_WhenIndexIsInside_ShiftsTheFollowingElements")
{
    QuickArray<int> array = Numbers({1, 2, 3});

    const int& inserted = array.insert(9, 1);

    CHECK(inserted == 9);
    CHECK(Values(array) == std::vector<int>{1, 9, 2, 3});
}

TEST_CASE("Insert_WithoutIndex_InsertsAtTheFront")
{
    QuickArray<int> array = Numbers({1, 2});

    array.insert(9);

    CHECK(Values(array) == std::vector<int>{9, 1, 2});
}

TEST_CASE("Insert_WhenIndexIsTheSize_Appends")
{
    QuickArray<int> array = Numbers({1, 2});

    array.insert(9, 2);

    CHECK(Values(array) == std::vector<int>{1, 2, 9});
}

TEST_CASE("Insert_WhenIndexIsPastTheSize_ThrowsOutOfRangeAndKeepsTheElements")
{
    QuickArray<int> array = Numbers({1, 2});

    CHECK_THROWS_AS(array.insert(9, 3), std::out_of_range);
    CHECK(Values(array) == std::vector<int>{1, 2});
}

TEST_CASE("Insert_WhenEmptyAtTheFront_AddsTheElement")
{
    QuickArray<int> array;

    array.insert(9, 0);

    CHECK(Values(array) == std::vector<int>{9});
}

TEST_CASE("InsertArray_WhenIndexIsInside_InsertsAllElementsInOrder")
{
    QuickArray<int> array = Numbers({1, 2});
    const QuickArray<int> other = Numbers({7, 8, 9});

    array.insert(other, 1);

    CHECK(Values(array) == std::vector<int>{1, 7, 8, 9, 2});
    CHECK(Values(other) == std::vector<int>{7, 8, 9});
}

TEST_CASE("InsertArray_WhenIndexIsPastTheSize_ThrowsOutOfRange")
{
    QuickArray<int> array = Numbers({1, 2});
    const QuickArray<int> other = Numbers({7});

    CHECK_THROWS_AS(array.insert(other, 3), std::out_of_range);
    CHECK(Values(array) == std::vector<int>{1, 2});
}

TEST_CASE("Erase_WhenIndexIsInside_RemovesOneElement")
{
    QuickArray<int> array = Numbers({1, 2, 3});

    array.erase(1);

    CHECK(Values(array) == std::vector<int>{1, 3});
    CHECK(array.capacity() == 4);
}

TEST_CASE("Erase_WhenGivenACount_RemovesThatManyElements")
{
    QuickArray<int> array = Numbers({1, 2, 3, 4, 5});

    array.erase(1, 3);

    CHECK(Values(array) == std::vector<int>{1, 5});
}

TEST_CASE("Erase_WhenCountGoesPastTheEnd_RemovesUpToTheEnd")
{
    QuickArray<int> array = Numbers({1, 2, 3});

    array.erase(1, 10);

    CHECK(Values(array) == std::vector<int>{1});
}

TEST_CASE("Erase_WhenIndexIsPastTheEnd_ThrowsOutOfRange")
{
    QuickArray<int> array = Numbers({1, 2});

    CHECK_THROWS_WITH_AS(array.erase(2), BadSubscript, std::out_of_range);
    CHECK(Values(array) == std::vector<int>{1, 2});
}

TEST_CASE("Erase_WhenCalled_DestroysOnlyTheErasedElements")
{
    int live = 0;
    QuickArray<Item> array = Items(5, live);

    array.erase(1, 2);

    CHECK(live == 3);
    CHECK(Values(array) == std::vector<int>{0, 3, 4});
}

TEST_CASE("Reduce_WhenGivenASmallerSize_DestroysTheElementsPastItAndKeepsTheCapacity")
{
    int live = 0;
    QuickArray<Item> array = Items(5, live);
    REQUIRE(array.capacity() == 8);

    array.reduce(2);

    CHECK(Values(array) == std::vector<int>{0, 1});
    CHECK(live == 2);
    CHECK(array.capacity() == 8);
}

TEST_CASE("Reduce_WhenGivenALargerSize_DoesNothing")
{
    QuickArray<int> array = Numbers({1, 2});

    array.reduce(5);

    CHECK(Values(array) == std::vector<int>{1, 2});
}

TEST_CASE("Clear_WhenCalled_RemovesAllElementsAndKeepsTheCapacity")
{
    int live = 0;
    QuickArray<Item> array(6);
    array.append(Item(1, live));
    array.append(Item(2, live));

    array.clear();

    CHECK(array.size() == 0);
    CHECK(live == 0);
    CHECK(array.capacity() == 6);
}

TEST_CASE("Reserve_WhenLargerThanTheCapacity_ReservesWithTheGrowthPolicy")
{
    QuickArray<int> small;
    QuickArray<int> large;
    QuickArray<int> stepped(0, GrowthStep{1024});

    small.reserve(2);
    large.reserve(100);
    stepped.reserve(100);

    CHECK(small.capacity() == 4);
    CHECK(large.capacity() == 100);
    CHECK(stepped.capacity() == 1024);
}

TEST_CASE("Reserve_WhenNotLargerThanTheSize_DoesNothing")
{
    QuickArray<int> array = Numbers({1, 2, 3});

    array.reserve(2);

    CHECK(array.capacity() == 4);
    CHECK(Values(array) == std::vector<int>{1, 2, 3});
}

TEST_CASE("Reserve_WhenItMovesTheElements_KeepsTheirValues")
{
    int live = 0;
    QuickArray<Item> array;
    array.append(Item(1, live));
    array.append(Item(2, live));

    array.reserve(100);

    CHECK(array.capacity() == 100);
    CHECK(live == 2);
    CHECK(Values(array) == std::vector<int>{1, 2});
}

TEST_CASE("Expand_WhenGivenALargerSize_AddsDefaultElements")
{
    QuickArray<int> array = Numbers({1});

    array.expand(3);

    CHECK(Values(array) == std::vector<int>{1, 0, 0});
}

TEST_CASE("Expand_WhenGivenASmallerSize_DoesNothing")
{
    QuickArray<int> array = Numbers({1, 2});

    array.expand(1);

    CHECK(Values(array) == std::vector<int>{1, 2});
}

TEST_CASE("Copy_WhenConstructed_CopiesTheElementsAndTheGrowthStep")
{
    const QuickArray<int> source = Numbers({1, 2, 3}, 7);

    QuickArray<int> copy = CopyOf(source);
    copy.at(0) = 10;

    CHECK(Values(copy) == std::vector<int>{10, 2, 3});
    CHECK(copy.increment() == 7);
    CHECK(Values(source) == std::vector<int>{1, 2, 3});
}

TEST_CASE("Copy_WhenAssigned_ReplacesTheElementsAndTheGrowthStep")
{
    int live = 0;
    QuickArray<Item> target;
    target.append(Item(1, live));
    target.append(Item(2, live));
    QuickArray<Item> source(0, GrowthStep{5});
    source.append(Item(9, live));

    target = source;

    CHECK(Values(target) == std::vector<int>{9});
    CHECK(target.increment() == 5);
    CHECK(live == 2);
}

TEST_CASE("Copy_WhenAssignedToItself_KeepsTheElements")
{
    QuickArray<int> array = Numbers({1, 2});
    const QuickArray<int>& same = array;

    array = same;

    CHECK(Values(array) == std::vector<int>{1, 2});
}

TEST_CASE("Append_WhenGivenOneOfItsOwnElementsWhileFull_CopiesIt")
{
    QuickArray<int> array = Numbers({1, 2, 3, 4});

    array.append(array.at(0));

    CHECK(Values(array) == std::vector<int>{1, 2, 3, 4, 1});
}

TEST_CASE("Insert_WhenGivenOneOfItsOwnElementsWhileFull_CopiesIt")
{
    QuickArray<int> array = Numbers({1, 2, 3, 4});

    array.insert(array.at(3), 0);

    CHECK(Values(array) == std::vector<int>{4, 1, 2, 3, 4});
}

TEST_CASE("QuickArray_WhenDestroyed_DestroysItsElements")
{
    int live = 0;
    {
        QuickArray<Item> array;
        array.append(Item(1, live));
        array.insert(Item(0, live));
        array.expand(4);
        CHECK(live == 2);
    }
    CHECK(live == 0);
}
