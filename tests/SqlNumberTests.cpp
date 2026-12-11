#include "SqlValues/SqlNumber.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace {

using Bytes = std::vector<unsigned char>;

SqlValues::SqlNumber Decoded(const Bytes& bytes)
{
    SqlValues::SqlNumber number;
    REQUIRE(SqlValues::SqlNumber::Decode(bytes.data(), static_cast<int>(bytes.size()), number));
    return number;
}

bool Decodes(const Bytes& bytes)
{
    SqlValues::SqlNumber number;
    return SqlValues::SqlNumber::Decode(bytes.data(), static_cast<int>(bytes.size()), number);
}

Bytes Encoded(const SqlValues::SqlNumber& number)
{
    Bytes bytes(SqlValues::SqlNumber::MaxBytes);
    const int written = number.ToOciBytes(bytes.data(), static_cast<int>(bytes.size()));
    bytes.resize(static_cast<std::size_t>(written));
    return bytes;
}

std::string Canonical(const Bytes& bytes)
{
    return Decoded(bytes).ToCanonical();
}

int Compared(const Bytes& left, const Bytes& right)
{
    return Decoded(left).Compare(Decoded(right));
}

// Oracle NUMBER encodings: exponent byte, then one byte per base-100 digit; a negative carries a 102
// terminator unless its mantissa is full.
Bytes Zero()
{
    return {0x80};
}

Bytes One()
{
    return {0xC1, 2};
}

Bytes Two()
{
    return {0xC1, 3};
}

Bytes OneHundredTwentyThree()
{
    return {0xC2, 2, 24};
}

Bytes TwelveAndAHalf()
{
    return {0xC1, 13, 51};
}

Bytes OnePointZeroOne()
{
    return {0xC1, 2, 2};
}

Bytes MinusOne()
{
    return {0x3E, 100, 102};
}

Bytes MinusTwo()
{
    return {0x3E, 99, 102};
}

Bytes MinusHalf()
{
    return {0x3F, 51, 102};
}

} // namespace

TEST_CASE("SqlNumber_WhenDefaultConstructed_IsZero")
{
    const SqlValues::SqlNumber number;

    CHECK(number.IsZero());
    CHECK(number.ToCanonical() == "0");
}

TEST_CASE("Decode_WhenBytesEncodeZero_ReturnsZero")
{
    CHECK(Decoded(Zero()).IsZero());
}

TEST_CASE("Decode_WhenBytesEncodeAPositiveNumber_ReturnsItsDigitsAndExponent")
{
    const SqlValues::SqlNumber number = Decoded(OneHundredTwentyThree());

    CHECK(number.len == 2);
    CHECK(number.exp == 2);
    CHECK_FALSE(number.neg);
    CHECK(number.digits.at(0) == 1);
    CHECK(number.digits.at(1) == 23);
}

TEST_CASE("Decode_WhenBytesEncodeANegativeNumber_StopsAtTheTerminator")
{
    const SqlValues::SqlNumber number = Decoded({0x3D, 100, 78, 102, 5});

    CHECK(number.len == 2);
    CHECK(number.exp == 2);
    CHECK(number.neg);
    CHECK(number.ToCanonical() == "-123");
}

TEST_CASE("Decode_WhenMantissaEndsWithZeroPairs_DropsThem")
{
    CHECK(Decoded({0xC2, 2, 1}).len == 1);
    CHECK(Canonical({0xC2, 2, 1}) == "100");
}

TEST_CASE("Decode_WhenNegativeMantissaIsAllZeros_ReturnsZero")
{
    CHECK(Decoded({0x3E, 101, 102}).IsZero());
}

TEST_CASE("Decode_WhenSizeIsOutOfRange_ReturnsFalse")
{
    CHECK_FALSE(Decodes({}));
    CHECK_FALSE(Decodes(Bytes(22, 2)));
}

TEST_CASE("Decode_WhenPointerIsNull_ReturnsFalse")
{
    SqlValues::SqlNumber number;

    CHECK_FALSE(SqlValues::SqlNumber::Decode(nullptr, 2, number));
}

TEST_CASE("Decode_WhenSingleByteIsNotZero_ReturnsFalse")
{
    CHECK_FALSE(Decodes({0xC1}));
}

TEST_CASE("Decode_WhenMantissaByteIsOutOfRange_ReturnsFalse")
{
    CHECK_FALSE(Decodes({0xC1, 0}));
    CHECK_FALSE(Decodes({0xC1, 101}));
    CHECK_FALSE(Decodes({0x3E, 1, 102}));
}

TEST_CASE("Decode_WhenMantissaIsFull_KeepsTwentyDigits")
{
    Bytes bytes(21, 100);
    bytes.at(0) = 0xC1;

    const SqlValues::SqlNumber number = Decoded(bytes);

    CHECK(number.len == SqlValues::SqlNumber::MaxDigits);
}

