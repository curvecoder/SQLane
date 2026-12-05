#include "SqlValues/SqlArena.h"
#include "SqlValues/SqlFormat.h"
#include "SqlValues/SqlNumber.h"
#include "SqlValues/SqlValue.h"

#include <doctest/doctest.h>

#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace {

using Bytes = std::vector<unsigned char>;
using SqlValues::SqlValueKind;

// Stores one payload in a fresh arena and renders it, the way ValueTable hands a cell to SqlFormat, from
// a column of the given fractional seconds precision.
template <typename Store>
std::string Rendered(const SqlValues::SqlFormat& format, Store store,
                     SqlValues::FractionalPrecision precision = SqlValues::FractionalPrecision())
{
    SqlValues::SqlArena arena;
    REQUIRE(arena.Reserve(4096));
    const SqlValues::SqlArena::CellOffset offset = store(arena);
    REQUIRE(offset != SqlValues::SqlArena::NullOffset);
    return format.Render(SqlValues::SqlValue(arena.At(offset)), precision);
}

template <typename T>
std::string RenderedPod(const SqlValues::SqlFormat& format, SqlValueKind kind, const T& value)
{
    return Rendered(format, [&](SqlValues::SqlArena& arena) {
        return SqlValues::SqlValue::StorePod(arena, kind, value);
    });
}

std::string RenderedBytes(const SqlValues::SqlFormat& format, SqlValueKind kind, const Bytes& bytes)
{
    return Rendered(format, [&](SqlValues::SqlArena& arena) {
        return SqlValues::SqlValue::Store(arena, kind, SqlValues::SqlValueBody{bytes.data(), bytes.size()});
    });
}

// Oracle NUMBER encodings, as in SqlNumberTests.cpp: exponent byte, then one byte per base-100 digit.
std::string RenderedNumber(const SqlValues::SqlFormat& format, const Bytes& oci)
{
    SqlValues::SqlNumber number;
    REQUIRE(SqlValues::SqlNumber::Decode(oci.data(), static_cast<int>(oci.size()), number));
    return Rendered(
        format, [&](SqlValues::SqlArena& arena) { return SqlValues::SqlValue::StoreNumber(arena, number); });
}

std::string NumberAs(const std::string& picture, const Bytes& oci)
{
    SqlValues::SqlFormat format;
    format.SetNumberFormat(picture);
    return RenderedNumber(format, oci);
}

Bytes Zero()
{
    return {0x80};
}

Bytes FiveHundredths()
{
    return {0xC0, 6};
}

Bytes OneHalf()
{
    return {0xC0, 51};
}

Bytes MinusOneHalf()
{
    return {0x3F, 51, 102};
}

Bytes OneHundredTwentyThreeTenThousandths() // 0.0123
{
    return {0xC0, 2, 24};
}

Bytes OneThousandTwoHundredThirtyFour()
{
    return {0xC2, 13, 35};
}

Bytes OneThousandTwoHundredThirtyFourPointFiveSixSevenEight()
{
    return {0xC2, 13, 35, 57, 79};
}

Bytes OneMillionAndAFraction() // 1234567.891
{
    return {0xC4, 2, 24, 46, 68, 90, 11};
}

Bytes MinusOneThousandTwoHundredThirtyFourPointFive()
{
    return {0x3D, 89, 67, 51, 102};
}

Bytes NineHundredNinetyNinePointNineSix()
{
    return {0xC2, 10, 100, 97};
}

Bytes NinePointNineNineSix()
{
    return {0xC1, 10, 100, 61};
}

// 2024-03-05 14:07:09, a Tuesday, the 65th day of a leap year.
SqlValues::SqlDate SampleDate()
{
    SqlValues::SqlDate date{};
    date.year = 2024;
    date.month = 3;
    date.day = 5;
    date.hour = 14;
    date.minute = 7;
    date.second = 9;
    return date;
}

std::string DateAs(const std::string& picture, const SqlValues::SqlDate& date)
{
    SqlValues::SqlFormat format;
    format.SetDateFormat(picture);
    return RenderedPod(format, SqlValueKind::Date, date);
}

// The sample date with nine fractional digits, at the fixed offset +05:30.
SqlValues::SqlTimestamp SampleTimestamp()
{
    SqlValues::SqlTimestamp timestamp{};
    static_cast<SqlValues::SqlDate&>(timestamp) = SampleDate();
    timestamp.fsec = 123456789;
    timestamp.tzHour = 5;
    timestamp.tzMinute = 30;
    return timestamp;
}

