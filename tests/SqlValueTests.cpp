#include "Common/SqlArena.h"
#include "Common/SqlNumber.h"
#include "Common/SqlValue.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstring>
#include <iterator>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

using Bytes = std::vector<unsigned char>;
using Common::SqlArena;
using Common::SqlValue;
using Common::SqlValueKind;

// One arena per test, as a fetch fills one per result set; each store hands back the value handle a
// grid cell would resolve to.
class Cells {
public:
    Cells() { REQUIRE(m_arena.Reserve(std::size_t{1} << 20U)); }

    SqlArena& Arena() { return m_arena; }

    SqlValue Of(SqlArena::CellOffset offset)
    {
        REQUIRE(offset != SqlArena::NullOffset);
        return SqlValue(m_arena.At(offset));
    }

    SqlValue Text(std::string_view text, unsigned flags = Common::evfNone)
    {
        return Of(SqlValue::StoreText(m_arena, text.data(), text.size(), flags));
    }

    SqlValue Raw(SqlValueKind kind, const Bytes& bytes, unsigned flags = Common::evfNone)
    {
        return Of(SqlValue::Store(m_arena, kind, Common::SqlValueBody{bytes.data(), bytes.size()}, flags));
    }

    template <typename T> SqlValue Pod(SqlValueKind kind, const T& value)
    {
        return Of(SqlValue::StorePod(m_arena, kind, value));
    }

    SqlValue Number(const Bytes& oci)
    {
        Common::SqlNumber number;
        REQUIRE(Common::SqlNumber::Decode(oci.data(), static_cast<int>(oci.size()), number));
        return Of(SqlValue::StoreNumber(m_arena, number));
    }

    SqlValue Null(unsigned flags = Common::evfInterned) { return Of(SqlValue::StoreNull(m_arena, flags)); }

    SqlValue Date(const Common::SqlDate& value) { return Pod(SqlValueKind::Date, value); }
    SqlValue Zoned(const Common::SqlTimestamp& value) { return Pod(SqlValueKind::TimestampTz, value); }
    SqlValue YearsMonths(const Common::SqlIntervalYm& value) { return Pod(SqlValueKind::IntervalYm, value); }
    SqlValue DaysSeconds(const Common::SqlIntervalDs& value) { return Pod(SqlValueKind::IntervalDs, value); }

    template <typename T> std::string Literal(SqlValueKind kind, const T& value)
    {
        return Pod(kind, value).ToSqlLiteral();
    }

private:
    SqlArena m_arena;
};

// a < b, checked both ways round since Compare promises a total order.
bool IsBefore(const SqlValue& a, const SqlValue& b)
{
    return a.Compare(b) < 0 && b.Compare(a) > 0;
}

bool AreEqual(const SqlValue& a, const SqlValue& b)
{
    return 0 == a.Compare(b) && 0 == b.Compare(a);
}

// 2024-03-05 14:07:09.
Common::SqlDate SampleDate()
{
    return Common::SqlDate{2024, 3, 5, 14, 7, 9};
}

Common::SqlTimestamp SampleTimestamp()
{
    Common::SqlTimestamp timestamp{};
    timestamp.year = 2024;
    timestamp.month = 3;
    timestamp.day = 5;
    timestamp.hour = 14;
    timestamp.minute = 7;
    timestamp.second = 9;
    timestamp.fsec = 123456789;
    timestamp.tzHour = 5;
    timestamp.tzMinute = 30;
    return timestamp;
}

Common::SqlTimestamp InRegion(Common::SqlTimestamp timestamp, std::string_view region)
{
    std::memcpy(&timestamp.tzRegion, region.data(), region.size());
    timestamp.tzRegionLen = static_cast<unsigned char>(region.size());
    timestamp.tzFlags = Common::etfRegion;
    return timestamp;
}

Common::SqlIntervalDs SampleDaysSeconds()
{
    return Common::SqlIntervalDs{3, 4, 5, 6, 7};
}

// Oracle NUMBER encodings, as in SqlNumberTests.cpp.
Bytes One()
{
    return {0xC1, 2};
}

Bytes Two()
{
    return {0xC1, 3};
}

Bytes OneThousandTwoHundredThirtyFourPointFiveSixSevenEight()
{
    return {0xC2, 13, 35, 57, 79};
}

} // namespace

TEST_CASE("SqlValueBand_WhenKindsAreGrouped_FollowsTheDocumentedSortOrder")
{
    CHECK(Common::SqlValueBand(SqlValueKind::Null) == Common::evbNull);
    CHECK(Common::SqlValueBand(SqlValueKind::Number) == Common::evbNumeric);
    CHECK(Common::SqlValueBand(SqlValueKind::BinaryFloat) == Common::evbNumeric);
    CHECK(Common::SqlValueBand(SqlValueKind::BinaryDouble) == Common::evbNumeric);
    CHECK(Common::SqlValueBand(SqlValueKind::Date) == Common::evbTemporal);
    CHECK(Common::SqlValueBand(SqlValueKind::Timestamp) == Common::evbTemporal);
    CHECK(Common::SqlValueBand(SqlValueKind::TimestampTz) == Common::evbTemporal);
    CHECK(Common::SqlValueBand(SqlValueKind::TimestampLtz) == Common::evbTemporal);
    CHECK(Common::SqlValueBand(SqlValueKind::IntervalYm) == Common::evbInterval);
    CHECK(Common::SqlValueBand(SqlValueKind::IntervalDs) == Common::evbInterval);
    CHECK(Common::SqlValueBand(SqlValueKind::Text) == Common::evbText);
    CHECK(Common::SqlValueBand(SqlValueKind::Raw) == Common::evbRaw);
    CHECK(Common::SqlValueBand(SqlValueKind::Unsupported) == Common::evbUnsupported);
    CHECK(Common::SqlValueBand(SqlValueKind::KindCount) == Common::evbUnsupported);
    CHECK(Common::evbNull < Common::evbNumeric);
    CHECK(Common::evbNumeric < Common::evbTemporal);
    CHECK(Common::evbTemporal < Common::evbInterval);
    CHECK(Common::evbInterval < Common::evbText);
    CHECK(Common::evbText < Common::evbRaw);
    CHECK(Common::evbRaw < Common::evbUnsupported);
}

