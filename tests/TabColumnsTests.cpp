#include "OpenEditor/TabColumns.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <climits>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using OpenEditor::ColumnSpan;
using OpenEditor::PaddingFill;
using OpenEditor::SliceFill;
using OpenEditor::TabColumns;
using OpenEditor::TabScope;
using OpenEditor::TabSnap;
using OpenEditor::VirtualSpace;

// The text with each '|' turned into a null character, which std::wstring_view does not stop at.
std::wstring WithNull(std::wstring_view text)
{
    std::wstring nulled(text);
    std::replace(nulled.begin(), nulled.end(), L'|', L'\0');
    return nulled;
}

} // namespace

TEST_CASE("ColumnOf_WhenLineHasNoTab_ReturnsTheIndex")
{
    const TabColumns columns(4);

    CHECK(columns.ColumnOf(L"abc", 0) == 0);
    CHECK(columns.ColumnOf(L"abc", 2) == 2);
    CHECK(columns.ColumnOf(L"abc", 3) == 3);
}

TEST_CASE("ColumnOf_WhenTabPrecedesTheIndex_JumpsToTheNextTabStop")
{
    const TabColumns columns(4);

    CHECK(columns.ColumnOf(L"\tab", 1) == 4);
    CHECK(columns.ColumnOf(L"a\tb", 2) == 4);
    CHECK(columns.ColumnOf(L"abc\tb", 4) == 4);
    CHECK(columns.ColumnOf(L"abcd\tb", 5) == 8);
    CHECK(columns.ColumnOf(L"\t\tx", 2) == 8);
}

TEST_CASE("ColumnOf_WhenIndexIsPastTheEnd_AddsOneColumnPerMissingCharacter")
{
    const TabColumns columns(4);

    CHECK(columns.ColumnOf(L"ab", 5) == 5);
    CHECK(columns.ColumnOf(L"\t", 3) == 6);
    CHECK(columns.ColumnOf(L"", 2) == 2);
}

TEST_CASE("ColumnOf_WhenIndexIsNegative_ReturnsZero")
{
    const TabColumns columns(4);

    CHECK(columns.ColumnOf(L"abc", -1) == 0);
}

TEST_CASE("ColumnOf_WhenLineHoldsANullCharacter_CountsItAsAnyCharacter")
{
    const TabColumns columns(4);

    CHECK(columns.ColumnOf(WithNull(L"a|\tb"), 3) == 4);
}

TEST_CASE("ColumnOf_WhenTabSpacingIsOneOrEight_UsesThatSpacing")
{
    CHECK(TabColumns(1).ColumnOf(L"\t\tx", 2) == 2);
    CHECK(TabColumns(8).ColumnOf(L"ab\tx", 3) == 8);
}

TEST_CASE("IndexOf_WhenLineHasNoTab_ReturnsTheColumnWithinTheLine")
{
    const TabColumns columns(4);

    CHECK(columns.IndexOf(L"abc", 0, VirtualSpace::Stop) == 0);
    CHECK(columns.IndexOf(L"abc", 2, VirtualSpace::Stop) == 2);
    CHECK(columns.IndexOf(L"abc", 3, VirtualSpace::Stop) == 3);
}

TEST_CASE("IndexOf_WhenColumnIsATabStop_ReturnsTheIndexAfterTheTab")
{
    const TabColumns columns(4);

    CHECK(columns.IndexOf(L"\tab", 4, VirtualSpace::Stop) == 1);
    CHECK(columns.IndexOf(L"a\tb", 4, VirtualSpace::Stop) == 2);
    CHECK(columns.IndexOf(L"a\tb", 5, VirtualSpace::Stop) == 3);
}

