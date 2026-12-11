/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2004 Aleksey
 * Kochetov

    This program is free software; you can redistribute it and/or modify
    it under the terms
 * of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the
 * License, or
    (at your option) any later version.

    This program is distributed in the hope that it
 * will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should
 * have received a copy of the GNU General Public License
    along with this program; if not, write to the
 * Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
*/

#include "SqlValue.h"

#include "SqlArena.h"
#include "SqlNumber.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <ios>
#include <iterator>
#include <limits>
#include <locale>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>

namespace SqlValues {

namespace {

template <typename T> int ThreeWay(const T& left, const T& right)
{
    if (left < right) {
        return -1;
    }
    if (right < left) {
        return 1;
    }
    return 0;
}

// Byte order as memcmp gives it (char_traits<char> compares as unsigned char), then the shorter first.
int CompareBytes(std::string_view left, std::string_view right)
{
    return ThreeWay(left.compare(right), 0);
}

// NaN sorts after every real value and -0.0 equals 0.0 - the order a grid reader expects.
template <typename T> int CompareReal(T left, T right)
{
    const bool leftNan = std::isnan(left);
    const bool rightNan = std::isnan(right);
    if (leftNan || rightNan) {
        return ThreeWay(leftNan, rightNan);
    }
    return ThreeWay(left, right);
}

// A malformed body reads as nullptr: it sorts before a well-formed one, and two of them tie.
template <typename T, typename Order> int ComparePresent(const T* left, const T* right, Order order)
{
    if (left == right) {
        return 0;
    }
    if (nullptr == left) {
        return -1;
    }
    if (nullptr == right) {
        return 1;
    }
    return order(*left, *right);
}

template <typename Key> auto ByKey(Key key)
{
    return [key](const auto& left, const auto& right) { return ThreeWay(key(left), key(right)); };
}

// tzRegion is a fixed field with a separate length byte; never trust the length past the field,
// whatever wrote it.
std::string_view RegionOf(const SqlTimestamp& timestamp)
{
    return {timestamp.tzRegion.data(),
            std::min<std::size_t>(timestamp.tzRegion.size(), timestamp.tzRegionLen)};
}

auto DateKey(const SqlDate& date)
{
    return std::make_tuple(date.year, date.month, date.day, date.hour, date.minute, date.second);
}

// Wall-clock order first, the offset only as a tiebreak; the region by length, then by bytes.
auto TimestampKey(const SqlTimestamp& timestamp)
{
    const std::string_view region = RegionOf(timestamp);
    return std::tuple_cat(DateKey(timestamp),
                          std::make_tuple(timestamp.fsec, timestamp.tzHour, timestamp.tzMinute,
                                          timestamp.tzFlags, region.size(), region));
}

auto IntervalYmKey(const SqlIntervalYm& interval)
{
    return std::make_tuple(interval.years, interval.months);
}

auto IntervalDsKey(const SqlIntervalDs& interval)
{
    return std::make_tuple(interval.days, interval.hours, interval.minutes, interval.seconds, interval.fsec);
}

// Called for kinds other than Null only, which always have a header (see SqlValue::m_kind).
std::string_view BodyOf(const SqlValue& value)
{
    return {static_cast<const char*>(value.Body()), value.Header()->len};
}

// A BINARY_FLOAT or BINARY_DOUBLE whose body has the wrong size sorts before a readable one, and
// two of them by their bytes.
template <typename T>
int CompareBinary(const SqlValue& left, const SqlValue& right, bool (SqlValue::*read)(T&) const)
{
    T leftValue{};
    T rightValue{};
    const bool leftRead = (left.*read)(leftValue);
    const bool rightRead = (right.*read)(rightValue);
    if (leftRead && rightRead) {
        return CompareReal(leftValue, rightValue);
    }
    if (leftRead || rightRead) {
        return ThreeWay(leftRead, rightRead);
    }
    return CompareBytes(BodyOf(left), BodyOf(right));
}

// The typed body when the kind matches and the size is the struct's, nullptr otherwise. A kind
// other than Null implies a header (see SqlValue::m_kind).
template <typename T> const T* BodyAs(const SqlValue& value, bool kindMatches)
{
    if (!kindMatches || sizeof(T) != value.Header()->len) {
        return nullptr;
    }
    return static_cast<const T*>(value.Body());
}

template <typename T> bool CopyBody(const SqlValue& value, bool kindMatches, T& out)
{
    const T* body = BodyAs<T>(value, kindMatches);
    if (nullptr == body) {
        return false;
    }
    std::memcpy(&out, body, sizeof(out));
    return true;
}

SqlArena::CellOffset StoreHeader(SqlArena& arena, const SqlValueHeader& header)
{
    const SqlArena::CellOffset offset = arena.Allocate(sizeof(SqlValueHeader) + header.len);
    if (SqlArena::NullOffset != offset) {
        std::memcpy(arena.At(offset), &header, sizeof(header));
    }
    return offset;
}

// printf's %0<width>d: the zeros go between the sign and the digits, the sign counting in the width.
struct ZeroPadded {
    int value = 0;
    int width = 0;
};

std::ostream& operator<<(std::ostream& out, ZeroPadded number)
{
    return out << std::setfill('0') << std::internal << std::setw(number.width) << number.value;
}

// Numbers written the same way whatever the global locale: no grouping, '.' as the decimal point.
std::ostringstream ClassicStream()
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    return out;
}

// YYYY-MM-DD.
std::ostream& operator<<(std::ostream& out, const SqlDate& date)
{
    return out << ZeroPadded{date.year, 4} << '-' << ZeroPadded{date.month, 2} << '-'
               << ZeroPadded{date.day, 2};
}

// YYYY-MM-DD HH24:MI:SS.
std::string WallClock(const SqlDate& date)
{
    std::ostringstream out = ClassicStream();
    out << date << ' ' << ZeroPadded{date.hour, 2} << ':' << ZeroPadded{date.minute, 2} << ':'
        << ZeroPadded{date.second, 2};
    return out.str();
}

// YYYY-MM-DD HH24:MI:SS.FF9.
std::string WallClock(const SqlTimestamp& timestamp)
{
    std::ostringstream out = ClassicStream();
    out << WallClock(static_cast<const SqlDate&>(timestamp)) << '.' << ZeroPadded{timestamp.fsec, 9};
    return out.str();
}

std::string DateLiteral(const SqlDate& date, bool ansi)
{
    // An ANSI DATE literal carries no time part - Oracle accepts only 'YYYY-MM-DD' between the
    // quotes - so it is available exactly for a midnight DATE, which is the common shape of a
    // column that really holds a day. Anything with a time keeps the explicit format model.
    if (ansi && 0 == date.hour && 0 == date.minute && 0 == date.second) {
        std::ostringstream out = ClassicStream();
        out << "DATE '" << date << '\'';
        return out.str();
    }
    return "TO_DATE('" + WallClock(date) + "','YYYY-MM-DD HH24:MI:SS')";
}

// ANSI TIMESTAMP takes the same wall-clock text and needs no format model, so it is always
// available for a zone-less timestamp. There is no ANSI literal that carries a zone, which is why
// ZonedTimestampLiteral ignores the option entirely.
std::string TimestampLiteral(const SqlTimestamp& timestamp, bool ansi)
{
    const std::string wall = WallClock(timestamp);
    if (ansi) {
        return "TIMESTAMP '" + wall + "'";
    }
    return "TO_TIMESTAMP('" + wall + "','YYYY-MM-DD HH24:MI:SS.FF')";
}

std::string ZonedTimestampLiteral(const SqlTimestamp& timestamp)
{
    const std::string_view region = RegionOf(timestamp);
    std::ostringstream out = ClassicStream();
    out << "TO_TIMESTAMP_TZ('" << WallClock(timestamp) << ' ';
    if (0 != (timestamp.tzFlags & etfRegion) && !region.empty()) {
        out << region << "','YYYY-MM-DD HH24:MI:SS.FF TZR')";
        return out.str();
    }
    // OCI puts the sign of an offset on both tzHour and tzMinute, so a -05:30 zone arrives as
    // tzHour=-5, tzMinute=-30, and a -00:30 zone as a zero hour and -30 minutes: the offset is west
    // when either field is negative, and both are written as magnitudes.
    const bool west = timestamp.tzHour < 0 || timestamp.tzMinute < 0;
    out << (west ? '-' : '+') << ZeroPadded{std::abs(timestamp.tzHour), 2} << ':'
        << ZeroPadded{std::abs(timestamp.tzMinute), 2} << "','YYYY-MM-DD HH24:MI:SS.FF TZH:TZM')";
    return out.str();
}

std::string IntervalYmLiteral(const SqlIntervalYm& interval)
{
    const bool negative = std::min(interval.years, interval.months) < 0;
    std::ostringstream out = ClassicStream();
    out << "INTERVAL '" << (negative ? "-" : "") << std::abs(interval.years) << '-'
        << std::abs(interval.months) << "' YEAR(9) TO MONTH";
    return out.str();
}

std::string IntervalDsLiteral(const SqlIntervalDs& interval)
{
    const bool negative =
        std::min({interval.days, interval.hours, interval.minutes, interval.seconds, interval.fsec}) < 0;
    std::ostringstream out = ClassicStream();
    out << "INTERVAL '" << (negative ? "-" : "") << std::abs(interval.days) << ' ' << std::abs(interval.hours)
        << ':' << std::abs(interval.minutes) << ':' << std::abs(interval.seconds) << '.'
        << ZeroPadded{std::abs(interval.fsec), 9} << "' DAY(9) TO SECOND(9)";
    return out.str();
}

// Oracle spells out NaN and the infinities; there is no %g form that would round-trip them.
// max_digits10 significant digits (9 for a float, 17 for a double) do round-trip every other value.
template <typename T> std::string RealLiteral(T value, std::string_view type, char suffix)
{
    if (std::isnan(value)) {
        return std::string(type) + "_NAN";
    }
    if (std::isinf(value)) {
        return (value < 0 ? "-" : "") + std::string(type) + "_INFINITY";
    }
    std::ostringstream out = ClassicStream();
    out << std::setprecision(std::numeric_limits<T>::max_digits10) << value << suffix;
    return out.str();
}

template <typename T>
std::string BinaryLiteral(const SqlValue& value, bool (SqlValue::*read)(T&) const, std::string_view type,
                          char suffix)
{
    T number{};
    if (!(value.*read)(number)) {
        return "NULL";
    }
    return RealLiteral(number, type, suffix);
}

template <typename T, typename Literal> std::string LiteralOf(const T* body, Literal literal)
{
    return nullptr == body ? std::string("NULL") : literal(*body);
}

std::string QuotedLiteral(std::string_view text)
{
    std::string out = "'";
    out.reserve(text.size() + 2);
    for (const char character : text) {
        if ('\'' == character) {
            out += '\''; // Oracle escapes a quote by doubling it
        }
        out += character;
    }
    out += '\'';
    return out;
}

std::string HexLiteral(std::string_view bytes)
{
    constexpr std::string_view digits = "0123456789ABCDEF";
    std::string out = "HEXTORAW('";
    for (const char character : bytes) {
        const auto byte = static_cast<unsigned char>(character);
        out += digits.at(byte >> 4U);
        out += digits.at(byte & 0x0FU);
    }
    out += "')";
    return out;
}

} // namespace

