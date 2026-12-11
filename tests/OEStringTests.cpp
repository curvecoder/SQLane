#include "Text/OEString.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <climits>
#include <stdexcept>
#include <string>
#include <string_view>

using Text::OEString;

namespace {

constexpr const char* TooLong = "OEString: data is too long.";

template <typename T> std::basic_string<T> Str(std::string_view ascii)
{
    return {ascii.begin(), ascii.end()};
}

template <typename T> std::basic_string<T> Contents(const OEString<T>& s)
{
    if (s.length() == 0) {
        return {};
    }
    return {s.data(), s.length()};
}

template <typename T> OEString<T> CopyOf(const OEString<T>& s)
{
    return s;
}

template <typename T> OEString<T> Owned(std::string_view ascii)
{
    const std::basic_string<T> text = Str<T>(ascii);
    return OEString<T>(text.c_str());
}

} // namespace

static_assert(OEString<char>::maxlen == INT_MAX - 1);
static_assert(OEString<wchar_t>::maxlen == INT_MAX - 1);

TEST_CASE_TEMPLATE("OEString_WhenDefault_IsEmptyWithoutBuffer", T, char, wchar_t)
{
    const OEString<T> s;

    CHECK(s.length() == 0);
    CHECK(s.size() == 0);
    CHECK(s.capacity() == 0);
    CHECK(s.data() == nullptr);
}

TEST_CASE_TEMPLATE("OEString_WhenGivenTerminatedText_CopiesItIntoARoundedBuffer", T, char, wchar_t)
{
    const std::basic_string<T> source = Str<T>("abc");

    const OEString<T> s(source.c_str());

    CHECK(Contents(s) == source);
    CHECK(s.capacity() == 16);
    CHECK(s.data() != source.data());
}

TEST_CASE_TEMPLATE("OEString_WhenGivenALength_CopiesThatManyCharacters", T, char, wchar_t)
{
    const std::basic_string<T> source = Str<T>("abcdef");

    const OEString<T> s(source.c_str(), 3);

    CHECK(Contents(s) == Str<T>("abc"));
}

TEST_CASE_TEMPLATE("OEString_WhenGivenAZeroLength_HasNoBuffer", T, char, wchar_t)
{
    const std::basic_string<T> source = Str<T>("abc");

    const OEString<T> s(source.c_str(), 0);

    CHECK(s.length() == 0);
    CHECK(s.capacity() == 0);
    CHECK(s.data() == nullptr);
}

TEST_CASE_TEMPLATE("Copy_WhenSourceOwnsItsText_SharesTheBuffer", T, char, wchar_t)
{
    const OEString<T> source = Owned<T>("abc");

    const OEString<T> copy = CopyOf(source);

    CHECK(Contents(copy) == Str<T>("abc"));
    CHECK(copy.data() == source.data());
    CHECK(copy.capacity() == source.capacity());
}

TEST_CASE_TEMPLATE("Copy_WhenChanged_LeavesTheSourceIntact", T, char, wchar_t)
{
    const OEString<T> source = Owned<T>("abc");
    OEString<T> copy(source);

    copy.append(T('x'));

    CHECK(Contents(source) == Str<T>("abc"));
    CHECK(Contents(copy) == Str<T>("abcx"));
    CHECK(copy.data() != source.data());
}

TEST_CASE_TEMPLATE("Assign_WhenSourceIsExternal_PointsToTheSameText", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("abcdef");
    OEString<T> source;
    source.assign_static(external.data(), external.size());
    OEString<T> target = Owned<T>("xyz");

    target = source;

    CHECK(target.data() == external.data());
    CHECK(target.length() == 6);
    CHECK(target.capacity() == 0);
}

TEST_CASE_TEMPLATE("Assign_WhenGivenItself_KeepsTheText", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abc");
    const OEString<T>& same = s;

    s.assign(same);

    CHECK(Contents(s) == Str<T>("abc"));
}