namespace {

// What every reader of a handle reports, on one line, so that two handles can be compared whole.
std::string Readings(const SqlValue& value)
{
    std::size_t length = 99;
    float single = 0;
    double wide = 0;
    const char* text = value.Text(length);
    std::ostringstream out;
    out << "kind=" << static_cast<int>(value.Kind()) << " null=" << value.IsNull()
        << " truncated=" << value.IsTruncated() << " payload=" << (nullptr != value.Payload())
        << " bytes=" << value.PayloadBytes() << " header=" << (nullptr != value.Header())
        << " body=" << (nullptr != value.Body()) << " text=" << (nullptr != text) << '/' << length
        << " number=" << (nullptr != value.Number()) << " date=" << (nullptr != value.Date())
        << " timestamp=" << (nullptr != value.Timestamp()) << " ym=" << (nullptr != value.IntervalYm())
        << " ds=" << (nullptr != value.IntervalDs()) << " float=" << value.BinaryFloat(single)
        << " double=" << value.BinaryDouble(wide);
    return out.str();
}

} // namespace

TEST_CASE("SqlValue_WhenHandleHasNoPayload_IsANullWithNothingToRead")
{
    const std::string nothing =
        "kind=0 null=1 truncated=0 payload=0 bytes=0 header=0 body=0 text=0/0 number=0 "
        "date=0 timestamp=0 ym=0 ds=0 float=0 double=0";

    CHECK(Readings(SqlValue()) == nothing);
    CHECK(Readings(SqlValue(nullptr)) == nothing);
}

TEST_CASE("Store_WhenBodyIsValid_WritesAnEightByteHeaderBeforeTheBody")
{
    Cells cells;

    const SqlValue value = cells.Raw(SqlValueKind::Raw, {0x01, 0x02, 0x03}, Common::evfTruncated);

    REQUIRE(value.Header() != nullptr);
    CHECK(value.Header()->kind == static_cast<unsigned char>(SqlValueKind::Raw));
    CHECK(value.Header()->flags == Common::evfTruncated);
    CHECK(value.Header()->len == 3);
    CHECK(value.Header()->textOffset == SqlArena::NullOffset);
    CHECK(value.Kind() == SqlValueKind::Raw);
    CHECK(value.PayloadBytes() == 11);
    CHECK(value.Body() == std::next(static_cast<const char*>(value.Payload()), 8));
    CHECK(std::memcmp(value.Body(), "\x01\x02\x03", 3) == 0);
    CHECK(value.IsTruncated());
    CHECK_FALSE(value.IsNull());
}

TEST_CASE("Store_WhenBodyIsEmpty_StoresTheHeaderAlone")
{
    Cells cells;

    const SqlValue value = cells.Raw(SqlValueKind::Text, {});

    CHECK(value.PayloadBytes() == 8);
    CHECK_FALSE(value.IsNull());
    CHECK_FALSE(value.IsTruncated());
}

TEST_CASE("Store_WhenBodyIsAtTheLengthLimit_StoresIt")
{
    Cells cells;
    const Bytes longest(Common::SqlValueHeader::MaxLen, 'x');

    const SqlValue value = cells.Raw(SqlValueKind::Text, longest);

    CHECK(value.Header()->len == Common::SqlValueHeader::MaxLen);
}

TEST_CASE("Store_WhenRequestCannotBeStored_ReturnsTheNullOffset")
{
    Cells cells;
    const Bytes tooLong(std::size_t{Common::SqlValueHeader::MaxLen} + 1, 'x');
    const char body = 'x';

    CHECK(SqlValue::Store(cells.Arena(), SqlValueKind::Null, Common::SqlValueBody{&body, 1}) ==
          SqlArena::NullOffset);
    CHECK(SqlValue::Store(cells.Arena(), SqlValueKind::Text,
                          Common::SqlValueBody{tooLong.data(), tooLong.size()}) == SqlArena::NullOffset);
    CHECK(SqlValue::Store(cells.Arena(), SqlValueKind::Text, Common::SqlValueBody{nullptr, 1}) ==
          SqlArena::NullOffset);
}

TEST_CASE("Store_WhenArenaIsNotReserved_ReturnsTheNullOffset")
{
    SqlArena arena;
    const char body = 'x';

    CHECK(SqlValue::Store(arena, SqlValueKind::Text, Common::SqlValueBody{&body, 1}) == SqlArena::NullOffset);
    CHECK(SqlValue::StoreNull(arena) == SqlArena::NullOffset);
}