int SqlValueBand(SqlValueKind kind)
{
    switch (kind) {
    case SqlValueKind::Null:
        return evbNull;
    case SqlValueKind::Number:
    case SqlValueKind::BinaryFloat:
    case SqlValueKind::BinaryDouble:
        return evbNumeric;
    case SqlValueKind::Date:
    case SqlValueKind::Timestamp:
    case SqlValueKind::TimestampTz:
    case SqlValueKind::TimestampLtz:
        return evbTemporal;
    case SqlValueKind::IntervalYm:
    case SqlValueKind::IntervalDs:
        return evbInterval;
    case SqlValueKind::Text:
        return evbText;
    case SqlValueKind::Raw:
        return evbRaw;
    default:
        return evbUnsupported;
    }
}

SqlValue::SqlValue(const void* payload)
    : m_data(payload),
      m_kind(nullptr == payload
                 ? SqlValueKind::Null
                 : static_cast<SqlValueKind>(static_cast<const SqlValueHeader*>(payload)->kind))
{
}

const SqlValueHeader* SqlValue::Header() const
{
    return static_cast<const SqlValueHeader*>(m_data);
}

const void* SqlValue::Body() const
{
    if (nullptr == m_data) {
        return nullptr;
    }
    return std::next(static_cast<const char*>(m_data), static_cast<std::ptrdiff_t>(sizeof(SqlValueHeader)));
}