TEST_CASE("IndexOf_WhenColumnFallsInsideATab_ReturnsTheIndexAfterTheTab")
{
    const TabColumns columns(4);

    CHECK(columns.IndexOf(L"\tab", 2, VirtualSpace::Stop) == 1);
    CHECK(columns.IndexOf(L"a\tb", 2, VirtualSpace::Stop) == 2);
    CHECK(columns.IndexOf(L"a\tb", 2, VirtualSpace::Extend) == 2);
}

TEST_CASE("IndexOf_WhenColumnIsPastTheEnd_StopsAtTheEndOrCountsVirtualSpaces")
{
    const TabColumns columns(4);

    CHECK(columns.IndexOf(L"ab", 5, VirtualSpace::Stop) == 2);
    CHECK(columns.IndexOf(L"ab", 5, VirtualSpace::Extend) == 5);
    CHECK(columns.IndexOf(L"a\t", 6, VirtualSpace::Stop) == 2);
    CHECK(columns.IndexOf(L"a\t", 6, VirtualSpace::Extend) == 4);
    CHECK(columns.IndexOf(L"", 3, VirtualSpace::Extend) == 3);
}

TEST_CASE("IndexOf_WhenColumnIsNegativeOrZero_ReturnsZero")
{
    const TabColumns columns(4);

    CHECK(columns.IndexOf(L"\tab", 0, VirtualSpace::Extend) == 0);
    CHECK(columns.IndexOf(L"abc", -2, VirtualSpace::Extend) == 0);
}

TEST_CASE("SnapToTab_WhenColumnIsOutsideAnyTab_ReturnsTheColumn")
{
    const TabColumns columns(4);

    CHECK(columns.SnapToTab(L"abc", 0, TabSnap::Before) == 0);
    CHECK(columns.SnapToTab(L"abc", 2, TabSnap::Before) == 2);
    CHECK(columns.SnapToTab(L"abc", 2, TabSnap::After) == 2);
    CHECK(columns.SnapToTab(L"a\tb", 4, TabSnap::Before) == 4);
    CHECK(columns.SnapToTab(L"a\tb", 5, TabSnap::After) == 5);
}

TEST_CASE("SnapToTab_WhenColumnFallsInsideATab_ReturnsTheStartOrTheEndOfTheTab")
{
    const TabColumns columns(4);

    CHECK(columns.SnapToTab(L"a\tb", 2, TabSnap::Before) == 1);
    CHECK(columns.SnapToTab(L"a\tb", 3, TabSnap::Before) == 1);
    CHECK(columns.SnapToTab(L"a\tb", 2, TabSnap::After) == 4);
    CHECK(columns.SnapToTab(L"\tb", 1, TabSnap::Before) == 0);
    CHECK(columns.SnapToTab(L"\t\tb", 6, TabSnap::Before) == 4);
    CHECK(columns.SnapToTab(L"\t\tb", 6, TabSnap::After) == 8);
}

TEST_CASE("SnapToTab_WhenColumnIsPastTheEnd_ReturnsTheColumn")
{
    const TabColumns columns(4);

    CHECK(columns.SnapToTab(L"ab", 5, TabSnap::Before) == 5);
    CHECK(columns.SnapToTab(L"\t", 6, TabSnap::Before) == 6);
    CHECK(columns.SnapToTab(L"", 3, TabSnap::After) == 3);
}

TEST_CASE("SnapToTab_WhenColumnIsNegative_ReturnsZero")
{
    const TabColumns columns(4);

    CHECK(columns.SnapToTab(L"\tab", -3, TabSnap::Before) == 0);
    CHECK(columns.SnapToTab(L"abc", -1, TabSnap::After) == 0);
}

TEST_CASE("Tabify_WhenSpacesReachATabStop_ReplacesThemWithATab")
{
    const TabColumns columns(4);

    CHECK(columns.Tabify(L"    x", 0, TabScope::Whole) == L"\tx");
    CHECK(columns.Tabify(L"a   b", 0, TabScope::Whole) == L"a\tb");
    CHECK(columns.Tabify(L"        x", 0, TabScope::Whole) == L"\t\tx");
    CHECK(columns.Tabify(L"    x    y", 0, TabScope::Whole) == L"\tx\t y");
}