TEST_CASE_TEMPLATE("Assign_WhenSourceIsEmpty_EmptiesTheTarget", T, char, wchar_t)
{
    OEString<T> target = Owned<T>("abc");
    const OEString<T> empty;

    target.assign(empty);

    CHECK(target.length() == 0);
    CHECK(target.capacity() == 0);
    CHECK(target.data() == nullptr);
}

TEST_CASE_TEMPLATE("Assign_WhenTargetWasShared_ReleasesOnlyItsShare", T, char, wchar_t)
{
    const OEString<T> first = Owned<T>("abc");
    OEString<T> second(first);

    second = Owned<T>("xyz");

    CHECK(Contents(first) == Str<T>("abc"));
    CHECK(Contents(second) == Str<T>("xyz"));
}

TEST_CASE_TEMPLATE("AssignText_WhenExact_AllocatesExactlyTheLength", T, char, wchar_t)
{
    const std::basic_string<T> source = Str<T>("abcde");
    OEString<T> s;

    s.assign(source.c_str(), 5, true);

    CHECK(Contents(s) == source);
    CHECK(s.capacity() == 5);
}

TEST_CASE_TEMPLATE("AssignText_WhenNotExact_RoundsTheCapacityUpToSixteen", T, char, wchar_t)
{
    const std::basic_string<T> source(40, T('a'));
    OEString<T> one;
    OEString<T> sixteen;
    OEString<T> seventeen;

    one.assign(source.c_str(), 1);
    sixteen.assign(source.c_str(), 16);
    seventeen.assign(source.c_str(), 17);

    CHECK(one.capacity() == 16);
    CHECK(sixteen.capacity() == 16);
    CHECK(seventeen.capacity() == 32);
}

TEST_CASE_TEMPLATE("AssignText_WhenTheBufferIsUniqueAndLargeEnough_ReusesIt", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abcdef");
    const T* const buffer = s.data();
    const std::basic_string<T> source = Str<T>("xy");

    s.assign(source.c_str(), 2);

    CHECK(Contents(s) == source);
    CHECK(s.data() == buffer);
    CHECK(s.capacity() == 16);
}

TEST_CASE_TEMPLATE("AssignText_WhenTheBufferIsShared_KeepsTheCapacityAndLeavesTheCopy", T, char, wchar_t)
{
    const std::basic_string<T> longText(20, T('a'));
    const OEString<T> first(longText.c_str());
    OEString<T> second(first);
    const std::basic_string<T> source = Str<T>("xy");

    second.assign(source.c_str(), 2);

    CHECK(Contents(first) == longText);
    CHECK(Contents(second) == source);
    CHECK(second.capacity() == 32);
    CHECK(second.data() != first.data());
}

TEST_CASE_TEMPLATE("AssignText_WhenLengthIsZero_EmptiesTheString", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abc");
    const std::basic_string<T> source = Str<T>("xyz");

    s.assign(source.c_str(), 0);

    CHECK(s.length() == 0);
    CHECK(s.capacity() == 0);
    CHECK(s.data() == nullptr);
}

TEST_CASE_TEMPLATE("AssignText_WhenLengthIsOmitted_ReadsUpToTheTerminator", T, char, wchar_t)
{
    const std::basic_string<T> source = Str<T>("hello");
    OEString<T> s;

    s.assign(source.c_str());

    CHECK(Contents(s) == source);
}

TEST_CASE_TEMPLATE("AssignText_WhenExternal_CopiesIntoItsOwnBuffer", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("abcdef");
    OEString<T> s;
    s.assign_static(external.data(), external.size());
    const std::basic_string<T> source = Str<T>("xy");

    s.assign(source.c_str(), 2);

    CHECK(Contents(s) == source);
    CHECK(s.capacity() == 16);
    CHECK(s.data() != external.data());
    CHECK(external == Str<T>("abcdef"));
}

TEST_CASE_TEMPLATE("AssignStatic_WhenGivenText_PointsToItWithoutCopy", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("abcdef");
    OEString<T> s;

    s.assign_static(external.data(), 4);

    CHECK(s.data() == external.data());
    CHECK(s.length() == 4);
    CHECK(s.capacity() == 0);
    CHECK(Contents(s) == Str<T>("abcd"));
}