SqlValues::SqlTimestamp InRegion(SqlValues::SqlTimestamp timestamp, const std::string& region)
{
    REQUIRE(region.size() <= sizeof(timestamp.tzRegion));
    std::memcpy(&timestamp.tzRegion, region.data(), region.size());
    timestamp.tzRegionLen = static_cast<unsigned char>(region.size());
    timestamp.tzFlags = SqlValues::etfRegion;
    return timestamp;
}

std::string TimestampAs(const std::string& picture, const SqlValues::SqlTimestamp& timestamp)
{
    SqlValues::SqlFormat format;
    format.SetTimestampFormat(picture);
    return RenderedPod(format, SqlValueKind::Timestamp, timestamp);
}

// A TIMESTAMP(precision) column: Oracle stores the fraction rounded to that many digits.
std::string TimestampInColumnAs(const std::string& picture, int fsec,
                                SqlValues::FractionalPrecision precision)
{
    SqlValues::SqlTimestamp timestamp = SampleTimestamp();
    timestamp.fsec = fsec;
    SqlValues::SqlFormat format;
    format.SetTimestampFormat(picture);
    return Rendered(
        format,
        [&](SqlValues::SqlArena& arena) {
            return SqlValues::SqlValue::StorePod(arena, SqlValueKind::Timestamp, timestamp);
        },
        precision);
}

std::string TimestampTzAs(const std::string& picture, const SqlValues::SqlTimestamp& timestamp)
{
    SqlValues::SqlFormat format;
    format.SetTimestampTzFormat(picture);
    return RenderedPod(format, SqlValueKind::TimestampTz, timestamp);
}

std::string IntervalYmAs(const std::string& picture, const SqlValues::SqlIntervalYm& interval)
{
    SqlValues::SqlFormat format;
    format.SetIntervalYmFormat(picture);
    return RenderedPod(format, SqlValueKind::IntervalYm, interval);
}

// 3 days 04:05:06 and 7 ns, every field negated when `sign` is -1.
SqlValues::SqlIntervalDs SampleDaysSeconds(int sign)
{
    SqlValues::SqlIntervalDs interval{};
    interval.days = 3 * sign;
    interval.hours = 4 * sign;
    interval.minutes = 5 * sign;
    interval.seconds = 6 * sign;
    interval.fsec = 7 * sign;
    return interval;
}

std::string IntervalDsAs(const std::string& picture, const SqlValues::SqlIntervalDs& interval)
{
    SqlValues::SqlFormat format;
    format.SetIntervalDsFormat(picture);
    return RenderedPod(format, SqlValueKind::IntervalDs, interval);
}

} // namespace

TEST_CASE("SqlFormat_WhenConstructed_UsesTheGridDefaults")
{
    const SqlValues::SqlFormat format;

    CHECK(format.NumberFormat() == "TM9");
    CHECK(format.DateFormat() == "YYYY-MM-DD HH24:MI:SS");
    CHECK(format.TimestampFormat() == "YYYY-MM-DD HH24:MI:SS.FF");
    CHECK(format.TimestampTzFormat() == "YYYY-MM-DD HH24:MI:SS.FF TZR");
    CHECK(format.IntervalYmFormat().empty());
    CHECK(format.IntervalDsFormat().empty());
    CHECK(format.NullText().empty());
    CHECK(format.BlobHexRowLength() == 0);
    CHECK(format.DecimalChar() == '.');
    CHECK(format.GroupChar() == ',');
}

TEST_CASE("Setters_WhenCalled_ReadBackTheNewValues")
{
    SqlValues::SqlFormat format;

    format.SetNumberFormat("999");
    format.SetDateFormat("DD");
    format.SetTimestampFormat("FF");
    format.SetTimestampTzFormat("TZR");
    format.SetIntervalYmFormat("YY");
    format.SetIntervalDsFormat("SS");
    format.SetNullText("(null)");
    format.SetBlobHexRowLength(16);
    format.SetDecimalChar(',');
    format.SetGroupChar(' ');

    CHECK(format.NumberFormat() == "999");
    CHECK(format.DateFormat() == "DD");
    CHECK(format.TimestampFormat() == "FF");
    CHECK(format.TimestampTzFormat() == "TZR");
    CHECK(format.IntervalYmFormat() == "YY");
    CHECK(format.IntervalDsFormat() == "SS");
    CHECK(format.NullText() == "(null)");
    CHECK(format.BlobHexRowLength() == 16);
    CHECK(format.DecimalChar() == ',');
    CHECK(format.GroupChar() == ' ');
}