std::size_t SqlValue::PayloadBytes() const
{
    return nullptr == m_data ? 0 : sizeof(SqlValueHeader) + Header()->len;
}

bool SqlValue::IsTruncated() const
{
    return nullptr != m_data && 0 != (Header()->flags & evfTruncated);
}

const char* SqlValue::Text(std::size_t& len) const
{
    const bool textual =
        SqlValueKind::Text == m_kind || SqlValueKind::Raw == m_kind || SqlValueKind::Unsupported == m_kind;
    if (!textual) {
        len = 0;
        return nullptr;
    }
    len = Header()->len;
    return static_cast<const char*>(Body());
}

const SqlNumber* SqlValue::Number() const
{
    return BodyAs<SqlNumber>(*this, SqlValueKind::Number == m_kind);
}

const SqlDate* SqlValue::Date() const
{
    return BodyAs<SqlDate>(*this, SqlValueKind::Date == m_kind);
}

const SqlTimestamp* SqlValue::Timestamp() const
{
    const bool temporal = SqlValueKind::Timestamp == m_kind || SqlValueKind::TimestampTz == m_kind ||
                          SqlValueKind::TimestampLtz == m_kind;
    return BodyAs<SqlTimestamp>(*this, temporal);
}

const SqlIntervalYm* SqlValue::IntervalYm() const
{
    return BodyAs<SqlIntervalYm>(*this, SqlValueKind::IntervalYm == m_kind);
}