TEST_CASE_TEMPLATE("AssignStatic_WhenTheStringOwnedABuffer_LeavesItsCopies", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("ext");
    OEString<T> s = Owned<T>("abc");
    const OEString<T> copy(s);

    s.assign_static(external.data(), external.size());

    CHECK(Contents(copy) == Str<T>("abc"));
    CHECK(s.data() == external.data());
}

TEST_CASE_TEMPLATE("AssignStatic_WhenLengthIsZero_KeepsThePointerAndIsEmpty", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("abc");
    OEString<T> s;

    s.assign_static(external.data(), 0);

    CHECK(s.length() == 0);
    CHECK(s.data() == external.data());
}

TEST_CASE_TEMPLATE("AssignStatic_WhenLengthExceedsTheMaximum_ThrowsLengthError", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("abc");
    OEString<T> s;

    CHECK_THROWS_WITH_AS(s.assign_static(external.data(), OEString<T>::maxlen + 1), TooLong,
                         std::runtime_error);
}

TEST_CASE_TEMPLATE("AppendChar_WhenEmpty_AllocatesSixteen", T, char, wchar_t)
{
    OEString<T> s;

    s.append(T('a'));

    CHECK(Contents(s) == Str<T>("a"));
    CHECK(s.capacity() == 16);
}

TEST_CASE_TEMPLATE("AppendChar_WhenFull_GrowsToTheNextMultipleOfSixteen", T, char, wchar_t)
{
    const std::basic_string<T> sixteen(16, T('a'));
    OEString<T> s(sixteen.c_str());

    s.append(T('b'));

    CHECK(Contents(s) == sixteen + T('b'));
    CHECK(s.capacity() == 32);
}

TEST_CASE_TEMPLATE("AppendChar_WhenExternal_CopiesTheTextFirst", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("ab");
    OEString<T> s;
    s.assign_static(external.data(), external.size());

    s.append(T('c'));

    CHECK(Contents(s) == Str<T>("abc"));
    CHECK(s.capacity() == 16);
    CHECK(external == Str<T>("ab"));
}

TEST_CASE_TEMPLATE("AppendText_WhenLengthIsZero_ChangesNothing", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("ab");
    OEString<T> s;
    s.assign_static(external.data(), external.size());
    const std::basic_string<T> source = Str<T>("xyz");

    s.append(source.c_str(), 0);

    CHECK(s.data() == external.data());
    CHECK(s.length() == 2);
}

TEST_CASE_TEMPLATE("AppendText_WhenGivenCharacters_AddsThemAndGrows", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abc");
    const std::basic_string<T> source(20, T('x'));

    s.append(source.c_str(), source.size());

    CHECK(Contents(s) == Str<T>("abc") + source);
    CHECK(s.capacity() == 32);
}

TEST_CASE_TEMPLATE("AppendString_WhenOtherIsEmpty_ChangesNothing", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abc");
    const T* const buffer = s.data();
    const OEString<T> empty;

    s.append(empty);

    CHECK(Contents(s) == Str<T>("abc"));
    CHECK(s.data() == buffer);
}

TEST_CASE_TEMPLATE("AppendString_WhenOtherIsExternal_AddsItsText", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("def");
    OEString<T> other;
    other.assign_static(external.data(), external.size());
    OEString<T> s = Owned<T>("abc");

    s.append(other);

    CHECK(Contents(s) == Str<T>("abcdef"));
    CHECK(Contents(other) == Str<T>("def"));
}

TEST_CASE_TEMPLATE("Insert_WhenPositionIsPastTheEnd_ThrowsOutOfRange", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abc");
    const std::basic_string<T> source = Str<T>("x");

    CHECK_THROWS_WITH_AS(s.insert(4, source.c_str(), 1), "OEString<T>::insert: invalid subscript.",
                         std::out_of_range);
}

TEST_CASE_TEMPLATE("Insert_WhenLengthIsZero_IgnoresThePosition", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abc");
    const std::basic_string<T> source = Str<T>("x");

    s.insert(10, source.c_str(), 0);

    CHECK(Contents(s) == Str<T>("abc"));
}