TEST_CASE("Tabify_WhenSpacesStopShortOfATabStop_KeepsThem")
{
    const TabColumns columns(4);

    CHECK(columns.Tabify(L"a  b", 0, TabScope::Whole) == L"a  b");
    CHECK(columns.Tabify(L"   ", 0, TabScope::Whole) == L"   ");
    CHECK(columns.Tabify(L"", 0, TabScope::Whole).empty());
}

TEST_CASE("Tabify_WhenTextStartsPastColumnZero_CountsFromThatColumn")
{
    const TabColumns columns(4);

    CHECK(columns.Tabify(L"  x", 2, TabScope::Whole) == L"\tx");
    CHECK(columns.Tabify(L"    x", 2, TabScope::Whole) == L"\t  x");
}

TEST_CASE("Tabify_WhenScopeIsLeading_StopsAtTheFirstNonBlank")
{
    const TabColumns columns(4);

    CHECK(columns.Tabify(L"    x    y", 0, TabScope::Leading) == L"\tx    y");
    CHECK(columns.Tabify(L"x    y", 0, TabScope::Leading) == L"x    y");
}

TEST_CASE("Tabify_WhenTextHoldsANullCharacter_StopsThereUnlessLeadingTextIsCopied")
{
    const TabColumns columns(4);

    CHECK(columns.Tabify(WithNull(L"a|    b"), 0, TabScope::Whole) == L"a");
    CHECK(columns.Tabify(WithNull(L"x|y"), 0, TabScope::Leading) == WithNull(L"x|y"));
}

TEST_CASE("Untabify_WhenTextHasTabs_ExpandsEachToTheNextTabStop")
{
    const TabColumns columns(4);

    CHECK(columns.Untabify(L"\tx", 0, TabScope::Whole) == L"    x");
    CHECK(columns.Untabify(L"a\tb", 0, TabScope::Whole) == L"a   b");
    CHECK(columns.Untabify(L"abcd\tb", 0, TabScope::Whole) == L"abcd    b");
    CHECK(columns.Untabify(L"x\t\ty", 0, TabScope::Whole) == L"x       y");
    CHECK(columns.Untabify(L"", 0, TabScope::Whole).empty());
}

TEST_CASE("Untabify_WhenTextStartsPastColumnZero_CountsFromThatColumn")
{
    const TabColumns columns(4);

    CHECK(columns.Untabify(L"\tx", 2, TabScope::Whole) == L"  x");
    CHECK(columns.Untabify(L"\tx", 4, TabScope::Whole) == L"    x");
}

TEST_CASE("Untabify_WhenScopeIsLeading_StopsAtTheFirstCharacterThatIsNotATab")
{
    const TabColumns columns(4);

    CHECK(columns.Untabify(L"\t\tx\ty", 0, TabScope::Leading) == L"        x\ty");
    CHECK(columns.Untabify(L" \tx", 0, TabScope::Leading) == L" \tx");
}

TEST_CASE("Untabify_WhenTextHoldsANullCharacter_StopsThere")
{
    const TabColumns columns(4);

    CHECK(columns.Untabify(WithNull(L"a|\tb"), 0, TabScope::Whole) == L"a");
    CHECK(columns.Untabify(WithNull(L"\tx|y"), 0, TabScope::Leading) == WithNull(L"    x|y"));
}

TEST_CASE("Slice_WhenFillIsExact_ReturnsTheCharactersBetweenTheColumns")
{
    const TabColumns columns(4);

    CHECK(columns.Slice(L"abcdef", ColumnSpan{1, 3}, SliceFill::Exact) == L"bc");
    CHECK(columns.Slice(L"abc", ColumnSpan{1, INT_MAX}, SliceFill::Exact) == L"bc");
    CHECK(columns.Slice(L"a\tb", ColumnSpan{0, 4}, SliceFill::Exact) == L"a\t");
    CHECK(columns.Slice(L"a\tb", ColumnSpan{2, 5}, SliceFill::Exact) == L"b");
}