const SqlIntervalDs* SqlValue::IntervalDs() const
{
    return BodyAs<SqlIntervalDs>(*this, SqlValueKind::IntervalDs == m_kind);
}

bool SqlValue::BinaryFloat(float& out) const
{
    return CopyBody(*this, SqlValueKind::BinaryFloat == m_kind, out);
}

bool SqlValue::BinaryDouble(double& out) const
{
    return CopyBody(*this, SqlValueKind::BinaryDouble == m_kind, out);
}

SqlArena::CellOffset SqlValue::Store(SqlArena& arena, SqlValueKind kind, SqlValueBody body, unsigned flags)
{
    if (SqlValueKind::Null == kind) {
        return SqlArena::NullOffset; // use StoreNull(); a NULL has no body
    }
    if (SqlValueHeader::MaxLen < body.size || (0 != body.size && nullptr == body.data)) {
        return SqlArena::NullOffset;
    }

    const SqlArena::CellOffset offset =
        StoreHeader(arena, SqlValueHeader{static_cast<unsigned char>(kind), static_cast<unsigned char>(flags),
                                          static_cast<unsigned short>(body.size), SqlArena::NullOffset});
    if (SqlArena::NullOffset != offset && 0 != body.size) {
        std::memcpy(arena.At(offset + static_cast<SqlArena::CellOffset>(sizeof(SqlValueHeader))), body.data,
                    body.size);
    }
    return offset;
}

SqlArena::CellOffset SqlValue::StoreText(SqlArena& arena, const char* text, std::size_t len, unsigned flags)
{
    return Store(arena, SqlValueKind::Text, SqlValueBody{text, len}, flags);
}

// SqlNumber has no padding (asserted in SqlNumber.h), so its bytes are its value.
SqlArena::CellOffset SqlValue::StoreNumber(SqlArena& arena, const SqlNumber& num)
{
    return StorePod(arena, SqlValueKind::Number, num);
}