TEST_CASE_TEMPLATE("Insert_WhenPositionIsInsideOrAtTheEnds_PlacesTheText", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("ace");
    const std::basic_string<T> b = Str<T>("b");
    const std::basic_string<T> d = Str<T>("d");
    const std::basic_string<T> start = Str<T>("<");
    const std::basic_string<T> end = Str<T>(">");

    s.insert(1, b.c_str(), 1);
    s.insert(3, d.c_str(), 1);
    s.insert(0, start.c_str(), 1);
    s.insert(6, end.c_str(), 1);

    CHECK(Contents(s) == Str<T>("<abcde>"));
}

TEST_CASE_TEMPLATE("Insert_WhenLengthIsOmitted_ReadsUpToTheTerminator", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("ad");
    const std::basic_string<T> source = Str<T>("bc");

    s.insert(1, source.c_str());

    CHECK(Contents(s) == Str<T>("abcd"));
}

TEST_CASE_TEMPLATE("Insert_WhenExternal_CopiesTheTextFirst", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("ac");
    OEString<T> s;
    s.assign_static(external.data(), external.size());
    const std::basic_string<T> source = Str<T>("b");

    s.insert(1, source.c_str(), 1);

    CHECK(Contents(s) == Str<T>("abc"));
    CHECK(external == Str<T>("ac"));
}

TEST_CASE_TEMPLATE("Insert_WhenShared_LeavesTheCopy", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("ac");
    const OEString<T> copy(s);
    const std::basic_string<T> source = Str<T>("b");

    s.insert(1, source.c_str(), 1);

    CHECK(Contents(s) == Str<T>("abc"));
    CHECK(Contents(copy) == Str<T>("ac"));
}

TEST_CASE_TEMPLATE("Replace_WhenPositionIsOutOfRange_ThrowsOutOfRange", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abc");

    CHECK_THROWS_WITH_AS(s.replace(3, T('x')), "OEString<T>::replace: invalid subscript.", std::out_of_range);
}

TEST_CASE_TEMPLATE("Replace_WhenExternal_ChangesOnlyItsOwnCopy", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("abc");
    OEString<T> s;
    s.assign_static(external.data(), external.size());

    s.replace(1, T('x'));

    CHECK(Contents(s) == Str<T>("axc"));
    CHECK(external == Str<T>("abc"));
    CHECK(s.capacity() == 16);
}

TEST_CASE_TEMPLATE("Replace_WhenShared_LeavesTheCopy", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abc");
    const OEString<T> copy(s);

    s.replace(0, T('x'));

    CHECK(Contents(s) == Str<T>("xbc"));
    CHECK(Contents(copy) == Str<T>("abc"));
}

TEST_CASE_TEMPLATE("Erase_WhenFromIsPastTheEnd_ThrowsOutOfRange", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abc");

    CHECK_THROWS_WITH_AS(s.erase(4, 1), "OEString<T>::erase: invalid subscript.", std::out_of_range);
}

TEST_CASE_TEMPLATE("Erase_WhenFromIsTheEnd_ChangesNothing", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abc");
    const T* const buffer = s.data();

    s.erase(3);

    CHECK(Contents(s) == Str<T>("abc"));
    CHECK(s.data() == buffer);
}

TEST_CASE_TEMPLATE("Erase_WhenFromTheStartToTheEnd_EmptiesTheString", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abc");

    s.erase(0);

    CHECK(s.length() == 0);
    CHECK(s.capacity() == 0);
    CHECK(s.data() == nullptr);
}

TEST_CASE_TEMPLATE("Erase_WhenTheTailOfOwnedText_ReallocatesToTheRemainingLength", T, char, wchar_t)
{
    const std::basic_string<T> longText = Str<T>("abcdefghijklmnopqrst");
    OEString<T> s(longText.c_str());
    const OEString<T> copy(s);

    s.erase(5);

    CHECK(Contents(s) == Str<T>("abcde"));
    CHECK(s.capacity() == 16);
    CHECK(Contents(copy) == longText);
}