TEST_CASE("Slice_WhenSpanStartsPastTheEnd_ReturnsNothingOrOnlyPadding")
{
    const TabColumns columns(4);

    CHECK(columns.Slice(L"ab", ColumnSpan{5, 7}, SliceFill::Exact).empty());
    CHECK(columns.Slice(L"ab", ColumnSpan{5, 7}, SliceFill::Padded) == L"  ");
    CHECK(columns.Slice(L"", ColumnSpan{0, 3}, SliceFill::Padded) == L"   ");
}

TEST_CASE("Slice_WhenSpanEndsBeforeItStarts_ReturnsAnEmptyText")
{
    const TabColumns columns(4);

    CHECK(columns.Slice(L"abcdef", ColumnSpan{4, 1}, SliceFill::Exact).empty());
    CHECK(columns.Slice(L"abcdef", ColumnSpan{4, 1}, SliceFill::Padded).empty());
}

TEST_CASE("Constructor_WhenTabSpacingIsBelowOne_ThrowsInvalidArgument")
{
    CHECK_THROWS_AS(TabColumns(0), std::invalid_argument);
    CHECK_THROWS_AS(TabColumns(-4), std::invalid_argument);
}

TEST_CASE("Slice_WhenFillIsPadded_ExpandsTabsAndPadsToTheSpanWidth")
{
    const TabColumns columns(4);

    CHECK(columns.Slice(L"a\tb", ColumnSpan{2, 5}, SliceFill::Padded) == L"  b");
    CHECK(columns.Slice(L"ab", ColumnSpan{1, 4}, SliceFill::Padded) == L"b  ");
    CHECK(columns.Slice(L"abcdef", ColumnSpan{1, 3}, SliceFill::Padded) == L"bc");
}

TEST_CASE("Padding_WhenFillIsSpaces_ReturnsOneSpacePerColumn")
{
    const TabColumns columns(4);

    CHECK(columns.Padding(ColumnSpan{2, 7}, PaddingFill::Spaces) == L"     ");
    CHECK(columns.Padding(ColumnSpan{0, 1}, PaddingFill::Spaces) == L" ");
}

TEST_CASE("Padding_WhenFillIsTabs_PutsATabPerTabStopReachedThenSpaces")
{
    const TabColumns columns(4);

    CHECK(columns.Padding(ColumnSpan{2, 11}, PaddingFill::Tabs) == L"\t\t   ");
    CHECK(columns.Padding(ColumnSpan{0, 8}, PaddingFill::Tabs) == L"\t\t");
    CHECK(columns.Padding(ColumnSpan{0, 3}, PaddingFill::Tabs) == L"   ");
    CHECK(columns.Padding(ColumnSpan{3, 4}, PaddingFill::Tabs) == L"\t");
}

TEST_CASE("Padding_WhenFillIsTabsAndBothColumnsAreInTheSameTabCell_ReturnsOnlyTheSpacesBetweenThem")
{
    const TabColumns columns(4);

    CHECK(columns.Padding(ColumnSpan{5, 7}, PaddingFill::Tabs) == L"  ");
    CHECK(columns.Padding(ColumnSpan{1, 2}, PaddingFill::Tabs) == L" ");
}

TEST_CASE("Padding_WhenSpanIsEmptyOrEndsBeforeItStarts_ReturnsAnEmptyText")
{
    const TabColumns columns(4);

    CHECK(columns.Padding(ColumnSpan{3, 3}, PaddingFill::Tabs).empty());
    CHECK(columns.Padding(ColumnSpan{6, 2}, PaddingFill::Spaces).empty());
    CHECK(columns.Padding(ColumnSpan{6, 2}, PaddingFill::Tabs).empty());
}
