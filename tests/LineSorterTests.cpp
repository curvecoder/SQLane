#include "OpenEditor/LineSorter.h"
#include "OpenEditor/TabColumns.h"

#include <doctest/doctest.h>

#include <stdexcept>
#include <string>
#include <vector>

using OpenEditor::CaseSensitivity;
using OpenEditor::KeyedLine;
using OpenEditor::LineSorter;
using OpenEditor::SortDirection;
using OpenEditor::SortKey;
using OpenEditor::TabColumns;

namespace {

LineSorter Sorter(SortDirection direction, CaseSensitivity sensitivity)
{
    return {SortKey{}, direction, sensitivity, TabColumns(4)};
}

LineSorter KeySorter(SortKey key)
{
    return {key, SortDirection::Ascending, CaseSensitivity::Sensitive, TabColumns(4)};
}

} // namespace

TEST_CASE("KeyOf_WhenKeyHasNoLength_ReturnsTheLineFromTheStartColumn")
{
    CHECK(KeySorter(SortKey{1, 0}).KeyOf(L"abc") == L"abc");
    CHECK(KeySorter(SortKey{2, 0}).KeyOf(L"abc") == L"bc");
}

TEST_CASE("KeyOf_WhenKeyHasALength_ReturnsAtMostThatManyCharacters")
{
    CHECK(KeySorter(SortKey{2, 2}).KeyOf(L"abcdef") == L"bc");
    CHECK(KeySorter(SortKey{2, 10}).KeyOf(L"abc") == L"bc");
}

TEST_CASE("KeyOf_WhenLineEndsBeforeTheKey_ReturnsEmpty")
{
    CHECK(KeySorter(SortKey{4, 0}).KeyOf(L"abc").empty());
    CHECK(KeySorter(SortKey{1, 0}).KeyOf(L"").empty());
}

TEST_CASE("KeyOf_WhenLineHasTabs_TakesTheColumnsOfTheExpandedLine")
{
    CHECK(KeySorter(SortKey{3, 0}).KeyOf(L"\tab") == L"  ab");
    CHECK(KeySorter(SortKey{4, 2}).KeyOf(L"x\tab") == L" a");
}

TEST_CASE("KeyOf_WhenTabbedLineHasFewerCharactersThanTheKeyStart_ReturnsTheExpandedColumns")
{
    CHECK(KeySorter(SortKey{5, 0}).KeyOf(L"\tab") == L"ab");
    CHECK(KeySorter(SortKey{6, 1}).KeyOf(L"\tab") == L"b");
    CHECK(KeySorter(SortKey{7, 0}).KeyOf(L"\tab").empty());
}

TEST_CASE("KeyOf_WhenTabbedLineHasANullCharacterBeforeTheKey_ReturnsEmpty")
{
    const std::wstring line(L"\ta\0bcdef", 8);

    CHECK(KeySorter(SortKey{7, 0}).KeyOf(line).empty());
}

TEST_CASE("Constructor_WhenKeyStartsBeforeTheFirstColumnOrHasANegativeLength_Throws")
{
    CHECK_THROWS_AS(KeySorter(SortKey{0, 0}), std::invalid_argument);
    CHECK_THROWS_AS(KeySorter(SortKey{1, -1}), std::invalid_argument);
}

TEST_CASE("Order_WhenKeysStartAfterATab_SortsByTheExpandedColumns")
{
    const LineSorter sorter(SortKey{5, 0}, SortDirection::Ascending, CaseSensitivity::Sensitive,
                            TabColumns(4));
    const std::vector<std::wstring> keys{sorter.KeyOf(L"\tb"), sorter.KeyOf(L"\ta")};

    CHECK(sorter.Order(keys) == std::vector<int>{1, 0});
}

TEST_CASE("Precedes_WhenAscending_OrdersByKey")
{
    const LineSorter sorter = Sorter(SortDirection::Ascending, CaseSensitivity::Sensitive);

    CHECK(sorter.Precedes(KeyedLine{L"a", 1}, KeyedLine{L"b", 0}));
    CHECK_FALSE(sorter.Precedes(KeyedLine{L"b", 0}, KeyedLine{L"a", 1}));
    CHECK(sorter.Precedes(KeyedLine{L"B", 1}, KeyedLine{L"a", 0}));
}

TEST_CASE("Precedes_WhenAKeyStartsAnother_PutsTheShorterFirst")
{
    const LineSorter sorter = Sorter(SortDirection::Ascending, CaseSensitivity::Sensitive);

    CHECK(sorter.Precedes(KeyedLine{L"ab", 1}, KeyedLine{L"abc", 0}));
    CHECK(sorter.Precedes(KeyedLine{L"", 1}, KeyedLine{L"a", 0}));
    CHECK_FALSE(sorter.Precedes(KeyedLine{L"a", 0}, KeyedLine{L"", 1}));
}

