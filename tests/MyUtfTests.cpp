#include "Text/MyUtf.h"

#include <doctest/doctest.h>

#include <limits>

TEST_CASE("is_right_to_left_lang_WhenHebrewLetter_ReturnsTrue")
{
    CHECK(Text::is_right_to_left_lang(L'\x05D0'));
}

TEST_CASE("is_right_to_left_lang_WhenArabicPresentationForm_ReturnsTrue")
{
    CHECK(Text::is_right_to_left_lang(L'\xFB50'));
}

TEST_CASE("is_right_to_left_lang_WhenLatinLetter_ReturnsFalse")
{
    CHECK_FALSE(Text::is_right_to_left_lang(L'a'));
}

TEST_CASE("is_right_to_left_lang_WhenOldPersianSign_ReturnsFalse")
{
    constexpr unsigned long oldPersianSign = 0x103A0;
    // A UTF-16 wchar_t (Windows) cannot hold a code point outside the basic plane: the case exists only
    // where wchar_t holds whole code points.
    if constexpr (static_cast<unsigned long>(std::numeric_limits<wchar_t>::max()) >= oldPersianSign) {
        // Old Persian cuneiform is written from left to right (Unicode bidi class L).
        CHECK_FALSE(Text::is_right_to_left_lang(static_cast<wchar_t>(oldPersianSign)));
    }
}