TEST_CASE("Render_WhenValueIsNull_WritesTheNullMarker")
{
    SqlValues::SqlFormat format;
    CHECK(format.Render(SqlValues::SqlValue()).empty());

    format.SetNullText("(null)");

    CHECK(format.Render(SqlValues::SqlValue()) == "(null)");
    CHECK(Rendered(format, [](SqlValues::SqlArena& arena) {
              return SqlValues::SqlValue::StoreNull(arena);
          }) == "(null)");
}

TEST_CASE("Render_WhenValueIsTextOrUnsupported_CopiesItsBytes")
{
    const SqlValues::SqlFormat format;

    CHECK(RenderedBytes(format, SqlValueKind::Text, {'a', 'b', 'c'}) == "abc");
    CHECK(RenderedBytes(format, SqlValueKind::Text, {}).empty());
    CHECK(RenderedBytes(format, SqlValueKind::Unsupported, {0x01, 'z'}) == "\x01z");
}

TEST_CASE("Render_WhenValueIsRaw_WritesUppercaseHexadecimal")
{
    SqlValues::SqlFormat format;
    CHECK(RenderedBytes(format, SqlValueKind::Raw, {0x00, 0xFF, 0x7A}) == "00FF7A");
    CHECK(RenderedBytes(format, SqlValueKind::Raw, {}).empty());

    format.SetBlobHexRowLength(5);
    CHECK(RenderedBytes(format, SqlValueKind::Raw, {0x00, 0xFF, 0x7A}) == "00FF7A");
}

TEST_CASE("Render_WhenRawIsLongerThanTheHexRowLength_CutsItAtThatManyBytes")
{
    SqlValues::SqlFormat format;
    format.SetBlobHexRowLength(2);

    CHECK(RenderedBytes(format, SqlValueKind::Raw, {0x00, 0xFF, 0x7A}) == "00FF");
}

TEST_CASE("Render_WhenBodySizeDoesNotMatchTheKind_ReturnsEmptyText")
{
    const SqlValues::SqlFormat format;

    for (const SqlValueKind kind :
         {SqlValueKind::Number, SqlValueKind::BinaryFloat, SqlValueKind::BinaryDouble, SqlValueKind::Date,
          SqlValueKind::Timestamp, SqlValueKind::TimestampTz, SqlValueKind::IntervalYm,
          SqlValueKind::IntervalDs, SqlValueKind::KindCount}) {
        CAPTURE(static_cast<int>(kind));
        CHECK(RenderedBytes(format, kind, {1}).empty());
    }
}

TEST_CASE("Render_WhenNumberPictureIsMinimal_WritesTheCanonicalText")
{
    SqlValues::SqlFormat format;
    CHECK(RenderedNumber(format, OneThousandTwoHundredThirtyFourPointFiveSixSevenEight()) == "1234.5678");
    CHECK(NumberAs(" tm ", MinusOneThousandTwoHundredThirtyFourPointFive()) == "-1234.5");

    format.SetDecimalChar(',');
    CHECK(RenderedNumber(format, OneThousandTwoHundredThirtyFourPointFiveSixSevenEight()) == "1234,5678");
}

TEST_CASE("IsMinimalNumberFormat_WhenPictureIsTmOrTm9_ReturnsTrue")
{
    SqlValues::SqlFormat format;
    CHECK(format.IsMinimalNumberFormat());

    format.SetNumberFormat(" tm ");
    CHECK(format.IsMinimalNumberFormat());
    format.SetNumberFormat("Tm9");
    CHECK(format.IsMinimalNumberFormat());
    format.SetNumberFormat("TM8");
    CHECK_FALSE(format.IsMinimalNumberFormat());
    format.SetNumberFormat("9999");
    CHECK_FALSE(format.IsMinimalNumberFormat());
}