TEST_CASE_TEMPLATE("Erase_WhenTheTailOfExternalText_ShortensWithoutCopy", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("abcdef");
    OEString<T> s;
    s.assign_static(external.data(), external.size());

    s.erase(2, 10);

    CHECK(Contents(s) == Str<T>("ab"));
    CHECK(s.data() == external.data());
    CHECK(s.capacity() == 0);
}

TEST_CASE_TEMPLATE("Erase_WhenTheHeadOfExternalText_AdvancesThePointer", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("abcdef");
    OEString<T> s;
    s.assign_static(external.data(), external.size());

    s.erase(0, 2);

    CHECK(Contents(s) == Str<T>("cdef"));
    CHECK(s.data() == &external.at(2));
    CHECK(s.capacity() == 0);
}

TEST_CASE_TEMPLATE("Erase_WhenTheMiddleOfOwnedText_KeepsTheCapacity", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abcdef");
    const OEString<T> copy(s);

    s.erase(1, 2);

    CHECK(Contents(s) == Str<T>("adef"));
    CHECK(s.capacity() == 16);
    CHECK(Contents(copy) == Str<T>("abcdef"));
}

TEST_CASE_TEMPLATE("Erase_WhenTheMiddleOfExternalText_CopiesTheTextFirst", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("abcdef");
    OEString<T> s;
    s.assign_static(external.data(), external.size());

    s.erase(2, 2);

    CHECK(Contents(s) == Str<T>("abef"));
    CHECK(s.capacity() == 16);
    CHECK(external == Str<T>("abcdef"));
}

TEST_CASE_TEMPLATE("Truncate_WhenTrailingWhiteSpace_RemovesIt", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("a b \t\r\n\v\f");

    s.truncate();

    CHECK(Contents(s) == Str<T>("a b"));
}

TEST_CASE_TEMPLATE("Truncate_WhenOnlyWhiteSpace_LeavesAnEmptyString", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("   ");

    s.truncate();

    CHECK(s.length() == 0);
}

TEST_CASE_TEMPLATE("Truncate_WhenExternal_ShortensWithoutCopy", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("ab  ");
    OEString<T> s;
    s.assign_static(external.data(), external.size());

    s.truncate();

    CHECK(Contents(s) == Str<T>("ab"));
    CHECK(s.data() == external.data());
    CHECK(external == Str<T>("ab  "));
}

TEST_CASE_TEMPLATE("Truncate_WhenEmpty_DoesNothing", T, char, wchar_t)
{
    OEString<T> s;

    s.truncate();

    CHECK(s.length() == 0);
    CHECK(s.data() == nullptr);
}

TEST_CASE("Truncate_WhenTheLastByteIsNotAscii_KeepsIt")
{
    // A UTF-8 line ending with a no-break space (C2 A0): neither byte is white space.
    const std::string external = "a\xC2\xA0";
    OEString<char> s;
    s.assign_static(external.data(), external.size());

    s.truncate();

    CHECK(s.length() == 3);
}

TEST_CASE_TEMPLATE("Reserve_WhenLargerThanTheText_KeepsItAndRoundsTheCapacity", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abc");

    const T* const buffer = s.reserve(20);

    CHECK(buffer == s.data());
    CHECK(Contents(s) == Str<T>("abc"));
    CHECK(s.capacity() == 32);
}

TEST_CASE_TEMPLATE("Reserve_WhenSmallerThanTheText_ChangesNothing", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abcdef");
    const T* const before = s.data();

    const T* const buffer = s.reserve(2);

    CHECK(buffer == before);
    CHECK(Contents(s) == Str<T>("abcdef"));
    CHECK(s.capacity() == 16);
}

TEST_CASE_TEMPLATE("Reserve_WhenSmallerThanASharedText_GivesABufferOfItsOwn", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abcdef");
    const OEString<T> copy(s);

    T* const buffer = s.reserve(2);
    *buffer = T('x');

    CHECK(Contents(copy) == Str<T>("abcdef"));
    CHECK(Contents(s) == Str<T>("xbcdef"));
    CHECK(s.capacity() == 16);
}

