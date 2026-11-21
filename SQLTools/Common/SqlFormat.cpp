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

#include "SqlFormat.h"

#include "SqlNumber.h"
#include "SqlValue.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <iomanip>
#include <iterator>
#include <locale>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>

namespace Common {
namespace {

// Case-insensitive token matching, so "dd", "DD" and "Dd" all resolve the same element.
constexpr char ToUpper(char c)
{
    return ('a' <= c && c <= 'z') ? static_cast<char>((c - 'a') + 'A') : c;
}

// The minimum number of characters a decimal is zero-filled to; 0 for no padding.
struct Width {
    std::size_t characters = 0;
};

// printf's "%0*d": the sign counts towards the width.
std::string PaddedDecimal(int value, Width width)
{
    const long long wide = value;
    std::string digits = std::to_string(wide < 0 ? -wide : wide);
    const std::size_t sign = wide < 0 ? 1 : 0;
    if (digits.size() + sign < width.characters) {
        digits.insert(0, width.characters - sign - digits.size(), '0');
    }
    return wide < 0 ? '-' + digits : digits;
}

// The leading `digits` of the nine-digit nanosecond field, as FFn writes them.
std::string FractionDigits(int nanoseconds, std::size_t digits)
{
    return PaddedDecimal(nanoseconds, Width{9}).substr(0, digits);
}

// One resolved element of a picture: the text it renders and the picture characters it consumes.
struct PictureField {
    std::string text;
    std::size_t length = 0;
};

// FF, or FF1 to FF9.
struct FractionToken {
    std::size_t digits = 9;
    std::size_t length = 2;
};

// Reading position in a datetime or interval picture. The three pictures share its rules: a quoted
// literal is copied verbatim with its quotes stripped, and FF takes an optional digit count.
class PictureCursor {
public:
    explicit PictureCursor(std::string_view picture) : m_picture(picture) {}

    [[nodiscard]] bool AtEnd() const { return m_position >= m_picture.size(); }

    [[nodiscard]] bool Matches(std::string_view token) const
    {
        const std::string_view rest = m_picture.substr(m_position);
        return rest.size() >= token.size() && std::equal(token.begin(), token.end(), rest.begin(),
                                                         [](char t, char p) { return t == ToUpper(p); });
    }

    [[nodiscard]] std::optional<FractionToken> FractionAt() const
    {
        if (!Matches("FF")) {
            return std::nullopt;
        }
        const std::size_t next = m_position + 2;
        if (next < m_picture.size() && '1' <= m_picture[next] && m_picture[next] <= '9') {
            return FractionToken{static_cast<std::size_t>(m_picture[next] - '0'), 3};
        }
        return FractionToken{};
    }

    // A literal + or - written just before the current element is that element's sign.
    [[nodiscard]] bool FollowsSign() const
    {
        return 0 < m_position && ('+' == m_picture[m_position - 1] || '-' == m_picture[m_position - 1]);
    }

    bool CopyQuoted(std::string& out)
    {
        if ('"' != m_picture[m_position]) {
            return false;
        }
        const std::size_t close = m_picture.find('"', m_position + 1);
        const std::size_t end = std::string_view::npos == close ? m_picture.size() : close;
        out.append(m_picture.substr(m_position + 1, end - m_position - 1));
        m_position = std::string_view::npos == close ? end : close + 1;
        return true;
    }

    void Skip(std::size_t length) { m_position += length; }