TEST_CASE("Render_WhenNumberPictureHasFractionDigits_RoundsHalfUp")
{
    const Bytes value = OneThousandTwoHundredThirtyFourPointFiveSixSevenEight();

    CHECK(NumberAs("9999.99", value) == "1234.57");
    CHECK(NumberAs("9999D99", value) == "1234.57");
    CHECK(NumberAs("99 99.9", value) == "1234.6");
    CHECK(NumberAs("9999", value) == "1235");
    CHECK(NumberAs("9999.", value) == "1235.");
}

TEST_CASE("Render_WhenRoundingCarriesPastTheIntegerDigits_WritesHashesAsWideAsTheModel")
{
    CHECK(NumberAs("999.9", NineHundredNinetyNinePointNineSix()) == "######");
}

TEST_CASE("Render_WhenNumberHasFewerDigitsThanThePicture_PadsTheFractionWithZeros")
{
    CHECK(NumberAs("9999.99", OneThousandTwoHundredThirtyFour()) == "1234.00");
    CHECK(NumberAs("0.99", FiveHundredths()) == "0.05");
    CHECK(NumberAs("9.99", Zero()) == ".00");
}

TEST_CASE("Render_WhenNumberPictureGroupsDigits_InsertsTheGroupCharEveryThreeDigits")
{
    CHECK(NumberAs("9G999G999D99", OneMillionAndAFraction()) == "1,234,567.89");
    CHECK(NumberAs("9,999,999.99", OneMillionAndAFraction()) == "1,234,567.89");

    SqlValues::SqlFormat format;
    format.SetNumberFormat("9G999G999D99");
    format.SetGroupChar('.');
    format.SetDecimalChar(',');
    CHECK(RenderedNumber(format, OneMillionAndAFraction()) == "1.234.567,89");
}

TEST_CASE("Render_WhenNumberPictureHasASign_WritesPlusOrMinus")
{
    CHECK(NumberAs("S9999", OneThousandTwoHundredThirtyFourPointFiveSixSevenEight()) == "+1235");
    CHECK(NumberAs("s9999", MinusOneThousandTwoHundredThirtyFourPointFive()) == "-1235");
}

TEST_CASE("Render_WhenNumberPictureHasNoSignAndValueIsNegative_WritesAMinus")
{
    CHECK(NumberAs("9999.9", MinusOneThousandTwoHundredThirtyFourPointFive()) == "-1234.5");
}

TEST_CASE("Render_WhenNumberPictureHasACurrency_WritesADollarFirst")
{
    CHECK(NumberAs("$9,999.99", OneThousandTwoHundredThirtyFourPointFiveSixSevenEight()) == "$1,234.57");
    CHECK(NumberAs("L9999", OneThousandTwoHundredThirtyFourPointFiveSixSevenEight()) == "$1235");
    // Oracle refuses $S (ORA-01481); the grid writes the sign before the currency, as without S.
    CHECK(NumberAs("$S9999", MinusOneThousandTwoHundredThirtyFourPointFive()) == "-$1235");
}

TEST_CASE("Render_WhenNumberPictureHasV_ShiftsTheFractionIntoTheIntegerField")
{
    CHECK(NumberAs("9999V99", OneThousandTwoHundredThirtyFourPointFiveSixSevenEight()) == "123457");
}

// Oracle refuses both models (ORA-01481). The grid writes the point, and the digits after V or the point
// are fraction digits.
TEST_CASE("Render_WhenNumberPictureHasVAndAPoint_WritesThePointAndCountsTheDigitsAfterEitherAsFraction")
{
    CHECK(NumberAs("9999.V99", OneThousandTwoHundredThirtyFourPointFiveSixSevenEight()) == "1234.57");
    CHECK(NumberAs("99V.99", OneThousandTwoHundredThirtyFourPointFiveSixSevenEight()) == "######");
}

TEST_CASE("Render_WhenNumberPictureIsScientific_WritesOneIntegerDigitAndATwoDigitExponent")
{
    const Bytes value = OneThousandTwoHundredThirtyFourPointFiveSixSevenEight();

    CHECK(NumberAs("9.99EEEE", value) == "1.23E+03");
    CHECK(NumberAs("9.99eeee", value) == "1.23E+03");
    CHECK(NumberAs("9EEEE", value) == "1E+03");
    CHECK(NumberAs("9.9EEEE", MinusOneThousandTwoHundredThirtyFourPointFive()) == "-1.2E+03");
    CHECK(NumberAs("9.9EEEE", OneThousandTwoHundredThirtyFour()) == "1.2E+03");
}