TEST_CASE("StoreText_WhenTextIsStored_ReadsBackTheSameBytes")
{
    Cells cells;
    std::size_t length = 0;

    const SqlValue value = cells.Text("abc", Common::evfTruncated);
    const char* text = value.Text(length);

    CHECK(value.Kind() == SqlValueKind::Text);
    CHECK(std::string(text, length) == "abc");
    CHECK(value.IsTruncated());
}

TEST_CASE("StoreNull_WhenStored_IsAHeaderOnlyNullFlaggedAsShared")
{
    Cells cells;

    const SqlValue shared = cells.Null();
    const SqlValue plain = cells.Null(Common::evfNone);

    CHECK(shared.IsNull());
    CHECK(shared.Payload() != nullptr);
    CHECK(shared.PayloadBytes() == 8);
    CHECK(shared.Header()->flags == Common::evfInterned);
    CHECK(shared.Header()->textOffset == SqlArena::NullOffset);
    CHECK(plain.Header()->flags == Common::evfNone);
}

TEST_CASE("StoreNumber_WhenNumberIsStored_ReadsBackTheSameValue")
{
    Cells cells;

    const SqlValue value = cells.Number(OneThousandTwoHundredThirtyFourPointFiveSixSevenEight());

    REQUIRE(value.Number() != nullptr);
    CHECK(value.Number()->ToCanonical() == "1234.5678");
    CHECK(value.Header()->len == sizeof(Common::SqlNumber));
    CHECK(value.Header()->flags == Common::evfNone);
}

TEST_CASE("TypedAccessors_WhenKindAndSizeMatch_ReturnTheBody")
{
    Cells cells;
    const Common::SqlIntervalYm yearsMonths{1, 2};
    float single = 0;
    double wide = 0;

    CHECK(cells.Pod(SqlValueKind::Date, SampleDate()).Date()->day == 5);
    CHECK(cells.Pod(SqlValueKind::Timestamp, SampleTimestamp()).Timestamp()->fsec == 123456789);
    CHECK(cells.Pod(SqlValueKind::TimestampTz, SampleTimestamp()).Timestamp() != nullptr);
    CHECK(cells.Pod(SqlValueKind::TimestampLtz, SampleTimestamp()).Timestamp() != nullptr);
    CHECK(cells.Pod(SqlValueKind::IntervalYm, yearsMonths).IntervalYm()->months == 2);
    CHECK(cells.Pod(SqlValueKind::IntervalDs, SampleDaysSeconds()).IntervalDs()->fsec == 7);
    CHECK(cells.Pod(SqlValueKind::BinaryFloat, 1.5F).BinaryFloat(single));
    CHECK(single == 1.5F);
    CHECK(cells.Pod(SqlValueKind::BinaryDouble, 2.5).BinaryDouble(wide));
    CHECK(wide == 2.5);
}

TEST_CASE("TypedAccessors_WhenKindDiffers_ReturnNothing")
{
    Cells cells;
    const SqlValue date = cells.Pod(SqlValueKind::Date, SampleDate());
    std::size_t length = 99;
    float single = 0;
    double wide = 0;

    CHECK(date.Number() == nullptr);
    CHECK(date.Timestamp() == nullptr);
    CHECK(date.IntervalYm() == nullptr);
    CHECK(date.IntervalDs() == nullptr);
    CHECK(date.Text(length) == nullptr);
    CHECK(length == 0);
    CHECK_FALSE(date.BinaryFloat(single));
    CHECK_FALSE(date.BinaryDouble(wide));
    CHECK(cells.Text("x").Date() == nullptr);
}

TEST_CASE("TypedAccessors_WhenBodySizeIsWrong_ReturnNothing")
{
    Cells cells;
    const Bytes three = {1, 2, 3};
    float single = 0;
    double wide = 0;

    CHECK(cells.Raw(SqlValueKind::Number, three).Number() == nullptr);
    CHECK(cells.Raw(SqlValueKind::Date, three).Date() == nullptr);
    CHECK(cells.Raw(SqlValueKind::Timestamp, three).Timestamp() == nullptr);
    CHECK(cells.Raw(SqlValueKind::IntervalYm, three).IntervalYm() == nullptr);
    CHECK(cells.Raw(SqlValueKind::IntervalDs, three).IntervalDs() == nullptr);
    CHECK_FALSE(cells.Raw(SqlValueKind::BinaryFloat, three).BinaryFloat(single));
    CHECK_FALSE(cells.Raw(SqlValueKind::BinaryDouble, three).BinaryDouble(wide));
}

TEST_CASE("Text_WhenKindIsRawOrUnsupported_ReturnsTheBytes")
{
    Cells cells;
    std::size_t length = 0;

    const char* raw = cells.Raw(SqlValueKind::Raw, {0x00, 0xFF}).Text(length);
    CHECK(length == 2);
    CHECK(std::string(raw, length) == std::string("\x00\xFF", 2));

    const char* unsupported = cells.Raw(SqlValueKind::Unsupported, {'z'}).Text(length);
    CHECK(std::string(unsupported, length) == "z");
}