TEST_CASE("Precedes_WhenKeysAreEqual_OrdersByLine")
{
    const LineSorter sorter = Sorter(SortDirection::Ascending, CaseSensitivity::Sensitive);

    CHECK(sorter.Precedes(KeyedLine{L"a", 1}, KeyedLine{L"a", 2}));
    CHECK_FALSE(sorter.Precedes(KeyedLine{L"a", 2}, KeyedLine{L"a", 1}));
    CHECK(sorter.Precedes(KeyedLine{L"", 1}, KeyedLine{L"", 2}));
}

TEST_CASE("Precedes_WhenCaseIsIgnored_ComparesLettersWithoutCase")
{
    const LineSorter sorter = Sorter(SortDirection::Ascending, CaseSensitivity::Insensitive);

    CHECK(sorter.Precedes(KeyedLine{L"a", 1}, KeyedLine{L"B", 0}));
    CHECK_FALSE(sorter.Precedes(KeyedLine{L"B", 0}, KeyedLine{L"a", 1}));
    CHECK(sorter.Precedes(KeyedLine{L"A", 0}, KeyedLine{L"a", 1}));
    CHECK_FALSE(sorter.Precedes(KeyedLine{L"a", 1}, KeyedLine{L"A", 0}));
}

TEST_CASE("Precedes_WhenKeysDifferAfterANullCharacter_OrdersByLine")
{
    const LineSorter sorter = Sorter(SortDirection::Ascending, CaseSensitivity::Sensitive);
    const std::wstring second(L"a\0b", 3);
    const std::wstring first(L"a\0c", 3);

    CHECK(sorter.Precedes(KeyedLine{first, 0}, KeyedLine{second, 1}));
}

TEST_CASE("Precedes_WhenDescending_ReversesTheOrder")
{
    const LineSorter sorter = Sorter(SortDirection::Descending, CaseSensitivity::Sensitive);

    CHECK(sorter.Precedes(KeyedLine{L"b", 0}, KeyedLine{L"a", 1}));
    CHECK_FALSE(sorter.Precedes(KeyedLine{L"a", 1}, KeyedLine{L"b", 0}));
    CHECK(sorter.Precedes(KeyedLine{L"a", 2}, KeyedLine{L"a", 1}));
    CHECK_FALSE(sorter.Precedes(KeyedLine{L"a", 1}, KeyedLine{L"a", 2}));
}

TEST_CASE("Precedes_WhenAscendingAndLineIsComparedWithItself_ReturnsFalse")
{
    const LineSorter sorter = Sorter(SortDirection::Ascending, CaseSensitivity::Sensitive);
    const KeyedLine line{L"a", 3};

    CHECK_FALSE(sorter.Precedes(line, line));
}

TEST_CASE("Precedes_WhenDescendingAndLineIsComparedWithItself_ReturnsFalse")
{
    const LineSorter sorter = Sorter(SortDirection::Descending, CaseSensitivity::Sensitive);
    const KeyedLine line{L"a", 3};

    CHECK_FALSE(sorter.Precedes(line, line));
}

TEST_CASE("Order_WhenAscending_ReturnsTheIndexesInKeyOrder")
{
    const std::vector<std::wstring> keys{L"c", L"a", L"b"};

    CHECK(Sorter(SortDirection::Ascending, CaseSensitivity::Sensitive).Order(keys) ==
          std::vector<int>{1, 2, 0});
}

TEST_CASE("Order_WhenDescending_ReturnsTheIndexesInReverseKeyOrder")
{
    const std::vector<std::wstring> keys{L"c", L"a", L"b"};

    CHECK(Sorter(SortDirection::Descending, CaseSensitivity::Sensitive).Order(keys) ==
          std::vector<int>{0, 2, 1});
}

TEST_CASE("Order_WhenCaseIsIgnored_KeepsTheLineOrderOfKeysDifferingByCase")
{
    const std::vector<std::wstring> keys{L"b", L"A", L"a", L"B"};

    CHECK(Sorter(SortDirection::Ascending, CaseSensitivity::Insensitive).Order(keys) ==
          std::vector<int>{1, 2, 0, 3});
    CHECK(Sorter(SortDirection::Ascending, CaseSensitivity::Sensitive).Order(keys) ==
          std::vector<int>{1, 3, 2, 0});
}

TEST_CASE("Order_WhenDescendingWithEqualKeys_PutsTheLaterLinesFirst")
{
    const std::vector<std::wstring> keys{L"x", L"y", L"x", L"x"};

    CHECK(Sorter(SortDirection::Descending, CaseSensitivity::Sensitive).Order(keys) ==
          std::vector<int>{1, 3, 2, 0});
}

TEST_CASE("Order_WhenThereAreNoKeys_ReturnsNothing")
{
    CHECK(Sorter(SortDirection::Ascending, CaseSensitivity::Sensitive).Order({}).empty());
}