TEST_CASE("Render_WhenScientificPictureHasDOrAPoint_WritesTheDecimalCharOnlyForD")
{
    const Bytes value = OneThousandTwoHundredThirtyFourPointFiveSixSevenEight();
    SqlValues::SqlFormat format;
    format.SetDecimalChar(',');

    format.SetNumberFormat("9D99EEEE");
    CHECK(RenderedNumber(format, value) == "1,23E+03");
    format.SetNumberFormat("9.99EEEE");
    CHECK(RenderedNumber(format, value) == "1.23E+03");
}

TEST_CASE("Render_WhenScientificRoundingCarries_RaisesTheExponent")
{
    CHECK(NumberAs("9.99EEEE", NinePointNineNineSix()) == "1.00E+01");
}

TEST_CASE("Render_WhenScientificValueIsBelowOne_WritesTheNegativePowerOfItsFirstDigit")
{
    CHECK(NumberAs("9.9EEEE", OneHalf()) == "5.0E-01");
    CHECK(NumberAs("9.9EEEE", MinusOneHalf()) == "-5.0E-01");
    CHECK(NumberAs("9.9EEEE", FiveHundredths()) == "5.0E-02");
    CHECK(NumberAs("9.99EEEE", OneHundredTwentyThreeTenThousandths()) == "1.23E-02");
}

TEST_CASE("Render_WhenScientificValueIsZero_WritesAZeroExponentAndNoIntegerDigit")
{
    CHECK(NumberAs("9.9EEEE", Zero()) == ".0E+00");
}

TEST_CASE("Render_WhenValueIsBinaryFloatOrDouble_WritesItsShortestRoundTripDigits")
{
    SqlValues::SqlFormat format;
    CHECK(RenderedPod(format, SqlValueKind::BinaryFloat, 1.5F) == "1.5");
    CHECK(RenderedPod(format, SqlValueKind::BinaryDouble, 0.1) == "0.10000000000000001");

    format.SetDecimalChar(',');
    CHECK(RenderedPod(format, SqlValueKind::BinaryDouble, 2.25) == "2,25");
}

TEST_CASE("Render_WhenBinaryValueIsNotFinite_WritesNaNOrInf")
{
    const SqlValues::SqlFormat format;

    CHECK(RenderedPod(format, SqlValueKind::BinaryDouble, std::numeric_limits<double>::quiet_NaN()) == "NaN");
    CHECK(RenderedPod(format, SqlValueKind::BinaryFloat, std::numeric_limits<float>::infinity()) == "Inf");
    CHECK(RenderedPod(format, SqlValueKind::BinaryDouble, -std::numeric_limits<double>::infinity()) ==
          "-Inf");
}

TEST_CASE("Render_WhenDateUsesTheDefaultPicture_WritesIsoDateAndTime")
{
    CHECK(RenderedPod(SqlValues::SqlFormat(), SqlValueKind::Date, SampleDate()) == "2024-03-05 14:07:09");
}

TEST_CASE("Render_WhenDatePictureIsLowerCase_ResolvesTheSameTokensAndSpellsNamesAsTheModel")
{
    CHECK(DateAs("dd-mon-yyyy hh24:mi:ss", SampleDate()) == "05-mar-2024 14:07:09");
    CHECK(DateAs("Dy Mon Am", SampleDate()) == "Tue Mar Pm");
}

TEST_CASE("Render_WhenDatePictureNamesMonthAndDay_PadsTheFullNamesToNineCharacters")
{
    CHECK(DateAs("DAY DY MONTH MON", SampleDate()) == "TUESDAY   TUE MARCH     MAR");
    CHECK(DateAs("FMDAY MONTH", SampleDate()) == "TUESDAY MARCH");
}

TEST_CASE("Render_WhenDatePictureAsksTheDayOfYear_CountsLeapDays")
{
    SqlValues::SqlDate date = SampleDate();
    CHECK(DateAs("DDD", date) == "065");

    date.month = 12;
    date.day = 31;
    CHECK(DateAs("DDD", date) == "366");

    date.year = 2023;
    CHECK(DateAs("DDD", date) == "365");

    date.year = 2000;
    date.month = 3;
    date.day = 1;
    CHECK(DateAs("DDD", date) == "061");

    date.year = 1900;
    CHECK(DateAs("DDD DAY", date) == "060 THURSDAY ");
}