TEST_CASE("Compare_WhenKindsAreInDifferentBands_OrdersByBand")
{
    Cells cells;
    const SqlValue null;
    const SqlValue number = cells.Number(Two());
    const SqlValue date = cells.Pod(SqlValueKind::Date, SampleDate());
    const SqlValue interval = cells.Pod(SqlValueKind::IntervalYm, Common::SqlIntervalYm{1, 2});
    const SqlValue text = cells.Text("a");
    const SqlValue raw = cells.Raw(SqlValueKind::Raw, {0x00});
    const SqlValue unsupported = cells.Raw(SqlValueKind::Unsupported, {0x00});

    CHECK(IsBefore(null, number));
    CHECK(IsBefore(number, date));
    CHECK(IsBefore(date, interval));
    CHECK(IsBefore(interval, text));
    CHECK(IsBefore(text, raw));
    CHECK(IsBefore(raw, unsupported));
}

TEST_CASE("Compare_WhenKindsShareABand_OrdersByKindOrdinal")
{
    Cells cells;

    CHECK(IsBefore(cells.Number(Two()), cells.Pod(SqlValueKind::BinaryFloat, 1.0F)));
    CHECK(IsBefore(cells.Pod(SqlValueKind::BinaryFloat, 9.0F), cells.Pod(SqlValueKind::BinaryDouble, 1.0)));
    CHECK(IsBefore(cells.Pod(SqlValueKind::Date, SampleDate()),
                   cells.Pod(SqlValueKind::Timestamp, SampleTimestamp())));
    CHECK(IsBefore(cells.Pod(SqlValueKind::IntervalYm, Common::SqlIntervalYm{9, 9}),
                   cells.Pod(SqlValueKind::IntervalDs, SampleDaysSeconds())));
}

TEST_CASE("Compare_WhenBothAreNull_TreatsThemAsEqual")
{
    Cells cells;

    CHECK(AreEqual(SqlValue(), cells.Null()));
    CHECK(AreEqual(cells.Null(), cells.Null(Common::evfNone)));
}

TEST_CASE("Compare_WhenValuesAreTheSamePayload_ReturnsZero")
{
    Cells cells;
    const SqlValue malformed = cells.Raw(SqlValueKind::Date, {1, 2, 3});

    CHECK(0 == malformed.Compare(malformed));
}

TEST_CASE("Compare_WhenNumbersDiffer_OrdersThemByValue")
{
    Cells cells;

    CHECK(IsBefore(cells.Number(One()), cells.Number(Two())));
    CHECK(AreEqual(cells.Number(Two()), cells.Number(Two())));
}

TEST_CASE("Compare_WhenATypedBodyIsMalformed_SortsItBeforeAWellFormedOne")
{
    Cells cells;
    const Bytes three = {1, 2, 3};

    CHECK(IsBefore(cells.Raw(SqlValueKind::Number, three), cells.Number(One())));
    CHECK(IsBefore(cells.Raw(SqlValueKind::Date, three), cells.Pod(SqlValueKind::Date, SampleDate())));
    CHECK(IsBefore(cells.Raw(SqlValueKind::Timestamp, three),
                   cells.Pod(SqlValueKind::Timestamp, SampleTimestamp())));
    CHECK(IsBefore(cells.Raw(SqlValueKind::IntervalYm, three),
                   cells.Pod(SqlValueKind::IntervalYm, Common::SqlIntervalYm{1, 2})));
    CHECK(IsBefore(cells.Raw(SqlValueKind::IntervalDs, three),
                   cells.Pod(SqlValueKind::IntervalDs, SampleDaysSeconds())));
    CHECK(IsBefore(cells.Raw(SqlValueKind::BinaryFloat, three), cells.Pod(SqlValueKind::BinaryFloat, 1.0F)));
    CHECK(IsBefore(cells.Raw(SqlValueKind::BinaryDouble, three), cells.Pod(SqlValueKind::BinaryDouble, 1.0)));
}

TEST_CASE("Compare_WhenBothTypedBodiesAreMalformed_TreatsThemAsEqual")
{
    Cells cells;

    CHECK(AreEqual(cells.Raw(SqlValueKind::Number, {1}), cells.Raw(SqlValueKind::Number, {2})));
    CHECK(AreEqual(cells.Raw(SqlValueKind::Date, {1}), cells.Raw(SqlValueKind::Date, {2})));
    CHECK(AreEqual(cells.Raw(SqlValueKind::Timestamp, {1}), cells.Raw(SqlValueKind::Timestamp, {2})));
    CHECK(AreEqual(cells.Raw(SqlValueKind::IntervalYm, {1}), cells.Raw(SqlValueKind::IntervalYm, {2})));
    CHECK(AreEqual(cells.Raw(SqlValueKind::IntervalDs, {1}), cells.Raw(SqlValueKind::IntervalDs, {2})));
}

TEST_CASE("Compare_WhenBothBinaryBodiesAreMalformed_OrdersThemByBytes")
{
    Cells cells;

    CHECK(IsBefore(cells.Raw(SqlValueKind::BinaryFloat, {1}), cells.Raw(SqlValueKind::BinaryFloat, {2})));
    CHECK(
        IsBefore(cells.Raw(SqlValueKind::BinaryDouble, {1}), cells.Raw(SqlValueKind::BinaryDouble, {1, 0})));
}