// The Null kind is deliberately unreachable through Store(): a NULL has no body, and letting one
// through there would produce a payload that claims a kind of Null while carrying bytes that no
// reader knows how to interpret. StoreNull is the only door, and it opens onto a header-only
// payload - 8 bytes, allocated once and shared by every NULL cell that points at it. textOffset
// starts empty: the caller decides which marker to park there.
SqlArena::CellOffset SqlValue::StoreNull(SqlArena& arena, unsigned flags)
{
    return StoreHeader(arena, SqlValueHeader{static_cast<unsigned char>(SqlValueKind::Null),
                                             static_cast<unsigned char>(flags), 0, SqlArena::NullOffset});
}

int SqlValue::Compare(const SqlValue& other) const
{
    if (m_kind != other.m_kind) {
        // Different bands order by band; the same band with different kinds by kind ordinal.
        return ThreeWay(std::make_tuple(SqlValueBand(m_kind), m_kind),
                        std::make_tuple(SqlValueBand(other.m_kind), other.m_kind));
    }

    switch (m_kind) {
    case SqlValueKind::Number:
        return ComparePresent(Number(), other.Number(), [](const SqlNumber& left, const SqlNumber& right) {
            return left.Compare(right);
        });
    case SqlValueKind::BinaryFloat:
        return CompareBinary(*this, other, &SqlValue::BinaryFloat);
    case SqlValueKind::BinaryDouble:
        return CompareBinary(*this, other, &SqlValue::BinaryDouble);
    case SqlValueKind::Date:
        return ComparePresent(Date(), other.Date(), ByKey(DateKey));
    case SqlValueKind::Timestamp:
    case SqlValueKind::TimestampTz:
    case SqlValueKind::TimestampLtz:
        return ComparePresent(Timestamp(), other.Timestamp(), ByKey(TimestampKey));
    case SqlValueKind::IntervalYm:
        return ComparePresent(IntervalYm(), other.IntervalYm(), ByKey(IntervalYmKey));
    case SqlValueKind::IntervalDs:
        return ComparePresent(IntervalDs(), other.IntervalDs(), ByKey(IntervalDsKey));
    case SqlValueKind::Text:
    case SqlValueKind::Raw:
    case SqlValueKind::Unsupported:
        return CompareBytes(BodyOf(*this), BodyOf(other));
    default:
        return 0; // two NULLs
    }
}

std::string SqlValue::ToSqlLiteral(unsigned options) const
{
    const bool ansi = 0 != (options & evlAnsiTemporal);
    switch (m_kind) {
    case SqlValueKind::Number:
        return LiteralOf(Number(), [](const SqlNumber& number) { return number.ToCanonical(); });
    case SqlValueKind::BinaryFloat:
        return BinaryLiteral(*this, &SqlValue::BinaryFloat, "BINARY_FLOAT", 'F');
    case SqlValueKind::BinaryDouble:
        return BinaryLiteral(*this, &SqlValue::BinaryDouble, "BINARY_DOUBLE", 'D');
    case SqlValueKind::Date:
        return LiteralOf(Date(), [ansi](const SqlDate& date) { return DateLiteral(date, ansi); });
    case SqlValueKind::Timestamp:
        return LiteralOf(Timestamp(),
                         [ansi](const SqlTimestamp& timestamp) { return TimestampLiteral(timestamp, ansi); });
    case SqlValueKind::TimestampTz:
    case SqlValueKind::TimestampLtz:
        return LiteralOf(Timestamp(), ZonedTimestampLiteral);
    case SqlValueKind::IntervalYm:
        return LiteralOf(IntervalYm(), IntervalYmLiteral);
    case SqlValueKind::IntervalDs:
        return LiteralOf(IntervalDs(), IntervalDsLiteral);
    case SqlValueKind::Text:
        return QuotedLiteral(BodyOf(*this));
    case SqlValueKind::Raw:
        return HexLiteral(BodyOf(*this));
    default:
        return "NULL"; // a NULL, or Unsupported: there is no literal that would round-trip it
    }
}

} // namespace SqlValues