TEST_CASE("Render_WhenDatePictureUsesATwelveHourClock_WritesTheHourAndMeridian")
{
    SqlValues::SqlDate date = SampleDate();
    CHECK(DateAs("HH12 AM", date) == "02 PM");
    CHECK(DateAs("HH P.M.", date) == "02 P.M.");

    date.hour = 0;
    CHECK(DateAs("HH12 PM", date) == "12 AM");
    CHECK(DateAs("HH A.M.", date) == "12 A.M.");
}

TEST_CASE("Render_WhenDatePictureAsksSecondsPastMidnight_WritesFiveDigits")
{
    SqlValues::SqlDate date = SampleDate();
    CHECK(DateAs("SSSSS", date) == "50829");

    date.hour = 0;
    CHECK(DateAs("SSSSS", date) == "00429");
}

TEST_CASE("Render_WhenDatePictureHasYearForms_WritesTheMatchingDigits")
{
    CHECK(DateAs("YYYY YYY YY RR RRRR IYYY", SampleDate()) == "2024 024 24 24 2024 2024");
}

TEST_CASE("Render_WhenDatePictureHasASignedYear_WritesAMinusOnlyBeforeTheYearsBeforeChrist")
{
    SqlValues::SqlDate date = SampleDate();
    CHECK(DateAs("SYYYY", date) == "2024");
    CHECK(DateAs("syyyy-MM", date) == "2024-03");
    CHECK(DateAs("MM SYYYY", date) == "03  2024");

    date.year = -44;
    CHECK(DateAs("SYYYY", date) == "-0044");
}

TEST_CASE("Render_WhenDatePictureHasAnEra_WritesAdOrBc")
{
    SqlValues::SqlDate date = SampleDate();
    CHECK(DateAs("AD B.C.", date) == "AD A.D.");

    date.year = -44;
    CHECK(DateAs("YYYY BC A.D.", date) == "0044 BC B.C.");
    CHECK(DateAs("YY", date) == "44");
}

TEST_CASE("Render_WhenDatePictureHasQuotedText_CopiesItWithoutTheQuotes")
{
    CHECK(DateAs("\"day\" DD \"at\" HH24", SampleDate()) == "day 05 at 14");
    CHECK(DateAs("DD \"open", SampleDate()) == "05 open");
}

TEST_CASE("Render_WhenDatePictureHasCharactersOutsideTheTokens_CopiesThem")
{
    CHECK(DateAs("MM/DD; -", SampleDate()) == "03/05; -");
}

TEST_CASE("Render_WhenDatePictureHasSingleLetterElements_WritesYearDigitWeekdayAndQuarter")
{
    CHECK(DateAs("MM/DD, y d Q", SampleDate()) == "03/05, 4 3 1");
}

TEST_CASE("Render_WhenDatePictureAsksFractionalSeconds_WritesNothingForThem")
{
    CHECK(DateAs("SS.FF3", SampleDate()) == "09.");
}

TEST_CASE("Render_WhenTimestampUsesTheDefaultPicture_WritesNineFractionalDigits")
{
    CHECK(RenderedPod(SqlValues::SqlFormat(), SqlValueKind::Timestamp, SampleTimestamp()) ==
          "2024-03-05 14:07:09.123456789");
}

TEST_CASE("Render_WhenTimestampPictureLimitsFractionalDigits_KeepsTheLeadingOnes")
{
    CHECK(TimestampAs("SS.FF3", SampleTimestamp()) == "09.123");
    CHECK(TimestampAs("SSXFF1", SampleTimestamp()) == "09.1");
    CHECK(TimestampAs("FF0", SampleTimestamp()) == "1234567890");
}

TEST_CASE("Render_WhenTimestampColumnHasAPrecision_WritesThatManyDigitsForABareFF")
{
    CHECK(TimestampInColumnAs("SSXFF", 123457000, SqlValues::FractionalPrecision(6)) == "09.123457");
    CHECK(TimestampInColumnAs("SSXFF", 123000000, SqlValues::FractionalPrecision(3)) == "09.123");
    CHECK(TimestampInColumnAs("SSXFF", 123456789, SqlValues::FractionalPrecision(9)) == "09.123456789");
    CHECK(TimestampInColumnAs("SS.FF3", 123457000, SqlValues::FractionalPrecision(6)) == "09.123");
}