TEST_CASE("Compare_WhenBinaryFloatsDiffer_PutsNanLastAndZeroesTogether")
{
    Cells cells;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float infinity = std::numeric_limits<float>::infinity();

    CHECK(IsBefore(cells.Pod(SqlValueKind::BinaryFloat, 1.0F), cells.Pod(SqlValueKind::BinaryFloat, 2.0F)));
    CHECK(
        IsBefore(cells.Pod(SqlValueKind::BinaryFloat, infinity), cells.Pod(SqlValueKind::BinaryFloat, nan)));
    CHECK(AreEqual(cells.Pod(SqlValueKind::BinaryFloat, nan), cells.Pod(SqlValueKind::BinaryFloat, nan)));
    CHECK(AreEqual(cells.Pod(SqlValueKind::BinaryFloat, -0.0F), cells.Pod(SqlValueKind::BinaryFloat, 0.0F)));
}

TEST_CASE("Compare_WhenBinaryDoublesDiffer_PutsNanLastAndZeroesTogether")
{
    Cells cells;
    const double nan = std::numeric_limits<double>::quiet_NaN();

    CHECK(IsBefore(cells.Pod(SqlValueKind::BinaryDouble, -1.0), cells.Pod(SqlValueKind::BinaryDouble, 1.0)));
    CHECK(IsBefore(cells.Pod(SqlValueKind::BinaryDouble, 1e300), cells.Pod(SqlValueKind::BinaryDouble, nan)));
    CHECK(AreEqual(cells.Pod(SqlValueKind::BinaryDouble, -0.0), cells.Pod(SqlValueKind::BinaryDouble, 0.0)));
}

TEST_CASE("Compare_WhenDatesDiffer_OrdersThemFieldByFieldFromTheYear")
{
    Cells cells;
    const Common::SqlDate base = SampleDate();

    CHECK(AreEqual(cells.Date(base), cells.Date(base)));
    CHECK(IsBefore(cells.Date(Common::SqlDate{2023, 12, 31, 23, 59, 59}), cells.Date(base)));
    CHECK(IsBefore(cells.Date(Common::SqlDate{2024, 2, 31, 23, 59, 59}), cells.Date(base)));
    CHECK(IsBefore(cells.Date(Common::SqlDate{2024, 3, 4, 23, 59, 59}), cells.Date(base)));
    CHECK(IsBefore(cells.Date(Common::SqlDate{2024, 3, 5, 13, 59, 59}), cells.Date(base)));
    CHECK(IsBefore(cells.Date(Common::SqlDate{2024, 3, 5, 14, 6, 59}), cells.Date(base)));
    CHECK(IsBefore(cells.Date(Common::SqlDate{2024, 3, 5, 14, 7, 8}), cells.Date(base)));
}

TEST_CASE("Compare_WhenTimestampsDiffer_OrdersByWallClockThenZone")
{
    Cells cells;
    const Common::SqlTimestamp base = SampleTimestamp();
    Common::SqlTimestamp earlierDay = base;
    earlierDay.day = 4;
    earlierDay.tzHour = 9;
    Common::SqlTimestamp earlierFraction = base;
    earlierFraction.fsec = 1;
    Common::SqlTimestamp westerHour = base;
    westerHour.tzHour = 4;
    Common::SqlTimestamp westerMinute = base;
    westerMinute.tzMinute = 0;
    Common::SqlTimestamp withDst = base;
    withDst.tzFlags = Common::etfDst;

    CHECK(AreEqual(cells.Zoned(base), cells.Zoned(base)));
    CHECK(IsBefore(cells.Zoned(earlierDay), cells.Zoned(base)));
    CHECK(IsBefore(cells.Zoned(earlierFraction), cells.Zoned(base)));
    CHECK(IsBefore(cells.Zoned(westerHour), cells.Zoned(base)));
    CHECK(IsBefore(cells.Zoned(westerMinute), cells.Zoned(base)));
    CHECK(IsBefore(cells.Zoned(base), cells.Zoned(withDst)));
}

TEST_CASE("Compare_WhenTimestampRegionsDiffer_OrdersByLengthThenBytes")
{
    Cells cells;
    const Common::SqlTimestamp base = SampleTimestamp();

    CHECK(IsBefore(cells.Zoned(InRegion(base, "UTC")), cells.Zoned(InRegion(base, "Asia/Tokyo"))));
    CHECK(IsBefore(cells.Zoned(InRegion(base, "Asia/Tokyo")), cells.Zoned(InRegion(base, "Asia/Zokyo"))));
    CHECK(AreEqual(cells.Zoned(InRegion(base, "UTC")), cells.Zoned(InRegion(base, "UTC"))));
}

TEST_CASE("Compare_WhenRegionLengthOverrunsTheField_ClampsItToTheField")
{
    Cells cells;
    const std::string full(32, 'r');
    Common::SqlTimestamp overrun = InRegion(SampleTimestamp(), full);
    overrun.tzRegionLen = 200;

    CHECK(AreEqual(cells.Pod(SqlValueKind::TimestampTz, overrun),
                   cells.Pod(SqlValueKind::TimestampTz, InRegion(SampleTimestamp(), full))));
}

