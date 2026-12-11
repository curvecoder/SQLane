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
#include <tuple>
#include <vector>

namespace SqlValues {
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

// FF, or FF1 to FF9. A bare FF (`counted` false) takes its digit count from elsewhere: the column's
// precision for a TIMESTAMP, all nine for an interval.
struct FractionToken {
    std::size_t digits = 9;
    std::size_t length = 2;
    bool counted = false;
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
        if (next < m_picture.size()) {
            const char digit = m_picture.at(next);
            if ('1' <= digit && digit <= '9') {
                return FractionToken{static_cast<std::size_t>(digit - '0'), 3, true};
            }
        }
        return FractionToken{};
    }

    // The next `length` picture characters as the model spells them, for the case of a name.
    [[nodiscard]] std::string_view Ahead(std::size_t length) const
    {
        return m_picture.substr(m_position, length);
    }

    // A literal + or - written just before the current element is that element's sign.
    [[nodiscard]] bool FollowsSign() const
    {
        return 0 < m_position && ('+' == m_picture.at(m_position - 1) || '-' == m_picture.at(m_position - 1));
    }

    bool CopyQuoted(std::string& out)
    {
        if ('"' != m_picture.at(m_position)) {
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
        const char c = m_picture.at(m_position);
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

// ---- calendar ----

// Oracle's calendar: Julian until 1582-10-04, Gregorian from the next day, 1582-10-15. The years before
// Christ are signed and counted as they are numbered: -44 is a leap year, as 44 is.
struct CalendarDate {
    int year = 0;
    int month = 0;
    int day = 0;
};

constexpr CalendarDate GregorianReform{1582, 10, 15};

bool IsGregorian(const CalendarDate& date)
{
    return std::make_tuple(date.year, date.month, date.day) >=
           std::make_tuple(GregorianReform.year, GregorianReform.month, GregorianReform.day);
}

bool IsLeap(int year)
{
    if (year <= GregorianReform.year) {
        return 0 == year % 4;
    }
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

// The Julian day number, which Oracle writes for J: day 0 is -4712-01-01 of the Julian calendar.
int JulianDay(const CalendarDate& date)
{
    const int march = (14 - date.month) / 12; // 1 for January and February: the year starts in March
    const int year = date.year + 4800 - march;
    const int month = date.month + (12 * march) - 3;
    const int days = date.day + (((153 * month) + 2) / 5) + (365 * year) + (year / 4);
    return IsGregorian(date) ? days - (year / 100) + (year / 400) - 32045 : days - 32083;
}

// The day of the year, 1 to 366. The ten days the reform skipped are not taken out: 1582-10-15 is the
// 288th day, as Oracle counts it.
int DayOfYear(const CalendarDate& date)
{
    int days = date.day;
    for (int month = 1; month < date.month; ++month) {
        days += DaysInMonth(date.year, month);
    }
    return days;
}

// The first day of ISO week 1, the Monday of the week that holds January 4th. Julian day 0 was a Monday.
int IsoWeekOneStart(int year)
{
    const int january4 = JulianDay({year, 1, 4});
    return january4 - (january4 % 7);
}

struct IsoWeek {
    int year = 0;
    int week = 0;
};

// Oracle counts the days from January 1st by DayOfYear, so that after the reform 1582-10-15 falls in
// week 42, ten days later than the calendar would put it.
IsoWeek IsoWeekOf(const CalendarDate& date)
{
    const int day = JulianDay({date.year, 1, 1}) + DayOfYear(date) - 1;
    int year = date.year;
    if (day < IsoWeekOneStart(year)) {
        --year;
    } else if (day >= IsoWeekOneStart(year + 1)) {
        ++year;
    }
    return {year, ((day - IsoWeekOneStart(year)) / 7) + 1};
}

constexpr std::array<std::string_view, 12> MonthNames{"JANUARY",   "FEBRUARY", "MARCH",    "APRIL",
                                                      "MAY",       "JUNE",     "JULY",     "AUGUST",
                                                      "SEPTEMBER", "OCTOBER",  "NOVEMBER", "DECEMBER"};
constexpr std::array<std::string_view, 12> RomanMonths{"I",   "II",   "III", "IV", "V",  "VI",
                                                       "VII", "VIII", "IX",  "X",  "XI", "XII"};
constexpr std::array<std::string_view, 7> DayNames{"SUNDAY",   "MONDAY", "TUESDAY", "WEDNESDAY",
                                                   "THURSDAY", "FRIDAY", "SATURDAY"};

// The longest English month and day names: MONTH and DAY pad to them.
constexpr std::size_t NameWidth = 9;
// The longest Roman month, VIII.
constexpr std::size_t RomanWidth = 4;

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
    FractionalPrecision precision;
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

CalendarDate DateOf(const TemporalFields& f)
{
    return {f.year, f.month, f.day};
}

// An out-of-range month reads as January, as it always has.
std::size_t MonthIndex(const TemporalFields& f)
{
    return (1 <= f.month && f.month <= 12) ? static_cast<std::size_t>(f.month - 1) : 0;
}

// 0 for Sunday to 6 for Saturday.
int Weekday(const TemporalFields& f)
{
    return (JulianDay(DateOf(f)) + 1) % 7;
}

int Hour12(const TemporalFields& f)
{
    const int hour = f.hour % 12;
    return 0 == hour ? 12 : hour;
}

int Century(const TemporalFields& f)
{
    return (std::abs(f.year) + 99) / 100;
}

// ---- datetime elements ----

// Oracle spells a name the way the model spells its element: MONTH gives MARCH, Month March, month march.
enum class LetterCase : unsigned char { Upper, Capitalized, Lower };

constexpr bool IsLower(char c)
{
    return 'a' <= c && c <= 'z';
}

constexpr char ToLower(char c)
{
    return ('A' <= c && c <= 'Z') ? static_cast<char>((c - 'A') + 'a') : c;
}

LetterCase CaseOf(std::string_view element)
{
    if (element.empty() || IsLower(element.front())) {
        return LetterCase::Lower;
    }
    return 1 < element.size() && IsLower(element.at(1)) ? LetterCase::Capitalized : LetterCase::Upper;
}

// How an element is written: the case of its name, and FM, which drops the padding of names and the
// leading zeros of numbers. FM toggles: a second FM restores the padding.
struct ElementStyle {
    LetterCase letterCase = LetterCase::Upper;
    bool fillMode = false;
};

std::string Numeric(int value, std::size_t width, ElementStyle style)
{
    return style.fillMode ? std::to_string(value) : PaddedDecimal(value, Width{width});
}

std::string InCase(std::string_view upper, LetterCase letterCase)
{
    std::string text(upper);
    if (LetterCase::Upper == letterCase || text.empty()) {
        return text;
    }
    const auto lowered = std::next(text.begin(), LetterCase::Capitalized == letterCase ? 1 : 0);
    std::transform(lowered, text.end(), lowered, ToLower);
    return text;
}

// `upper` in the element's case, padded with blanks to `width` unless FM is on.
std::string Named(std::string_view upper, std::size_t width, ElementStyle style)
{
    std::string text = InCase(upper, style.letterCase);
    if (!style.fillMode && text.size() < width) {
        text.append(width - text.size(), ' ');
    }
    return text;
}

// The last `digits` digits of a year, without its sign.
std::string YearDigits(int year, std::size_t digits, ElementStyle style)
{
    constexpr std::array<int, 5> powers{1, 10, 100, 1000, 10000};
    return Numeric(std::abs(year) % powers.at(digits), digits, style);
}

// As Oracle writes SYYYY and SCC: a minus before the years before Christ, a space in its place otherwise.
std::string YearSign(const TemporalFields& f)
{
    return f.year < 0 ? "-" : " ";
}

std::string Meridian(const TemporalFields& f, ElementStyle style)
{
    return Named(f.hour < 12 ? "AM" : "PM", 0, style);
}

std::string DottedMeridian(const TemporalFields& f, ElementStyle style)
{
    return Named(f.hour < 12 ? "A.M." : "P.M.", 0, style);
}

std::string Era(const TemporalFields& f, ElementStyle style)
{
    return Named(f.year > 0 ? "AD" : "BC", 0, style);
}

std::string DottedEra(const TemporalFields& f, ElementStyle style)
{
    return Named(f.year > 0 ? "A.D." : "B.C.", 0, style);
}

// An offset is negative when either of its fields is: OCI gives -00:30 as a zero hour and -30 minutes.
bool IsWestOffset(const SqlTimestamp& zone)
{
    return zone.tzHour < 0 || zone.tzMinute < 0;
}

std::string ZoneHour(const TemporalFields& f, ElementStyle style)
{
    if (nullptr == f.zone) {
        return '+' + Numeric(0, 2, style);
    }
    return (IsWestOffset(*f.zone) ? '-' : '+') +
           Numeric(std::abs(static_cast<int>(f.zone->tzHour)), 2, style);
}

std::string ZoneMinute(const TemporalFields& f, ElementStyle style)
{
    return Numeric(nullptr == f.zone ? 0 : std::abs(static_cast<int>(f.zone->tzMinute)), 2, style);
}

// The region name when the value carries one, in capitals unless the element is written in lower case;
// otherwise the numeric offset; nothing without a zone.
std::string ZoneRegion(const TemporalFields& f, ElementStyle style)
{
    if (nullptr == f.zone) {
        return {};
    }
    const SqlTimestamp& zone = *f.zone;
    const std::size_t length = std::min<std::size_t>(std::size(zone.tzRegion), zone.tzRegionLen);
    if (0 != (zone.tzFlags & etfRegion) && 0 < length) {
        std::string region(std::data(zone.tzRegion), length);
        if (LetterCase::Upper == style.letterCase) {
            std::transform(region.begin(), region.end(), region.begin(), ToUpper);
        }
        return region;
    }
    const ElementStyle padded{};
    return ZoneHour(f, padded) + ':' + ZoneMinute(f, padded);
}

// A datetime picture element.
struct TemporalToken {
    std::string_view text;
    std::string (*render)(const TemporalFields&, ElementStyle) = nullptr;
};

// Longest matches first, so MONTH/MON, DDD/DD/D, SSSSS/SS and HH24/HH never misfire.
constexpr std::array<TemporalToken, 45> TemporalTokens{{
    {"SYYYY", [](const TemporalFields& f, ElementStyle s) { return YearSign(f) + YearDigits(f.year, 4, s); }},
    {"Y,YYY",
     [](const TemporalFields& f, ElementStyle s) {
         const std::string year = YearDigits(f.year, 4, ElementStyle{s.letterCase, false});
         return year.substr(0, 1) + ',' + year.substr(1);
     }},
    {"SSSSS", [](const TemporalFields& f,
                 ElementStyle s) { return Numeric((f.hour * 3600) + (f.minute * 60) + f.second, 5, s); }},
    {"MONTH", [](const TemporalFields& f,
                 ElementStyle s) { return Named(MonthNames.at(MonthIndex(f)), NameWidth, s); }},
    {"HH24", [](const TemporalFields& f, ElementStyle s) { return Numeric(f.hour, 2, s); }},
    {"HH12", [](const TemporalFields& f, ElementStyle s) { return Numeric(Hour12(f), 2, s); }},
    {"IYYY",
     [](const TemporalFields& f, ElementStyle s) { return YearDigits(IsoWeekOf(DateOf(f)).year, 4, s); }},
    {"RRRR", [](const TemporalFields& f, ElementStyle s) { return YearDigits(f.year, 4, s); }},
    {"YYYY", [](const TemporalFields& f, ElementStyle s) { return YearDigits(f.year, 4, s); }},
    {"A.M.", DottedMeridian},
    {"P.M.", DottedMeridian},
    {"A.D.", DottedEra},
    {"B.C.", DottedEra},
    {"IYY",
     [](const TemporalFields& f, ElementStyle s) { return YearDigits(IsoWeekOf(DateOf(f)).year, 3, s); }},
    {"YYY", [](const TemporalFields& f, ElementStyle s) { return YearDigits(f.year, 3, s); }},
    {"MON", [](const TemporalFields& f,
               ElementStyle s) { return Named(MonthNames.at(MonthIndex(f)).substr(0, 3), 0, s); }},
    {"DAY",
     [](const TemporalFields& f, ElementStyle s) {
         return Named(DayNames.at(static_cast<std::size_t>(Weekday(f))), NameWidth, s);
     }},
    {"DDD", [](const TemporalFields& f, ElementStyle s) { return Numeric(DayOfYear(DateOf(f)), 3, s); }},
    {"SCC", [](const TemporalFields& f, ElementStyle s) { return YearSign(f) + Numeric(Century(f), 2, s); }},
    {"TZH", ZoneHour},
    {"TZM", ZoneMinute},
    {"TZR", ZoneRegion},
    {"IY",
     [](const TemporalFields& f, ElementStyle s) { return YearDigits(IsoWeekOf(DateOf(f)).year, 2, s); }},
    {"IW", [](const TemporalFields& f, ElementStyle s) { return Numeric(IsoWeekOf(DateOf(f)).week, 2, s); }},
    {"YY", [](const TemporalFields& f, ElementStyle s) { return YearDigits(f.year, 2, s); }},
    {"RR", [](const TemporalFields& f, ElementStyle s) { return YearDigits(f.year, 2, s); }},
    {"RM", [](const TemporalFields& f,
              ElementStyle s) { return Named(RomanMonths.at(MonthIndex(f)), RomanWidth, s); }},
    {"MM", [](const TemporalFields& f, ElementStyle s) { return Numeric(f.month, 2, s); }},
    {"MI", [](const TemporalFields& f, ElementStyle s) { return Numeric(f.minute, 2, s); }},
    {"DY",
     [](const TemporalFields& f, ElementStyle s) {
         return Named(DayNames.at(static_cast<std::size_t>(Weekday(f))).substr(0, 3), 0, s);
     }},
    {"DD", [](const TemporalFields& f, ElementStyle s) { return Numeric(f.day, 2, s); }},
    {"WW", [](const TemporalFields& f,
              ElementStyle s) { return Numeric(((DayOfYear(DateOf(f)) - 1) / 7) + 1, 2, s); }},
    {"CC", [](const TemporalFields& f, ElementStyle s) { return Numeric(Century(f), 2, s); }},
    {"SS", [](const TemporalFields& f, ElementStyle s) { return Numeric(f.second, 2, s); }},
    {"HH", [](const TemporalFields& f, ElementStyle s) { return Numeric(Hour12(f), 2, s); }},
    {"AM", Meridian},
    {"PM", Meridian},
    {"AD", Era},
    {"BC", Era},
    {"Y", [](const TemporalFields& f, ElementStyle s) { return YearDigits(f.year, 1, s); }},
    {"I",
     [](const TemporalFields& f, ElementStyle s) { return YearDigits(IsoWeekOf(DateOf(f)).year, 1, s); }},
    // D counts from Sunday, as in the AMERICA territory.
    {"D", [](const TemporalFields& f, ElementStyle s) { return Numeric(Weekday(f) + 1, 1, s); }},
    {"W", [](const TemporalFields& f, ElementStyle s) { return Numeric(((f.day - 1) / 7) + 1, 1, s); }},
    {"Q", [](const TemporalFields& f, ElementStyle s) { return Numeric((f.month + 2) / 3, 1, s); }},
    {"J", [](const TemporalFields& f, ElementStyle s) { return Numeric(JulianDay(DateOf(f)), 7, s); }},
}};

std::optional<PictureField> TemporalFieldAt(const PictureCursor& cursor, const TemporalFields& fields,
                                            bool fillMode)
{
    if (const std::optional<FractionToken> fraction = cursor.FractionAt()) {
        // A DATE has no fraction: FF consumes its characters and writes nothing. FM leaves FF alone.
        // A bare FF writes the precision of the column, as Oracle does: six digits for a TIMESTAMP(6).
        const std::size_t digits =
            fraction->counted ? fraction->digits : static_cast<std::size_t>(fields.precision.Digits());
        return PictureField{fields.nanoseconds ? FractionDigits(*fields.nanoseconds, digits) : std::string(),
                            fraction->length};
    }
    const TemporalToken* token = FirstMatch(TemporalTokens, cursor);
    if (nullptr == token) {
        return std::nullopt;
    }
    const ElementStyle style{CaseOf(cursor.Ahead(token->text.size())), fillMode};
    return PictureField{token->render(fields, style), token->text.size()};
}

// The one datetime tokenizer DATE and TIMESTAMP* go through. Like the numbers, a datetime drops the
// leading blanks Oracle writes (the sign position of SYYYY and SCC), which only push a grid cell right.
// `radix` is the decimal character of the session's NLS_NUMERIC_CHARACTERS, which Oracle writes for X.
std::string RenderTemporal(std::string_view picture, const TemporalFields& fields, char radix)
{
    std::string out;
    PictureCursor cursor(picture);
    bool fillMode = false;
    while (!cursor.AtEnd()) {
        if (cursor.CopyQuoted(out)) {
            continue;
        }
        if (cursor.Matches("FM")) {
            fillMode = !fillMode;
            cursor.Skip(2);
            continue;
        }
        if (const std::optional<PictureField> field = TemporalFieldAt(cursor, fields, fillMode)) {
            out += field->text;
            cursor.Skip(field->length);
            continue;
        }
        // X is the local radix character before FF; any other character is a literal. A column without
        // fractional seconds writes no radix character either, wherever X stands.
        const char c = cursor.Take();
        if ('X' != ToUpper(c)) {
            out += c;
        } else if (0 != fields.precision.Digits()) {
            out += radix;
        }
    }
    out.erase(0, std::min(out.find_first_not_of(' '), out.size()));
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

// Where a number model writes the sign.
enum class SignPlace : unsigned char {
    Floating, // no sign element: a minus before the first character, nothing for a positive value
    Leading,  // S first: + or -
    Trailing, // S last: + or -
    Minus,    // MI: - or a blank
    Brackets, // PR: <value> or a trailing blank
};

// A group separator, after `integerDigits` digit positions of the integer part.
struct GroupSeparator {
    std::size_t integerDigits = 0;
    char character = ',';
};

// A number format model, read once, in the terms TO_CHAR applies it.
struct NumberModel {
    bool fillMode = false;   // FM: no blank padding, no trailing zero under a 9 of the fraction
    bool blankZero = false;  // B: a value rounded to zero writes nothing
    bool scientific = false; // EEEE
    bool shifted = false;    // V: the fraction digits follow the integer digits, without a point
    bool pointed = false;    // a decimal point, '.' or D
    char point = '.';
    SignPlace sign = SignPlace::Floating;
    std::string currency; // '$' or L, written before the number
    std::size_t currencyWidth = 0;
    std::size_t integerDigits = 0;
    std::size_t fractionDigits = 0;
    std::size_t firstIntegerZero = std::string::npos; // a 0 shows every integer position from there on
    std::size_t lastFractionZero = 0; // FM keeps the fraction digits up to the last 0 of the model
    std::vector<GroupSeparator> groups;
};

void AddDigit(NumberModel& model, bool zero)
{
    if (model.pointed || model.shifted) {
        ++model.fractionDigits;
        model.lastFractionZero = zero ? model.fractionDigits : model.lastFractionZero;
        return;
    }
    if (zero && std::string::npos == model.firstIntegerZero) {
        model.firstIntegerZero = model.integerDigits;
    }
    ++model.integerDigits;
}

// A separator of the fraction is refused by Oracle; the grid ignores it.
void AddGroup(NumberModel& model, char character)
{
    if (!model.pointed && !model.shifted) {
        model.groups.push_back({model.integerDigits, character});
    }
}

void AddPoint(NumberModel& model, char character)
{
    model.pointed = true;
    model.point = character;
}

// The NLS characters G and D write.
struct NumericCharacters {
    char decimal = '.';
    char group = ',';
};

// One character of the model. Oracle refuses a model with any other character; the grid ignores it.
void ReadNumberCharacter(NumberModel& model, char c, NumericCharacters nls)
{
    switch (ToUpper(c)) {
    case '9':
    case '0':
        AddDigit(model, '0' == c);
        break;
    case ',':
        AddGroup(model, ',');
        break;
    case 'G':
        AddGroup(model, nls.group);
        break;
    case '.':
        AddPoint(model, '.');
        break;
    case 'D':
        AddPoint(model, nls.decimal);
        break;
    case 'V':
        model.shifted = true;
        break;
    case '$':
        model.currency = "$";
        model.currencyWidth = 1;
        break;
    case 'L': // the grid has no currency setting: L writes the dollar too, in the ten characters of L
        model.currency = "$";
        model.currencyWidth = 10;
        break;
    case 'S':
        model.sign =
            0 == model.integerDigits + model.fractionDigits ? SignPlace::Leading : SignPlace::Trailing;
        break;
    case 'B':
        model.blankZero = true;
        break;
    default:
        break;
    }
}

// The elements of more than one character.
struct NumberElement {
    std::string_view text;
    void (*apply)(NumberModel&) = nullptr;
};

constexpr std::array<NumberElement, 4> NumberElements{{
    {"FM", [](NumberModel& m) { m.fillMode = true; }},
    {"EEEE", [](NumberModel& m) { m.scientific = true; }},
    {"MI", [](NumberModel& m) { m.sign = SignPlace::Minus; }},
    {"PR", [](NumberModel& m) { m.sign = SignPlace::Brackets; }},
}};

NumberModel ReadNumberModel(std::string_view picture, NumericCharacters nls)
{
    NumberModel model;
    PictureCursor cursor(picture);
    while (!cursor.AtEnd()) {
        if (const NumberElement* element = FirstMatch(NumberElements, cursor)) {
            element->apply(model);
            cursor.Skip(element->text.size());
            continue;
        }
        ReadNumberCharacter(model, cursor.Take(), nls);
    }
    return model;
}

// A value that does not fit writes one # per character of the model, plus one for the sign when the
// model has no sign element of its own: the width TO_CHAR pads to.
std::string Overflow(const NumberModel& model)
{
    const std::size_t sign = SignPlace::Brackets == model.sign ? 2 : 1;
    const std::size_t exponent = model.scientific ? 5 : 0;
    const std::size_t point = model.pointed ? 1 : 0;
    const std::size_t width = model.integerDigits + model.fractionDigits + model.groups.size() + point +
                              model.currencyWidth + exponent + sign;
    std::string hashes(width, '#');
    return hashes;
}

std::string Signed(const std::string& body, bool negative, const NumberModel& model)
{
    const std::string text = model.currency + body;
    const std::string blank = model.fillMode ? "" : " ";
    switch (model.sign) {
    case SignPlace::Leading:
        return (negative ? '-' : '+') + text;
    case SignPlace::Trailing:
        return text + (negative ? '-' : '+');
    case SignPlace::Minus:
        return text + (negative ? std::string("-") : blank);
    case SignPlace::Brackets:
        return negative ? '<' + text + '>' : text + blank;
    case SignPlace::Floating:
        break;
    }
    return negative ? '-' + text : text;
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
    ++digits.at(last);
    std::fill(std::next(digits.begin(), static_cast<std::ptrdiff_t>(last) + 1), digits.end(), '0');
    return digits;
}

// Keeps `keep` digits, zero-padded, rounded half up; a carry out of the first digit adds one digit.
std::string RoundHalfUp(std::string digits, std::size_t keep)
{
    if (digits.size() < keep) {
        digits.resize(keep, '0');
    }
    const bool up = digits.size() > keep && digits.at(keep) >= '5';
    digits.resize(keep);
    return up ? AddOne(digits) : digits;
}

// The magnitude rounded half up to the fraction digits of the model: the integer digits without leading
// zeros (none for zero), then exactly `fractionDigits` digits.
struct RoundedDigits {
    std::string integer;
    std::string fraction;
};

RoundedDigits Rounded(const Decimal& value, std::size_t fractionDigits)
{
    const std::string integer = "0" == value.integer ? std::string() : value.integer;
    const std::string digits = RoundHalfUp(integer + value.fraction, integer.size() + fractionDigits);
    const std::size_t split = digits.size() - fractionDigits;
    const std::size_t lead = std::min(digits.find_first_not_of('0'), split);
    return {digits.substr(lead, split - lead), digits.substr(split)};
}

// FM drops the trailing zeros under the 9s of the fraction; those up to the model's last 0 stay.
std::string FilledFraction(std::string fraction, const NumberModel& model)
{
    if (!model.fillMode || !model.pointed) {
        return fraction;
    }
    const std::size_t last = fraction.find_last_not_of('0');
    const std::size_t significant = std::string::npos == last ? 0 : last + 1;
    fraction.resize(std::max(significant, model.lastFractionZero));
    return fraction;
}

std::string SeparatorAfter(const NumberModel& model, std::size_t integerDigits)
{
    const auto group =
        std::find_if(model.groups.cbegin(), model.groups.cend(),
                     [integerDigits](const GroupSeparator& g) { return integerDigits == g.integerDigits; });
    return model.groups.cend() == group ? std::string() : std::string(1, group->character);
}

// The integer digits under the positions of the model, a group separator after any written digit. The
// positions before the first digit and before the model's first 0 are blank, so they are not written; a
// zero integer part still writes one 0 when no fraction digit follows it.
std::string IntegerPart(const std::string& integer, const NumberModel& model, bool showZero)
{
    const std::size_t width = model.integerDigits;
    const std::string digits = std::string(width - integer.size(), '0') + integer;
    std::size_t start = std::min(width - integer.size(), model.firstIntegerZero);
    if (width == start && showZero && 0 < width) {
        start = width - 1;
    }
    std::string out;
    for (std::size_t position = start; position < width; ++position) {
        out += digits.at(position);
        if (position + 1 < width) {
            out += SeparatorAfter(model, position + 1);
        }
    }
    return out;
}

std::string FixedNumber(const Decimal& value, const NumberModel& model)
{
    const RoundedDigits digits = Rounded(value, model.fractionDigits);
    if (digits.integer.size() > model.integerDigits) {
        return Overflow(model);
    }
    const bool zero = digits.integer.empty() && std::string::npos == digits.fraction.find_first_not_of('0');
    if (model.blankZero && zero) {
        return {};
    }
    const std::string fraction = FilledFraction(digits.fraction, model);
    std::string body = IntegerPart(digits.integer, model, fraction.empty());
    body += model.pointed ? std::string(1, model.point) : std::string();
    return Signed(body + fraction, value.negative, model);
}

// Significant digits and the power of ten of the first one, as EEEE writes them.
struct Scaled {
    std::string digits;
    int exponent = 0;
};

// The first significant digit sits `lead` places after the first integer digit, the integer part of a
// value below 1 being a single zero: 0.5 gives 5E-1, 0.05 gives 5E-2.
Scaled ToScaled(const Decimal& value)
{
    const std::string digits = value.integer + value.fraction;
    const std::size_t lead = digits.find_first_not_of('0');
    if (std::string::npos == lead) {
        return {"0", 0};
    }
    return {digits.substr(lead), static_cast<int>(value.integer.size()) - 1 - static_cast<int>(lead)};
}

// "E+05", "E-130": at least two exponent digits.
std::string ExponentText(int exponent)
{
    return std::string("E") + (exponent < 0 ? '-' : '+') + PaddedDecimal(std::abs(exponent), Width{2});
}

// The largest NUMBER is below 1E126: a mantissa that rounds up past it does not fit.
constexpr int LargestExponent = 125;

// EEEE: one integer digit, the fraction digits of the model, then the exponent.
std::string ScientificNumber(const Decimal& value, const NumberModel& model)
{
    Scaled scaled = ToScaled(value);
    const std::size_t keep = 1 + model.fractionDigits;
    std::string digits = RoundHalfUp(scaled.digits, keep);
    if (digits.size() > keep) { // 9.99 -> 1.00E+..
        digits.resize(keep);
        ++scaled.exponent;
    }
    if (scaled.exponent > LargestExponent) {
        return Overflow(model);
    }
    const std::string fraction = FilledFraction(digits.substr(1), model);
    const bool zero = "0" == scaled.digits;
    std::string body = zero && !fraction.empty() ? std::string() : digits.substr(0, 1);
    body += model.pointed ? std::string(1, model.point) : std::string();
    return Signed(body + fraction + ExponentText(scaled.exponent), value.negative, model);
}

// TM writes the shortest text, without a zero before the point, while it fits in 64 characters; past
// that, every significant digit in scientific notation.
constexpr std::size_t MinimalWidth = 64;

std::string MinimalNumber(const Decimal& value, char decimal)
{
    const std::string sign = value.negative ? "-" : "";
    const bool fractional = "0" == value.integer && !value.fraction.empty();
    std::string fixed = sign + (fractional ? std::string() : value.integer);
    fixed += value.fraction.empty() ? std::string() : decimal + value.fraction;
    if (fixed.size() <= MinimalWidth) {
        return fixed;
    }
    const Scaled scaled = ToScaled(value);
    const std::string mantissa = scaled.digits.substr(0, scaled.digits.find_last_not_of('0') + 1);
    std::string out = sign + mantissa.front();
    out += 1 < mantissa.size() ? decimal + mantissa.substr(1) : std::string();
    return out + ExponentText(scaled.exponent);
}

std::string WithDecimalChar(std::string text, char decimal)
{
    std::replace(text.begin(), text.end(), '.', decimal);
    return text;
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

std::string SqlFormat::Render(const SqlValue& v, FractionalPrecision precision) const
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
        return FormatIfPresent(v.Timestamp(), [this, &v, precision](const SqlTimestamp& t) {
            return FormatTimestamp(t, SqlValueKind::Timestamp != v.Kind(), precision);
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
    const Decimal value = ToDecimal(n);
    if (IsMinimalPicture(m_numberFormat)) {
        return MinimalNumber(value, m_decimal);
    }
    const NumberModel model = ReadNumberModel(m_numberFormat, NumericCharacters{m_decimal, m_group});
    return model.scientific ? ScientificNumber(value, model) : FixedNumber(value, model);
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
    return RenderTemporal(m_dateFormat, FieldsOf(d), m_decimal);
}

std::string SqlFormat::FormatTimestamp(const SqlTimestamp& t, bool withZone,
                                       FractionalPrecision precision) const
{
    TemporalFields fields = FieldsOf(t);
    fields.nanoseconds = t.fsec;
    fields.zone = withZone ? &t : nullptr;
    fields.precision = precision;
    return RenderTemporal(withZone ? m_timestampTzFormat : m_timestampFormat, fields, m_decimal);
}

std::string SqlFormat::FormatIntervalYm(const SqlIntervalYm& v) const
{
    IntervalFields fields;
    fields.values = {std::abs(v.years), std::abs(v.months), 0, 0};
    fields.negative = v.years < 0 || v.months < 0;
    if (m_intervalYmFormat.empty()) {
        return (fields.negative ? "-" : "+") + std::to_string(fields.values.at(0)) + '-' +
               PaddedDecimal(fields.values.at(1), Width{2});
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
        return (fields.negative ? "-" : "+") + std::to_string(fields.values.at(0)) + ' ' +
               PaddedDecimal(fields.values.at(1), Width{2}) + ':' +
               PaddedDecimal(fields.values.at(2), Width{2}) + ':' +
               PaddedDecimal(fields.values.at(3), Width{2}) + '.' + PaddedDecimal(std::abs(v.fsec), Width{9});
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
        out += HexDigits.at(value >> 4U);
        out += HexDigits.at(value & 0x0FU);
    }
    return out;
}

} // namespace SqlValues