TEST_CASE("Render_WhenTimestampColumnHasNoFraction_WritesNoFractionAndNoRadixCharacter")
{
    CHECK(TimestampInColumnAs("SSXFF", 0, SqlValues::FractionalPrecision(0)) == "09");
    CHECK(TimestampInColumnAs("SS.FF", 0, SqlValues::FractionalPrecision(0)) == "09.");
    CHECK(TimestampInColumnAs("SSXFF3", 0, SqlValues::FractionalPrecision(0)) == "09000");
    CHECK(TimestampInColumnAs("SSXSS", 0, SqlValues::FractionalPrecision(0)) == "0909");
}

TEST_CASE("Render_WhenSessionDecimalCharIsAComma_WritesItForXAndKeepsALiteralDot")
{
    SqlValues::SqlFormat format;
    format.SetDecimalChar(',');
    format.SetTimestampFormat("DD/MM/RR HH24:MI:SSXFF3");
    CHECK(RenderedPod(format, SqlValueKind::Timestamp, SampleTimestamp()) == "05/03/24 14:07:09,123");
    format.SetTimestampFormat("SS.FF3");
    CHECK(RenderedPod(format, SqlValueKind::Timestamp, SampleTimestamp()) == "09.123");
}

TEST_CASE("FractionalPrecision_WhenDigitsAreOutOfRange_KeepsThemBetweenZeroAndNine")
{
    CHECK(SqlValues::FractionalPrecision().Digits() == 9);
    CHECK(SqlValues::FractionalPrecision(12).Digits() == 9);
    CHECK(SqlValues::FractionalPrecision(-1).Digits() == 0);
}

TEST_CASE("Render_WhenTimestampHasNoZoneAndPictureAsksOne_WritesAZeroOffset")
{
    CHECK(TimestampAs("TZH:TZM[TZR]", SampleTimestamp()) == "+00:00[]");
}

TEST_CASE("Render_WhenTimestampTzUsesTheDefaultPicture_WritesTheNumericOffset")
{
    const SqlValues::SqlFormat format;
    CHECK(RenderedPod(format, SqlValueKind::TimestampTz, SampleTimestamp()) ==
          "2024-03-05 14:07:09.123456789 +05:30");

    SqlValues::SqlTimestamp west = SampleTimestamp();
    west.tzHour = -3;
    west.tzMinute = -30;
    CHECK(RenderedPod(format, SqlValueKind::TimestampTz, west) == "2024-03-05 14:07:09.123456789 -03:30");
}

TEST_CASE("Render_WhenTimestampTzHasARegion_WritesTheRegionNameInCapitalsUnlessTheModelIsLowerCase")
{
    CHECK(TimestampTzAs("TZR", InRegion(SampleTimestamp(), "Europe/Paris")) == "EUROPE/PARIS");
    CHECK(TimestampTzAs("tzr", InRegion(SampleTimestamp(), "Europe/Paris")) == "Europe/Paris");
}

TEST_CASE("Render_WhenRegionFlagIsSetWithoutAName_WritesTheNumericOffset")
{
    CHECK(TimestampTzAs("TZR", InRegion(SampleTimestamp(), "")) == "+05:30");
}

TEST_CASE("Render_WhenRegionLengthExceedsItsBuffer_StopsAtTheBufferSize")
{
    SqlValues::SqlTimestamp timestamp = InRegion(SampleTimestamp(), "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345");
    timestamp.tzRegionLen = 200;

    CHECK(TimestampTzAs("TZR", timestamp) == "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345");
}

TEST_CASE("Render_WhenTimestampTzPictureAsksHourAndMinuteOffsets_WritesThemSigned")
{
    SqlValues::SqlTimestamp timestamp = SampleTimestamp();
    CHECK(TimestampTzAs("TZH:TZM", timestamp) == "+05:30");

    timestamp.tzHour = -5;
    timestamp.tzMinute = -30;
    CHECK(TimestampTzAs("TZH:TZM", timestamp) == "-05:30");
}

TEST_CASE("Render_WhenValueIsTimestampLtz_UsesTheTimeZonePicture")
{
    SqlValues::SqlFormat format;
    format.SetTimestampTzFormat("HH24 TZH");

    CHECK(RenderedPod(format, SqlValueKind::TimestampLtz, SampleTimestamp()) == "14 +05");
}