TEST_CASE("Compare_WhenIntervalsDiffer_OrdersThemFieldByFieldFromTheLargest")
{
    Cells cells;

    CHECK(IsBefore(cells.YearsMonths(Common::SqlIntervalYm{1, 11}),
                   cells.YearsMonths(Common::SqlIntervalYm{2, 0})));
    CHECK(IsBefore(cells.YearsMonths(Common::SqlIntervalYm{2, 0}),
                   cells.YearsMonths(Common::SqlIntervalYm{2, 1})));
    CHECK(AreEqual(cells.YearsMonths(Common::SqlIntervalYm{2, 1}),
                   cells.YearsMonths(Common::SqlIntervalYm{2, 1})));

    CHECK(IsBefore(cells.DaysSeconds(Common::SqlIntervalDs{2, 9, 9, 9, 9}),
                   cells.DaysSeconds(SampleDaysSeconds())));
    CHECK(IsBefore(cells.DaysSeconds(Common::SqlIntervalDs{3, 3, 9, 9, 9}),
                   cells.DaysSeconds(SampleDaysSeconds())));
    CHECK(IsBefore(cells.DaysSeconds(Common::SqlIntervalDs{3, 4, 4, 9, 9}),
                   cells.DaysSeconds(SampleDaysSeconds())));
    CHECK(IsBefore(cells.DaysSeconds(Common::SqlIntervalDs{3, 4, 5, 5, 9}),
                   cells.DaysSeconds(SampleDaysSeconds())));
    CHECK(IsBefore(cells.DaysSeconds(Common::SqlIntervalDs{3, 4, 5, 6, 6}),
                   cells.DaysSeconds(SampleDaysSeconds())));
    CHECK(AreEqual(cells.DaysSeconds(SampleDaysSeconds()), cells.DaysSeconds(SampleDaysSeconds())));
}

TEST_CASE("Compare_WhenTextsDiffer_OrdersThemByUnsignedBytesThenLength")
{
    Cells cells;

    CHECK(IsBefore(cells.Text("abc"), cells.Text("abd")));
    CHECK(IsBefore(cells.Text("ab"), cells.Text("abc")));
    CHECK(IsBefore(cells.Text(""), cells.Text("a")));
    CHECK(IsBefore(cells.Text("a"), cells.Text("\xC3\xA9")));
    CHECK(AreEqual(cells.Text("abc"), cells.Text("abc")));
    CHECK(AreEqual(cells.Text(""), cells.Text("")));
    CHECK(IsBefore(cells.Raw(SqlValueKind::Raw, {0x7F}), cells.Raw(SqlValueKind::Raw, {0x80})));
    CHECK(IsBefore(cells.Raw(SqlValueKind::Unsupported, {1}), cells.Raw(SqlValueKind::Unsupported, {2})));
}

TEST_CASE("ToSqlLiteral_WhenValueIsNull_WritesNull")
{
    Cells cells;

    CHECK(SqlValue().ToSqlLiteral() == "NULL");
    CHECK(cells.Null().ToSqlLiteral() == "NULL");
}

TEST_CASE("ToSqlLiteral_WhenTypedBodyIsMalformed_WritesNull")
{
    Cells cells;

    for (const SqlValueKind kind :
         {SqlValueKind::Number, SqlValueKind::BinaryFloat, SqlValueKind::BinaryDouble, SqlValueKind::Date,
          SqlValueKind::Timestamp, SqlValueKind::TimestampTz, SqlValueKind::TimestampLtz,
          SqlValueKind::IntervalYm, SqlValueKind::IntervalDs}) {
        CAPTURE(static_cast<int>(kind));
        CHECK(cells.Raw(kind, {1, 2, 3}).ToSqlLiteral() == "NULL");
    }
}

TEST_CASE("ToSqlLiteral_WhenKindIsUnsupported_WritesNull")
{
    Cells cells;

    CHECK(cells.Raw(SqlValueKind::Unsupported, {'x'}).ToSqlLiteral() == "NULL");
}

TEST_CASE("ToSqlLiteral_WhenValueIsANumber_WritesItsCanonicalDecimal")
{
    Cells cells;

    CHECK(cells.Number(OneThousandTwoHundredThirtyFourPointFiveSixSevenEight()).ToSqlLiteral() ==
          "1234.5678");
}

TEST_CASE("ToSqlLiteral_WhenValueIsABinaryFloat_WritesNineSignificantDigitsAndF")
{
    Cells cells;

    CHECK(cells.Literal(SqlValueKind::BinaryFloat, 1.5F) == "1.5F");
    CHECK(cells.Literal(SqlValueKind::BinaryFloat, 0.1F) == "0.100000001F");
    CHECK(cells.Literal(SqlValueKind::BinaryFloat, 1e20F) == "1.00000002e+20F");
    CHECK(cells.Literal(SqlValueKind::BinaryFloat, std::numeric_limits<float>::quiet_NaN()) ==
          "BINARY_FLOAT_NAN");
    CHECK(cells.Literal(SqlValueKind::BinaryFloat, std::numeric_limits<float>::infinity()) ==
          "BINARY_FLOAT_INFINITY");
    CHECK(cells.Literal(SqlValueKind::BinaryFloat, -std::numeric_limits<float>::infinity()) ==
          "-BINARY_FLOAT_INFINITY");
}

TEST_CASE("ToSqlLiteral_WhenValueIsABinaryDouble_WritesSeventeenSignificantDigitsAndD")
{
    Cells cells;

    CHECK(cells.Literal(SqlValueKind::BinaryDouble, 2.5) == "2.5D");
    CHECK(cells.Literal(SqlValueKind::BinaryDouble, 0.1) == "0.10000000000000001D");
    CHECK(cells.Literal(SqlValueKind::BinaryDouble, 1e-7) == "9.9999999999999995e-08D");
    CHECK(cells.Literal(SqlValueKind::BinaryDouble, std::numeric_limits<double>::quiet_NaN()) ==
          "BINARY_DOUBLE_NAN");
    CHECK(cells.Literal(SqlValueKind::BinaryDouble, std::numeric_limits<double>::infinity()) ==
          "BINARY_DOUBLE_INFINITY");
    CHECK(cells.Literal(SqlValueKind::BinaryDouble, -std::numeric_limits<double>::infinity()) ==
          "-BINARY_DOUBLE_INFINITY");
}