TEST_CASE("Decode_WhenBytesAreMalformed_LeavesTheOutputAtZero")
{
    SqlValues::SqlNumber number = Decoded(One());
    const Bytes malformed = {0xC1, 0};

    CHECK_FALSE(SqlValues::SqlNumber::Decode(malformed.data(), 2, number));

    CHECK(number.IsZero());
}

TEST_CASE("FromOciBytes_WhenBytesAreMalformed_ReturnsZero")
{
    const Bytes malformed = {0xC1, 0};

    CHECK(SqlValues::SqlNumber::FromOciBytes(malformed.data(), 2).IsZero());
    CHECK(SqlValues::SqlNumber::FromOciBytes(TwelveAndAHalf().data(), 3).ToCanonical() == "12.5");
}

TEST_CASE("ToOciBytes_WhenNumberIsDecoded_ReturnsTheSameBytes")
{
    for (const Bytes& bytes :
         {Zero(), One(), OneHundredTwentyThree(), TwelveAndAHalf(), MinusOne(), MinusHalf()}) {
        CHECK(Encoded(Decoded(bytes)) == bytes);
    }
}

TEST_CASE("ToOciBytes_WhenNegativeMantissaIsFull_OmitsTheTerminator")
{
    Bytes bytes(21, 2);
    bytes.at(0) = 0x3E;

    CHECK(Encoded(Decoded(bytes)) == bytes);
}

TEST_CASE("ToOciBytes_WhenTargetIsTooSmall_WritesNothing")
{
    std::array<unsigned char, 2> target = {0, 0};

    CHECK(Decoded(MinusOne()).ToOciBytes(target.data(), 2) == 0);
    CHECK(Decoded(One()).ToOciBytes(target.data(), 0) == 0);
    CHECK(Decoded(One()).ToOciBytes(nullptr, 2) == 0);
}

TEST_CASE("Compare_WhenOneSideIsZero_OrdersZeroBetweenTheSigns")
{
    CHECK(Compared(Zero(), Zero()) == 0);
    CHECK(Compared(Zero(), One()) < 0);
    CHECK(Compared(Zero(), MinusOne()) > 0);
    CHECK(Compared(One(), Zero()) > 0);
    CHECK(Compared(MinusOne(), Zero()) < 0);
}

TEST_CASE("Compare_WhenSignsDiffer_OrdersTheNegativeFirst")
{
    CHECK(Compared(MinusOne(), One()) < 0);
    CHECK(Compared(One(), MinusOne()) > 0);
}

TEST_CASE("Compare_WhenBothArePositive_OrdersByMagnitude")
{
    CHECK(Compared(One(), OneHundredTwentyThree()) < 0);
    CHECK(Compared(OneHundredTwentyThree(), One()) > 0);
    CHECK(Compared(One(), Two()) < 0);
    CHECK(Compared(One(), OnePointZeroOne()) < 0);
    CHECK(Compared(OnePointZeroOne(), One()) > 0);
    CHECK(Compared(One(), One()) == 0);
}

TEST_CASE("Compare_WhenBothAreNegative_ReversesTheMagnitudeOrder")
{
    CHECK(Compared(MinusOne(), MinusTwo()) > 0);
    CHECK(Compared(MinusTwo(), MinusOne()) < 0);
}

TEST_CASE("ToDouble_WhenNumberIsFinite_ReturnsItsValue")
{
    double value = -1.0;

    REQUIRE(Decoded(TwelveAndAHalf()).ToDouble(value));
    CHECK(value == doctest::Approx(12.5));
    REQUIRE(Decoded(MinusHalf()).ToDouble(value));
    CHECK(value == doctest::Approx(-0.5));
    REQUIRE(Decoded(Zero()).ToDouble(value));
    CHECK(value == 0.0);
}

TEST_CASE("ToCanonical_WhenNumberHasAFraction_WritesAPlainDecimal")
{
    CHECK(Canonical(TwelveAndAHalf()) == "12.5");
    CHECK(Canonical({0xC0, 51}) == "0.5");
    CHECK(Canonical({0xC0, 6}) == "0.05");
    CHECK(Canonical({0xBF, 2}) == "0.0001");
    CHECK(Canonical(MinusHalf()) == "-0.5");
    CHECK(Canonical({0xC2, 2, 2, 51}) == "101.5");
}

TEST_CASE("ToCanonical_WhenNumberIsAnInteger_WritesNoDecimalPoint")
{
    CHECK(Canonical(One()) == "1");
    CHECK(Canonical({0xC2, 11}) == "1000");
    CHECK(Canonical({0xC4, 2}) == "1000000");
    CHECK(Canonical(OneHundredTwentyThree()) == "123");
    CHECK(Canonical(MinusOne()) == "-1");
}