TEST_CASE("Render_WhenIntervalYmPictureIsEmpty_WritesSignYearsAndTwoDigitMonths")
{
    const SqlValues::SqlFormat format;

    CHECK(RenderedPod(format, SqlValueKind::IntervalYm, SqlValues::SqlIntervalYm{1, 2}) == "+1-02");
    CHECK(RenderedPod(format, SqlValueKind::IntervalYm, SqlValues::SqlIntervalYm{-1, -2}) == "-1-02");
    CHECK(RenderedPod(format, SqlValueKind::IntervalYm, SqlValues::SqlIntervalYm{0, -5}) == "-0-05");
}

TEST_CASE("Render_WhenIntervalYmPictureHasTokens_WritesYearsAndMonthsAtTheirWidths")
{
    CHECK(IntervalYmAs("YYYY-MM", SqlValues::SqlIntervalYm{3, 4}) == "0003-04");
    CHECK(IntervalYmAs("YYY/M", SqlValues::SqlIntervalYm{3, 4}) == "003/4");
    CHECK(IntervalYmAs("yy y", SqlValues::SqlIntervalYm{3, 4}) == "03 3");
}

TEST_CASE("Render_WhenIntervalYmIsNegative_WritesOneMinusBeforeTheFirstField")
{
    CHECK(IntervalYmAs("YYYY-MM", SqlValues::SqlIntervalYm{-3, -4}) == "-0003-04");
    CHECK(IntervalYmAs("[MM]", SqlValues::SqlIntervalYm{0, -4}) == "[-04]");
}

TEST_CASE("Render_WhenIntervalYmPictureHasItsOwnSign_WritesNoOtherSign")
{
    CHECK(IntervalYmAs("+YY-MM", SqlValues::SqlIntervalYm{-3, -4}) == "+03-04");
    CHECK(IntervalYmAs("-YY", SqlValues::SqlIntervalYm{3, 4}) == "-03");
}

TEST_CASE("Render_WhenIntervalYmPictureHasQuotedText_CopiesItWithoutTheQuotes")
{
    CHECK(IntervalYmAs("Y \"years\" M \"months", SqlValues::SqlIntervalYm{3, 4}) == "3 years 4 months");
}

TEST_CASE("Render_WhenIntervalDsPictureIsEmpty_WritesSignDaysTimeAndNanoseconds")
{
    const SqlValues::SqlFormat format;

    CHECK(RenderedPod(format, SqlValueKind::IntervalDs, SampleDaysSeconds(1)) == "+3 04:05:06.000000007");
    CHECK(RenderedPod(format, SqlValueKind::IntervalDs, SampleDaysSeconds(-1)) == "-3 04:05:06.000000007");

    SqlValues::SqlIntervalDs fractionOnly{};
    fractionOnly.fsec = -7;
    CHECK(RenderedPod(format, SqlValueKind::IntervalDs, fractionOnly) == "-0 00:00:00.000000007");
}

TEST_CASE("Render_WhenIntervalDsPictureHasTokens_WritesEachField")
{
    CHECK(IntervalDsAs("DD HH:MI:SS.FF", SampleDaysSeconds(1)) == "3 04:05:06.000000007");
    CHECK(IntervalDsAs("dd days hh", SampleDaysSeconds(1)) == "3 days 04");

    SqlValues::SqlIntervalDs interval = SampleDaysSeconds(1);
    interval.fsec = 123456789;
    CHECK(IntervalDsAs("SS.FF3", interval) == "06.123");
}

TEST_CASE("Render_WhenIntervalDsIsNegative_WritesOneMinusBeforeTheFirstField")
{
    CHECK(IntervalDsAs("DD HH", SampleDaysSeconds(-1)) == "-3 04");

    SqlValues::SqlIntervalDs fraction{};
    fraction.fsec = -120000000;
    CHECK(IntervalDsAs("FF2 FF1", fraction) == "-12 1");
}

TEST_CASE("Render_WhenIntervalDsPictureHasItsOwnSign_WritesNoOtherSign")
{
    CHECK(IntervalDsAs("+DD", SampleDaysSeconds(-1)) == "+3");
    CHECK(IntervalDsAs("-FF1", SampleDaysSeconds(1)) == "-0");
}

TEST_CASE("Render_WhenIntervalDsPictureHasQuotedText_CopiesItWithoutTheQuotes")
{
    CHECK(IntervalDsAs("\"MI\" MI \"SS", SampleDaysSeconds(1)) == "MI 05 SS");
}