TEST_CASE("ToSqlLiteral_WhenValueIsADate_WritesToDateWithItsFormatModel")
{
    Cells cells;
    Common::SqlDate early = SampleDate();
    early.year = 987;
    early.month = 1;
    early.hour = 0;

    CHECK(cells.Pod(SqlValueKind::Date, SampleDate()).ToSqlLiteral() ==
          "TO_DATE('2024-03-05 14:07:09','YYYY-MM-DD HH24:MI:SS')");
    CHECK(cells.Pod(SqlValueKind::Date, early).ToSqlLiteral() ==
          "TO_DATE('0987-01-05 00:07:09','YYYY-MM-DD HH24:MI:SS')");
}

TEST_CASE("ToSqlLiteral_WhenDateYearIsBeforeChrist_PadsTheSignedYearToFourCharacters")
{
    Cells cells;
    Common::SqlDate date = SampleDate();
    date.year = -44;

    CHECK(cells.Pod(SqlValueKind::Date, date).ToSqlLiteral() ==
          "TO_DATE('-044-03-05 14:07:09','YYYY-MM-DD HH24:MI:SS')");
}

TEST_CASE("ToSqlLiteral_WhenAnsiIsAskedForAMidnightDate_WritesAnAnsiDateLiteral")
{
    Cells cells;
    const Common::SqlDate midnight{2024, 3, 5, 0, 0, 0};

    CHECK(cells.Pod(SqlValueKind::Date, midnight).ToSqlLiteral(Common::evlAnsiTemporal) ==
          "DATE '2024-03-05'");
    CHECK(cells.Pod(SqlValueKind::Date, midnight).ToSqlLiteral() ==
          "TO_DATE('2024-03-05 00:00:00','YYYY-MM-DD HH24:MI:SS')");
}

TEST_CASE("ToSqlLiteral_WhenAnsiIsAskedForADateWithATime_KeepsTheFormatModel")
{
    Cells cells;

    for (const Common::SqlDate& date :
         {Common::SqlDate{2024, 3, 5, 1, 0, 0}, Common::SqlDate{2024, 3, 5, 0, 1, 0},
          Common::SqlDate{2024, 3, 5, 0, 0, 1}}) {
        CHECK(
            cells.Pod(SqlValueKind::Date, date).ToSqlLiteral(Common::evlAnsiTemporal).rfind("TO_DATE(", 0) ==
            0);
    }
}

TEST_CASE("ToSqlLiteral_WhenValueIsATimestamp_WritesNineFractionDigits")
{
    Cells cells;
    Common::SqlTimestamp small = SampleTimestamp();
    small.fsec = 7;

    CHECK(cells.Pod(SqlValueKind::Timestamp, SampleTimestamp()).ToSqlLiteral() ==
          "TO_TIMESTAMP('2024-03-05 14:07:09.123456789','YYYY-MM-DD HH24:MI:SS.FF')");
    CHECK(cells.Pod(SqlValueKind::Timestamp, small).ToSqlLiteral() ==
          "TO_TIMESTAMP('2024-03-05 14:07:09.000000007','YYYY-MM-DD HH24:MI:SS.FF')");
    CHECK(cells.Pod(SqlValueKind::Timestamp, SampleTimestamp()).ToSqlLiteral(Common::evlAnsiTemporal) ==
          "TIMESTAMP '2024-03-05 14:07:09.123456789'");
}

TEST_CASE("ToSqlLiteral_WhenTimestampHasAnOffset_WritesTheSignOnceBeforeTheMagnitudes")
{
    Cells cells;
    Common::SqlTimestamp west = SampleTimestamp();
    west.tzHour = -5;
    west.tzMinute = -30;

    CHECK(cells.Pod(SqlValueKind::TimestampTz, SampleTimestamp()).ToSqlLiteral() ==
          "TO_TIMESTAMP_TZ('2024-03-05 14:07:09.123456789 +05:30','YYYY-MM-DD HH24:MI:SS.FF TZH:TZM')");
    CHECK(cells.Pod(SqlValueKind::TimestampTz, west).ToSqlLiteral() ==
          "TO_TIMESTAMP_TZ('2024-03-05 14:07:09.123456789 -05:30','YYYY-MM-DD HH24:MI:SS.FF TZH:TZM')");
    CHECK(cells.Pod(SqlValueKind::TimestampLtz, SampleTimestamp()).ToSqlLiteral(Common::evlAnsiTemporal) ==
          "TO_TIMESTAMP_TZ('2024-03-05 14:07:09.123456789 +05:30','YYYY-MM-DD HH24:MI:SS.FF TZH:TZM')");
}

TEST_CASE("ToSqlLiteral_WhenOffsetIsUnderAnHourWest_WritesAMinusBeforeTheZeroHour")
{
    Cells cells;
    Common::SqlTimestamp west = SampleTimestamp();
    west.tzHour = 0;
    west.tzMinute = -30;

    CHECK(cells.Pod(SqlValueKind::TimestampTz, west).ToSqlLiteral() ==
          "TO_TIMESTAMP_TZ('2024-03-05 14:07:09.123456789 -00:30','YYYY-MM-DD HH24:MI:SS.FF TZH:TZM')");
}