TEST_CASE_TEMPLATE("Reserve_WhenSmallerThanAnExternalText_CopiesIt", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("abcdef");
    OEString<T> s;
    s.assign_static(external.data(), external.size());

    const T* const buffer = s.reserve(2);

    CHECK(buffer != external.data());
    CHECK(Contents(s) == Str<T>("abcdef"));
    CHECK(s.capacity() == 16);
}

TEST_CASE_TEMPLATE("Reserve_WhenBelowTheCapacity_ReallocatesSmaller", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abc");
    static_cast<void>(s.reserve(40));

    static_cast<void>(s.reserve(5));

    CHECK(s.capacity() == 16);
    CHECK(Contents(s) == Str<T>("abc"));
}

TEST_CASE_TEMPLATE("Reserve_WhenExternal_CopiesTheText", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("abc");
    OEString<T> s;
    s.assign_static(external.data(), external.size());

    const T* const buffer = s.reserve(10);

    CHECK(buffer != external.data());
    CHECK(Contents(s) == Str<T>("abc"));
    CHECK(s.capacity() == 16);
}

TEST_CASE_TEMPLATE("SetLength_WhenWithinTheCapacity_KeepsThatManyCharacters", T, char, wchar_t)
{
    OEString<T> s;
    T* const buffer = s.reserve(10);
    const std::basic_string<T> source = Str<T>("xy");
    std::copy(source.begin(), source.end(), buffer);

    s.set_length(2);

    CHECK(Contents(s) == Str<T>("xy"));
}

TEST_CASE_TEMPLATE("SetLength_WhenBeyondTheCapacity_ThrowsLengthError", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abc");

    CHECK_THROWS_WITH_AS(s.set_length(17), TooLong, std::runtime_error);
}

TEST_CASE_TEMPLATE("SetLength_WhenExternal_AcceptsOnlyZero", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("abc");
    OEString<T> s;
    s.assign_static(external.data(), external.size());

    CHECK_THROWS_WITH_AS(s.set_length(1), TooLong, std::runtime_error);
    s.set_length(0);
    CHECK(s.length() == 0);
}

TEST_CASE_TEMPLATE("At_WhenInRange_ReturnsTheCharacter", T, char, wchar_t)
{
    const OEString<T> s = Owned<T>("abc");

    CHECK(s.at(0) == T('a'));
    CHECK(s.at(2) == T('c'));
}

TEST_CASE_TEMPLATE("At_WhenOutOfRange_ThrowsOutOfRange", T, char, wchar_t)
{
    const OEString<T> s = Owned<T>("abc");

    CHECK_THROWS_WITH_AS(static_cast<void>(s.at(3)), "OEString<T>::at: invalid subscript.",
                         std::out_of_range);
}

TEST_CASE_TEMPLATE("Last_WhenNotEmpty_ReturnsTheLastCharacter", T, char, wchar_t)
{
    const OEString<T> s = Owned<T>("abc");

    CHECK(s.last() == T('c'));
}

TEST_CASE_TEMPLATE("Last_WhenEmpty_ThrowsOutOfRange", T, char, wchar_t)
{
    const OEString<T> s;

    CHECK_THROWS_WITH_AS(static_cast<void>(s.last()), "OEString<T>::at: invalid subscript.",
                         std::out_of_range);
}

TEST_CASE_TEMPLATE("Cleanup_WhenShared_LeavesTheCopy", T, char, wchar_t)
{
    OEString<T> s = Owned<T>("abc");
    const OEString<T> copy(s);

    s.cleanup();

    CHECK(s.length() == 0);
    CHECK(s.capacity() == 0);
    CHECK(s.data() == nullptr);
    CHECK(Contents(copy) == Str<T>("abc"));
}

TEST_CASE_TEMPLATE("Cleanup_WhenExternal_ForgetsTheText", T, char, wchar_t)
{
    const std::basic_string<T> external = Str<T>("abc");
    OEString<T> s;
    s.assign_static(external.data(), external.size());

    s.cleanup();

    CHECK(s.data() == nullptr);
    CHECK(s.length() == 0);
    CHECK(external == Str<T>("abc"));
}
