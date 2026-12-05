/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2004 Aleksey Kochetov

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
*/

#include "SqlNumber.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <numeric>
#include <string>
#include <string_view>

namespace SqlValues {

namespace {

// expByte = exp + 192 when positive, 63 - exp when negative: the high bit is the sign.
constexpr int ExpBiasPositive = 192;
constexpr int ExpBiasNegative = 63;

// --- Wire format of one byte -------------------------------------------------------------------

bool IsNegativeEncoding(unsigned expByte)
{
    return expByte < SqlNumber::ZeroByte;
}

int ExponentOf(unsigned expByte)
{
    const int value = static_cast<int>(expByte);
    return IsNegativeEncoding(expByte) ? ExpBiasNegative - value : value - ExpBiasPositive;
}

unsigned char ExponentByte(int exponent, bool negative)
{
    return static_cast<unsigned char>(negative ? ExpBiasNegative - exponent : exponent + ExpBiasPositive);
}

// The base-100 digit a mantissa byte carries; outside 0..99 when the byte is malformed.
int MantissaDigit(unsigned byte, bool negative)
{
    const int value = static_cast<int>(byte);
    return negative ? 101 - value : value - 1;
}

char MantissaByte(unsigned char digit, bool negative)
{
    return static_cast<char>(negative ? 101 - digit : digit + 1);
}

// --- Ordering ----------------------------------------------------------------------------------

int SignOf(const SqlNumber& number)
{
    if (number.IsZero()) {
        return 0;
    }
    return number.neg ? -1 : 1;
}

auto SignificantDigitsEnd(const SqlNumber& number)
{
    return std::next(number.digits.cbegin(), number.len);
}

// Whether the significant digits of `first` sort before those of `second`. No trailing zeros are stored,
// so a digit sequence that is a prefix of the other is the smaller one, as a lexicographical order has it.
bool DigitsPrecede(const SqlNumber& first, const SqlNumber& second)
{
    return std::lexicographical_compare(first.digits.cbegin(), SignificantDigitsEnd(first),
                                        second.digits.cbegin(), SignificantDigitsEnd(second));
}

// Magnitudes of two non-zero numbers.
int CompareMagnitudes(const SqlNumber& left, const SqlNumber& right)
{
    if (left.exp != right.exp) {
        return left.exp < right.exp ? -1 : 1;
    }
    if (DigitsPrecede(left, right)) {
        return -1;
    }
    return DigitsPrecede(right, left) ? 1 : 0;
}

// --- Canonical text ----------------------------------------------------------------------------

// The decimal digits of the mantissa, two per base-100 digit, leading and trailing zeros included.
std::string DecimalDigits(const SqlNumber& number)
{
    std::string decimal;
    decimal.reserve(2 * static_cast<std::size_t>(number.len));
    std::for_each(number.digits.cbegin(), SignificantDigitsEnd(number), [&decimal](unsigned char digit) {
        decimal += static_cast<char>('0' + (digit / 10));
        decimal += static_cast<char>('0' + (digit % 10));
    });
    return decimal;
}

struct DecimalParts {
    std::string integer;
    std::string fraction;
};

// value == 0.<decimal> * 10^point, so point is the position of the decimal point inside decimal.
DecimalParts SplitAtPoint(const std::string& decimal, int point)
{
    if (point <= 0) {
        return {"0", std::string(static_cast<std::size_t>(-point), '0') + decimal};
    }
    const auto integerLength = static_cast<std::size_t>(point);
    if (integerLength >= decimal.size()) {
        return {decimal + std::string(integerLength - decimal.size(), '0'), std::string()};
    }
    return {decimal.substr(0, integerLength), decimal.substr(integerLength)};
}

std::string WithoutLeadingZeros(const std::string& integer)
{
    const std::size_t first = integer.find_first_not_of('0');
    return first == std::string::npos ? std::string("0") : integer.substr(first);
}

std::string WithoutTrailingZeros(const std::string& fraction)
{
    const std::size_t last = fraction.find_last_not_of('0');
    return last == std::string::npos ? std::string() : fraction.substr(0, last + 1);
}

} // namespace

bool SqlNumber::Decode(const unsigned char* num, int size, SqlNumber& out)
{
    out.SetZero();
    if (num == nullptr || size <= 0 || MaxBytes < size) {
        return false;
    }

    // Copied so the bytes are read through a bounded view rather than by pointer arithmetic.
    std::array<char, MaxBytes> buffer{};
    std::copy_n(num, size, buffer.begin());
    const std::string_view bytes(buffer.data(), static_cast<std::size_t>(size));

    const unsigned expByte = static_cast<unsigned char>(bytes.front());
    if (bytes.size() == 1) {
        return expByte == ZeroByte; // the single legal one-byte encoding is zero
    }

    const bool isNeg = IsNegativeEncoding(expByte);
    std::size_t count = 0;
    for (const char byte : bytes.substr(1)) {
        const unsigned value = static_cast<unsigned char>(byte);
        if (isNeg && value == Terminator) {
            break; // end of a negative; anything after it is not ours
        }

        const int digit = MantissaDigit(value, isNeg);
        if (digit < 0 || 99 < digit) {
            return false;
        }
        out.digits.at(count) = static_cast<unsigned char>(digit);
        ++count;
    }

    // Trailing zero pairs are not significant.
    // The digits past `count` are still zero from SetZero, so the search may start at the end.
    const auto lastSignificant = std::find_if(out.digits.crbegin(), out.digits.crend(),
                                              [](unsigned char digit) { return digit != 0; });
    count = static_cast<std::size_t>(std::distance(lastSignificant, out.digits.crend()));
    if (count == 0) {
        return true; // a negative zero normalises to zero
    }

    out.len = static_cast<unsigned char>(count);
    out.exp = static_cast<signed char>(ExponentOf(expByte));
    out.neg = isNeg;
    return true;
}

SqlNumber SqlNumber::FromOciBytes(const unsigned char* num, int size)
{
    SqlNumber out;
    Decode(num, size, out);
    return out;
}

int SqlNumber::ToOciBytes(unsigned char* num, int size) const
{
    if (num == nullptr || size < 1) {
        return 0;
    }

    std::string encoded;
    if (IsZero()) {
        encoded += static_cast<char>(ZeroByte);
    } else {
        encoded += static_cast<char>(ExponentByte(exp, neg));
        std::for_each(digits.cbegin(), SignificantDigitsEnd(*this),
                      [this, &encoded](unsigned char digit) { encoded += MantissaByte(digit, neg); });
        if (neg && len < MaxDigits) {
            encoded += static_cast<char>(Terminator);
        }
    }

    const auto need = static_cast<int>(encoded.size());
    if (size < need) {
        return 0;
    }
    std::copy(encoded.cbegin(), encoded.cend(), num);
    return need;
}

int SqlNumber::Compare(const SqlNumber& other) const
{
    const int sign = SignOf(*this);
    const int otherSign = SignOf(other);
    if (sign != otherSign) {
        return sign < otherSign ? -1 : 1; // zero sits above every negative, below every positive
    }
    return sign * CompareMagnitudes(*this, other);
}

bool SqlNumber::ToDouble(double& out) const
{
    // Horner over the base-100 digits, least significant first: t == 0.d1d2...
    const double mantissa =
        std::accumulate(std::make_reverse_iterator(SignificantDigitsEnd(*this)), digits.crend(), 0.0,
                        [](double t, unsigned char digit) { return (t + digit) / 100.0; });

    const double magnitude = mantissa * std::pow(100.0, static_cast<double>(exp));
    if (!std::isfinite(magnitude)) {
        return false;
    }

    out = neg ? -magnitude : magnitude;
    return true;
}

std::string SqlNumber::ToCanonical() const
{
    if (IsZero()) {
        return "0";
    }

    const DecimalParts parts = SplitAtPoint(DecimalDigits(*this), 2 * static_cast<int>(exp));
    const std::string fraction = WithoutTrailingZeros(parts.fraction);

    std::string out = neg ? "-" : "";
    out += WithoutLeadingZeros(parts.integer);
    if (!fraction.empty()) {
        out += '.';
        out += fraction;
    }
    return out;
}

} // namespace SqlValues