TEST_CASE("ToSqlLiteral_WhenTimestampHasARegion_WritesTheRegionName")
{
    Cells cells;

    CHECK(cells.Pod(SqlValueKind::TimestampTz, InRegion(SampleTimestamp(), "Europe/Paris")).ToSqlLiteral() ==
          "TO_TIMESTAMP_TZ('2024-03-05 14:07:09.123456789 Europe/Paris','YYYY-MM-DD HH24:MI:SS.FF TZR')");
}

TEST_CASE("ToSqlLiteral_WhenRegionIsFlaggedButEmptyOrPresentButUnflagged_WritesTheOffset")
{
    Cells cells;
    Common::SqlTimestamp flaggedEmpty = SampleTimestamp();
    flaggedEmpty.tzFlags = Common::etfRegion;
    Common::SqlTimestamp unflagged = InRegion(SampleTimestamp(), "Europe/Paris");
    unflagged.tzFlags = Common::etfNone;

    for (const Common::SqlTimestamp& timestamp : {flaggedEmpty, unflagged}) {
        CHECK(cells.Pod(SqlValueKind::TimestampTz, timestamp).ToSqlLiteral() ==
              "TO_TIMESTAMP_TZ('2024-03-05 14:07:09.123456789 +05:30','YYYY-MM-DD HH24:MI:SS.FF TZH:TZM')");
    }
}

TEST_CASE("ToSqlLiteral_WhenRegionLengthOverrunsTheField_WritesTheWholeFieldOnly")
{
    Cells cells;
    const std::string full(32, 'r');
    Common::SqlTimestamp overrun = InRegion(SampleTimestamp(), full);
    overrun.tzRegionLen = 200;

    CHECK(cells.Pod(SqlValueKind::TimestampTz, overrun).ToSqlLiteral() ==
          "TO_TIMESTAMP_TZ('2024-03-05 14:07:09.123456789 " + full + "','YYYY-MM-DD HH24:MI:SS.FF TZR')");
}

TEST_CASE("ToSqlLiteral_WhenValueIsAYearToMonthInterval_WritesOneLeadingSign")
{
    Cells cells;

    CHECK(cells.Literal(SqlValueKind::IntervalYm, Common::SqlIntervalYm{1, 2}) ==
          "INTERVAL '1-2' YEAR(9) TO MONTH");
    CHECK(cells.Literal(SqlValueKind::IntervalYm, Common::SqlIntervalYm{-1, -2}) ==
          "INTERVAL '-1-2' YEAR(9) TO MONTH");
    CHECK(cells.Literal(SqlValueKind::IntervalYm, Common::SqlIntervalYm{0, -2}) ==
          "INTERVAL '-0-2' YEAR(9) TO MONTH");
}

TEST_CASE("ToSqlLiteral_WhenValueIsADayToSecondInterval_WritesOneLeadingSignAndNineFractionDigits")
{
    Cells cells;

    CHECK(cells.Literal(SqlValueKind::IntervalDs, SampleDaysSeconds()) ==
          "INTERVAL '3 4:5:6.000000007' DAY(9) TO SECOND(9)");
    CHECK(cells.Literal(SqlValueKind::IntervalDs, Common::SqlIntervalDs{-3, -4, -5, -6, -7}) ==
          "INTERVAL '-3 4:5:6.000000007' DAY(9) TO SECOND(9)");
    CHECK(cells.Literal(SqlValueKind::IntervalDs, Common::SqlIntervalDs{0, -1, 0, 0, 0}) ==
          "INTERVAL '-0 1:0:0.000000000' DAY(9) TO SECOND(9)");
    CHECK(cells.Literal(SqlValueKind::IntervalDs, Common::SqlIntervalDs{0, 0, -1, 0, 0}) ==
          "INTERVAL '-0 0:1:0.000000000' DAY(9) TO SECOND(9)");
    CHECK(cells.Literal(SqlValueKind::IntervalDs, Common::SqlIntervalDs{0, 0, 0, -1, 0}) ==
          "INTERVAL '-0 0:0:1.000000000' DAY(9) TO SECOND(9)");
    CHECK(cells.Literal(SqlValueKind::IntervalDs, Common::SqlIntervalDs{0, 0, 0, 0, -1}) ==
          "INTERVAL '-0 0:0:0.000000001' DAY(9) TO SECOND(9)");
}

TEST_CASE("ToSqlLiteral_WhenValueIsText_QuotesItAndDoublesItsQuotes")
{
    Cells cells;

    CHECK(cells.Text("abc").ToSqlLiteral() == "'abc'");
    CHECK(cells.Text("it's").ToSqlLiteral() == "'it''s'");
    CHECK(cells.Text("").ToSqlLiteral() == "''");
}

TEST_CASE("ToSqlLiteral_WhenValueIsRaw_WritesHexToRawInUppercase")
{
    Cells cells;

    CHECK(cells.Raw(SqlValueKind::Raw, {0x00, 0xFF, 0x7A}).ToSqlLiteral() == "HEXTORAW('00FF7A')");
    CHECK(cells.Raw(SqlValueKind::Raw, {}).ToSqlLiteral() == "HEXTORAW('')");
}