    char Take()
    {
        const char c = m_picture[m_position];
        ++m_position;
        return c;
    }

private:
    std::string_view m_picture;
    std::size_t m_position = 0;
};

// The first token the picture starts with at the cursor, nullptr when none does. An index rather than
// an iterator variable: std::array's iterator is a pointer with GCC's library and a class with MSVC's.
template <typename Token, std::size_t Count>
const Token* FirstMatch(const std::array<Token, Count>& tokens, const PictureCursor& cursor)
{
    const auto index = static_cast<std::size_t>(std::distance(
        tokens.cbegin(), std::find_if(tokens.cbegin(), tokens.cend(),
                                      [&cursor](const Token& t) { return cursor.Matches(t.text); })));
    return Count == index ? nullptr : &tokens.at(index);
}

// ---- Gregorian calendar ----

bool IsLeap(int year)
{
    return (0 == year % 4 && 0 != year % 100) || 0 == year % 400;
}

int DaysInMonth(int year, int month)
{
    constexpr std::array<int, 12> days{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (2 == month && IsLeap(year)) {
        return 29;
    }
    return (1 <= month && month <= 12) ? days.at(static_cast<std::size_t>(month - 1)) : 0;
}

constexpr std::array<std::string_view, 12> MonthNames{"JANUARY",   "FEBRUARY", "MARCH",    "APRIL",
                                                      "MAY",       "JUNE",     "JULY",     "AUGUST",
                                                      "SEPTEMBER", "OCTOBER",  "NOVEMBER", "DECEMBER"};
constexpr std::array<std::string_view, 7> DayNames{"SUNDAY",   "MONDAY", "TUESDAY", "WEDNESDAY",
                                                   "THURSDAY", "FRIDAY", "SATURDAY"};

// The decoded value a datetime picture reads: a DATE has no fraction and no zone, a TIMESTAMP has no
// zone, and a TIMESTAMP WITH (LOCAL) TIME ZONE has both.
struct TemporalFields {
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    std::optional<int> nanoseconds;
    const SqlTimestamp* zone = nullptr;
};

TemporalFields FieldsOf(const SqlDate& date)
{
    TemporalFields fields;
    fields.year = date.year;
    fields.month = date.month;
    fields.day = date.day;
    fields.hour = date.hour;
    fields.minute = date.minute;
    fields.second = date.second;
    return fields;
}

int AbsoluteYear(const TemporalFields& f)
{
    return std::abs(f.year);
}

int Hour12(const TemporalFields& f)
{
    const int hour = f.hour % 12;
    return 0 == hour ? 12 : hour;
}

// An out-of-range month reads as January, as it always has.
std::string_view MonthName(const TemporalFields& f)
{
    return MonthNames.at((1 <= f.month && f.month <= 12) ? static_cast<std::size_t>(f.month - 1) : 0);
}

// Zeller's congruence, mapped to 0 == Sunday .. 6 == Saturday. The last modulo keeps the index in
// range for the years before Christ, where the truncating % of C++ yields negative remainders.
std::string_view DayName(const TemporalFields& f)
{
    int month = f.month;
    int year = f.year;
    if (month < 3) {
        month += 12;
        --year;
    }
    const int k = year % 100;
    const int j = year / 100;
    const int saturdayBased = (f.day + ((13 * (month + 1)) / 5) + k + (k / 4) + (j / 4) + (5 * j)) % 7;
    return DayNames.at(static_cast<std::size_t>((((saturdayBased + 6) % 7) + 7) % 7));
}

// The day of the year, 1 to 366.
int DayOfYear(const TemporalFields& f)
{
    int days = f.day;
    for (int month = 1; month < f.month; ++month) {
        days += DaysInMonth(f.year, month);
    }
    return days;
}

// "+hh" or "-hh": the sign of a zone offset is the sign of its hour.
std::string SignedHour(int hour)
{
    return (hour < 0 ? "-" : "+") + PaddedDecimal(std::abs(hour), Width{2});
}

std::string ZoneHour(const TemporalFields& f)
{
    return SignedHour(nullptr == f.zone ? 0 : static_cast<int>(f.zone->tzHour));
}

std::string ZoneMinute(const TemporalFields& f)
{
    return PaddedDecimal(nullptr == f.zone ? 0 : std::abs(static_cast<int>(f.zone->tzMinute)), Width{2});
}

// The region name when the value carries one, otherwise the numeric offset; nothing without a zone.
std::string ZoneRegion(const TemporalFields& f)
{
    if (nullptr == f.zone) {
        return {};
    }
    const SqlTimestamp& zone = *f.zone;
    const std::size_t length = std::min<std::size_t>(std::size(zone.tzRegion), zone.tzRegionLen);
    if (0 != (zone.tzFlags & etfRegion) && 0 < length) {
        return {std::data(zone.tzRegion), length};
    }
    return SignedHour(static_cast<int>(zone.tzHour)) + ':' +
           PaddedDecimal(std::abs(static_cast<int>(zone.tzMinute)), Width{2});
}

std::string Year4(const TemporalFields& f)
{
    return PaddedDecimal(AbsoluteYear(f), Width{4});
}

std::string Year2(const TemporalFields& f)
{
    return PaddedDecimal(AbsoluteYear(f) % 100, Width{2});
}

std::string Hour12Field(const TemporalFields& f)
{
    return PaddedDecimal(Hour12(f), Width{2});
}

std::string DottedMeridian(const TemporalFields& f)
{
    return f.hour < 12 ? "A.M." : "P.M.";
}

std::string Meridian(const TemporalFields& f)
{
    return f.hour < 12 ? "AM" : "PM";
}

std::string DottedEra(const TemporalFields& f)
{
    return f.year > 0 ? "A.D." : "B.C.";
}

std::string Era(const TemporalFields& f)
{
    return f.year > 0 ? "AD" : "BC";
}

// A datetime picture element. `length` is the number of picture characters consumed; it differs from
// the token's own length for SYYYY only, which consumes four and leaves its last Y as a literal.
struct TemporalToken {
    std::string_view text;
    std::size_t length = 0;
    std::string (*render)(const TemporalFields&) = nullptr;
};

// Longest matches first, so MONTH/MON, DAY/DY, SSSSS/SS and HH24/HH never misfire.
constexpr std::array<TemporalToken, 31> TemporalTokens{{
    {"MONTH", 5, [](const TemporalFields& f) { return std::string(MonthName(f)); }},
    {"SSSSS", 5,
     [](const TemporalFields& f) { return std::to_string((f.hour * 3600) + (f.minute * 60) + f.second); }},
    {"HH24", 4, [](const TemporalFields& f) { return PaddedDecimal(f.hour, Width{2}); }},
    {"HH12", 4, Hour12Field},
    {"SYYYY", 4, Year4},
    {"IYYY", 4, Year4},
    {"RRRR", 4, Year4},
    {"YYYY", 4, Year4},
    {"YYY", 3, [](const TemporalFields& f) { return PaddedDecimal(AbsoluteYear(f) % 1000, Width{3}); }},
    {"YY", 2, Year2},
    {"RR", 2, Year2},
    {"MON", 3, [](const TemporalFields& f) { return std::string(MonthName(f).substr(0, 3)); }},
    {"MM", 2, [](const TemporalFields& f) { return PaddedDecimal(f.month, Width{2}); }},
    {"MI", 2, [](const TemporalFields& f) { return PaddedDecimal(f.minute, Width{2}); }},
    {"DAY", 3, [](const TemporalFields& f) { return std::string(DayName(f)); }},
    {"DY", 2, [](const TemporalFields& f) { return std::string(DayName(f).substr(0, 3)); }},
    {"DDD", 3, [](const TemporalFields& f) { return PaddedDecimal(DayOfYear(f), Width{3}); }},
    {"DD", 2, [](const TemporalFields& f) { return PaddedDecimal(f.day, Width{2}); }},
    {"A.M.", 4, DottedMeridian},
    {"P.M.", 4, DottedMeridian},
    {"B.C.", 4, DottedEra},
    {"A.D.", 4, DottedEra},
    {"TZH", 3, ZoneHour},
    {"TZM", 3, ZoneMinute},
    {"TZR", 3, ZoneRegion},
    {"AM", 2, Meridian},
    {"PM", 2, Meridian},
    {"AD", 2, Era},
    {"BC", 2, Era},
    {"SS", 2, [](const TemporalFields& f) { return PaddedDecimal(f.second, Width{2}); }},
    {"HH", 2, Hour12Field},
}};

std::optional<PictureField> TemporalFieldAt(const PictureCursor& cursor, const TemporalFields& fields)
{
    if (const std::optional<FractionToken> fraction = cursor.FractionAt()) {
        // A DATE has no fraction: FF consumes its characters and writes nothing.
        return PictureField{fields.nanoseconds ? FractionDigits(*fields.nanoseconds, fraction->digits)
                                               : std::string(),
                            fraction->length};
    }
    const TemporalToken* token = FirstMatch(TemporalTokens, cursor);
    if (nullptr == token) {
        return std::nullopt;
    }
    return PictureField{token->render(fields), token->length};
}

// The one datetime tokenizer DATE and TIMESTAMP* go through.
std::string RenderTemporal(std::string_view picture, const TemporalFields& fields)
{
    std::string out;
    PictureCursor cursor(picture);
    while (!cursor.AtEnd()) {
        if (cursor.CopyQuoted(out)) {
            continue;
        }
        if (const std::optional<PictureField> field = TemporalFieldAt(cursor, fields)) {
            out += field->text;
            cursor.Skip(field->length);
            continue;
        }
        // X is the local radix character before FF; anything else, a bare Y or D included, is a literal.
        const char c = cursor.Take();
        out += 'X' == ToUpper(c) ? '.' : c;
    }
    return out;
}

// ---- intervals ----

// An interval picture element: the field it writes and its zero-filled width, 0 for no padding.
struct IntervalToken {
    std::string_view text;
    Width width;
    std::size_t field = 0;
};

constexpr std::array<IntervalToken, 6> YearMonthTokens{{
    {"YYYY", Width{4}, 0},
    {"YYY", Width{3}, 0},
    {"YY", Width{2}, 0},
    {"Y", Width{0}, 0},
    {"MM", Width{2}, 1},
    {"M", Width{0}, 1},
}};

constexpr std::array<IntervalToken, 4> DaySecondTokens{{
    {"DD", Width{0}, 0},
    {"HH", Width{2}, 1},
    {"MI", Width{2}, 2},
    {"SS", Width{2}, 3},
}};

// Magnitudes of the interval's fields; the sign is carried once, by `negative`.
struct IntervalFields {
    std::array<int, 4> values{};
    std::optional<int> nanoseconds; // DAY TO SECOND only: FF is a literal in a YEAR TO MONTH picture
    bool negative = false;
};

template <std::size_t Count>
std::optional<PictureField> IntervalFieldAt(const PictureCursor& cursor,
                                            const std::array<IntervalToken, Count>& tokens,
                                            const IntervalFields& fields)
{
    if (const std::optional<FractionToken> fraction = cursor.FractionAt(); fraction && fields.nanoseconds) {
        return PictureField{FractionDigits(*fields.nanoseconds, fraction->digits), fraction->length};
    }
    const IntervalToken* token = FirstMatch(tokens, cursor);
    if (nullptr == token) {
        return std::nullopt;
    }
    return PictureField{PaddedDecimal(fields.values.at(token->field), token->width), token->text.size()};
}

// A negative interval gets one '-' before its first field, unless the picture writes its own sign there.
template <std::size_t Count>
std::string RenderInterval(std::string_view picture, const std::array<IntervalToken, Count>& tokens,
                           const IntervalFields& fields)
{
    std::string out;
    PictureCursor cursor(picture);
    bool signWritten = false;
    while (!cursor.AtEnd()) {
        if (cursor.CopyQuoted(out)) {
            continue;
        }
        const std::optional<PictureField> field = IntervalFieldAt(cursor, tokens, fields);
        if (!field) {
            out += cursor.Take();
            continue;
        }
        if (!signWritten && fields.negative && !cursor.FollowsSign()) {
            out += '-';
        }
        signWritten = true;
        out += field->text;
        cursor.Skip(field->length);
    }
    return out;
}

// ---- numbers ----

bool IsMinimalPicture(std::string_view picture)
{
    std::string compact;
    for (const char c : picture) {
        if (' ' != c && '\t' != c) {
            compact += ToUpper(c);
        }
    }
    return "TM" == compact || "TM9" == compact;
}

struct NumberPicture {
    bool scientific = false; // EEEE
    bool sign = false;       // S
    bool grouped = false;    // G or ','
    bool separated = false;  // a decimal point (D or '.') or V
    bool shifted = false;    // V: the fraction is multiplied into the integer field, no separator
    std::size_t fractionDigits = 0;
    std::string prefix; // currency, written before the number
};

NumberPicture ParseNumberPicture(std::string_view picture)
{
    NumberPicture result;
    for (const char c : picture) {
        switch (ToUpper(c)) {
        case 'S':
            result.sign = true;
            break;
        case '$':
        case 'L':
            result.prefix += '$';
            break;
        case ',':
        case 'G':
            result.grouped = true;
            break;
        case '.':
        case 'D':
            result.separated = true;
            result.shifted = false;
            break;
        case 'V':
            result.separated = true;
            result.shifted = true;
            break;
        case '9':
        case '0':
            result.fractionDigits += result.separated ? 1 : 0;
            break;
        case 'E':
            result.scientific = true;
            break;
        default:
            // Oracle requires quotes for a literal in a number picture: any other character is ignored.
            break;
        }
    }
    return result;
}

// The canonical decimal text of a SqlNumber, split at its point.
struct Decimal {
    bool negative = false;
    std::string integer = "0";
    std::string fraction;
};

Decimal ToDecimal(const SqlNumber& number)
{
    const std::string canonical = number.ToCanonical();
    std::string_view rest = canonical;
    Decimal result;
    if (!rest.empty() && '-' == rest.front()) {
        result.negative = true;
        rest.remove_prefix(1);
    }
    const std::size_t point = rest.find('.');
    if (0 != point && !rest.empty()) {
        result.integer = std::string(rest.substr(0, point));
    }
    if (std::string_view::npos != point) {
        result.fraction = std::string(rest.substr(point + 1));
    }
    return result;
}

std::string AddOne(std::string digits)
{
    const std::size_t last = digits.find_last_not_of('9');
    if (std::string::npos == last) {
        return '1' + std::string(digits.size(), '0');
    }
    ++digits[last];
    std::fill(std::next(digits.begin(), static_cast<std::ptrdiff_t>(last) + 1), digits.end(), '0');
    return digits;
}

// Keeps `keep` digits, zero-padded, rounded half up; a carry out of the first digit adds one digit.
std::string RoundHalfUp(std::string digits, std::size_t keep)
{
    if (digits.size() < keep) {
        digits.resize(keep, '0');
    }
    const bool up = digits.size() > keep && digits[keep] >= '5';
    digits.resize(keep);
    return up ? AddOne(digits) : digits;
}

// The group character every three integer digits, counted from the decimal point.
std::string Grouped(std::string_view integer, char group)
{
    std::string out;
    for (std::size_t i = 0; i < integer.size(); ++i) {
        if (0 < i && 0 == (integer.size() - i) % 3) {
            out += group;
        }
        out += integer[i];
    }
    return out;
}

std::string WithDecimalChar(std::string text, char decimal)
{
    std::replace(text.begin(), text.end(), '.', decimal);
    return text;
}

// Significant digits and the power of ten of the first one, as EEEE writes them.
struct Scaled {
    std::string digits;
    int exponent = 0;
};

// For a value below 1, the leading-zero count includes the zero of the integer part, so 0.5 gets the
// exponent -2 rather than -1. Kept as found: listed with the review's anomalies in docs/progress.md.
Scaled ToScaled(const Decimal& value)
{
    const std::string digits = value.integer + value.fraction;
    if ('0' != digits.front()) {
        return {digits, static_cast<int>(value.integer.size()) - 1};
    }
    const std::size_t lead = digits.find_first_not_of('0');
    if (std::string::npos == lead) {
        return {"0", 0};
    }
    return {digits.substr(lead), -static_cast<int>(lead) - 1};
}

// Scientific (EEEE): exactly one integer digit before the decimal point, then an uppercase E and a
// sign-plus-three-digit exponent.
std::string ScientificNumber(const SqlNumber& number, const NumberPicture& picture, char decimal)
{
    const Decimal value = ToDecimal(number);
    Scaled scaled = ToScaled(value);
    const std::size_t keep = 1 + picture.fractionDigits;
    std::string digits = RoundHalfUp(scaled.digits, keep);
    if (digits.size() > keep) { // 9.99 -> 1.00E+..
        digits.resize(keep);
        ++scaled.exponent;
    }

    std::string out = value.negative ? "-" : "";
    out += digits.front();
    if (0 < picture.fractionDigits) {
        out += decimal;
        out.append(digits, 1);
    }
    out += 'E';
    out += scaled.exponent < 0 ? '-' : '+';
    out += PaddedDecimal(std::abs(scaled.exponent), Width{3});
    return out;
}

template <typename Value, typename Format> std::string FormatIfPresent(const Value* value, Format format)
{
    return nullptr == value ? std::string() : format(*value);
}

std::string_view TextOf(const SqlValue& value)
{
    std::size_t length = 0;
    const char* text = value.Text(length);
    return nullptr == text ? std::string_view() : std::string_view(text, length);
}

constexpr std::string_view HexDigits = "0123456789ABCDEF";

} // namespace

std::string SqlFormat::Render(const SqlValue& v) const
{
    switch (v.Kind()) {
    case SqlValueKind::Null:
        return m_nullText;
    case SqlValueKind::Text:
    case SqlValueKind::Unsupported: // no picture applies; bytes pass through unchanged
        return std::string(TextOf(v));
    case SqlValueKind::Raw:
        return FormatRaw(TextOf(v));
    case SqlValueKind::Number:
        return FormatIfPresent(v.Number(), [this](const SqlNumber& n) { return FormatNumber(n); });
    case SqlValueKind::BinaryFloat: {
        float value = 0;
        return v.BinaryFloat(value) ? FormatReal(static_cast<double>(value), 9) : std::string();
    }
    case SqlValueKind::BinaryDouble: {
        double value = 0;
        return v.BinaryDouble(value) ? FormatReal(value, 17) : std::string();
    }
    case SqlValueKind::Date:
        return FormatIfPresent(v.Date(), [this](const SqlDate& d) { return FormatDate(d); });
    case SqlValueKind::Timestamp:
    case SqlValueKind::TimestampTz:
    case SqlValueKind::TimestampLtz:
        return FormatIfPresent(v.Timestamp(), [this, &v](const SqlTimestamp& t) {
            return FormatTimestamp(t, SqlValueKind::Timestamp != v.Kind());
        });
    case SqlValueKind::IntervalYm:
        return FormatIfPresent(v.IntervalYm(),
                               [this](const SqlIntervalYm& i) { return FormatIntervalYm(i); });
    case SqlValueKind::IntervalDs:
        return FormatIfPresent(v.IntervalDs(),
                               [this](const SqlIntervalDs& i) { return FormatIntervalDs(i); });
    default:
        return {};
    }
}

bool SqlFormat::IsMinimalNumberFormat() const
{
    return IsMinimalPicture(m_numberFormat);
}

std::string SqlFormat::FormatNumber(const SqlNumber& n) const
{
    if (IsMinimalPicture(m_numberFormat)) { // TM has no grouping: only the decimal char is swapped
        return WithDecimalChar(n.ToCanonical(), m_decimal);
    }
    const NumberPicture picture = ParseNumberPicture(m_numberFormat);
    if (picture.scientific) {
        return ScientificNumber(n, picture, m_decimal);
    }

    const Decimal value = ToDecimal(n);
    const std::string digits =
        RoundHalfUp(value.integer + value.fraction, value.integer.size() + picture.fractionDigits);
    const std::size_t integerLength = digits.size() - picture.fractionDigits;
    const std::string_view integer = std::string_view(digits).substr(0, integerLength);
    const std::string_view fraction = std::string_view(digits).substr(integerLength);

    std::string out = picture.prefix;
    if (picture.sign || value.negative) {
        out += value.negative ? '-' : '+';
    }
    out += picture.grouped ? Grouped(integer, m_group) : std::string(integer);
    if (picture.shifted) {
        out += fraction;
    } else if (picture.separated && 0 < picture.fractionDigits) {
        out += m_decimal;
        out += fraction;
    }
    return out;
}

std::string SqlFormat::FormatReal(double v, int sigDigits) const
{
    if (std::isnan(v)) {
        return "NaN";
    }
    if (std::isinf(v)) {
        return 0 < v ? "Inf" : "-Inf";
    }
    // The default float field of a stream is printf's %g, written in the classic locale whatever the
    // user's: only the decimal character is localized, and by the grid's own setting.
    std::ostringstream text;
    text.imbue(std::locale::classic());
    text << std::setprecision(sigDigits) << v;
    return WithDecimalChar(text.str(), m_decimal);
}

std::string SqlFormat::FormatDate(const SqlDate& d) const
{
    return RenderTemporal(m_dateFormat, FieldsOf(d));
}

std::string SqlFormat::FormatTimestamp(const SqlTimestamp& t, bool withZone) const
{
    TemporalFields fields = FieldsOf(t);
    fields.nanoseconds = t.fsec;
    fields.zone = withZone ? &t : nullptr;
    return RenderTemporal(withZone ? m_timestampTzFormat : m_timestampFormat, fields);
}

std::string SqlFormat::FormatIntervalYm(const SqlIntervalYm& v) const
{
    IntervalFields fields;
    fields.values = {std::abs(v.years), std::abs(v.months), 0, 0};
    fields.negative = v.years < 0 || v.months < 0;
    if (m_intervalYmFormat.empty()) {
        return (fields.negative ? "-" : "+") + std::to_string(fields.values[0]) + '-' +
               PaddedDecimal(fields.values[1], Width{2});
    }
    return RenderInterval(m_intervalYmFormat, YearMonthTokens, fields);
}

std::string SqlFormat::FormatIntervalDs(const SqlIntervalDs& v) const
{
    IntervalFields fields;
    fields.values = {std::abs(v.days), std::abs(v.hours), std::abs(v.minutes), std::abs(v.seconds)};
    fields.nanoseconds = std::abs(v.fsec);
    fields.negative = v.days < 0 || v.hours < 0 || v.minutes < 0 || v.seconds < 0 || v.fsec < 0;
    if (m_intervalDsFormat.empty()) {
        return (fields.negative ? "-" : "+") + std::to_string(fields.values[0]) + ' ' +
               PaddedDecimal(fields.values[1], Width{2}) + ':' + PaddedDecimal(fields.values[2], Width{2}) +
               ':' + PaddedDecimal(fields.values[3], Width{2}) + '.' +
               PaddedDecimal(std::abs(v.fsec), Width{9});
    }
    return RenderInterval(m_intervalDsFormat, DaySecondTokens, fields);
}

std::string SqlFormat::FormatRaw(std::string_view bytes) const
{
    if (0 < m_blobHexRowLength) {
        bytes = bytes.substr(0, static_cast<std::size_t>(m_blobHexRowLength));
    }
    std::string out;
    out.reserve(bytes.size() * 2);
    for (const char byte : bytes) {
        const unsigned value = static_cast<unsigned char>(byte);
        out += HexDigits[value >> 4U];
        out += HexDigits[value & 0x0FU];
    }
    return out;
}

} // namespace Common
