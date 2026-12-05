#include "OpenGrid/XlsxCellMap.h"
#include "SqlValues/SqlArena.h"
#include "SqlValues/SqlNumber.h"
#include "SqlValues/SqlValue.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <limits>
#include <string>
#include <vector>

namespace {

using Bytes = std::vector<unsigned char>;
using OG2::MapSqlValueToXlsx;
using OG2::XlsxCell;
using SqlValues::SqlValue;
using SqlValues::SqlValueKind;

const char* const ExportText = "as exported";

// Holds the payloads of one test; every value maps against ExportText.
class Payloads {
public:
    Payloads() { REQUIRE(m_arena.Reserve(std::size_t{256} << 10U)); }

    XlsxCell Number(const Bytes& oci)
    {
        SqlValues::SqlNumber number;
        REQUIRE(SqlValues::SqlNumber::Decode(oci.data(), static_cast<int>(oci.size()), number));
        return Mapped(SqlValue::StoreNumber(m_arena, number));
    }

    template <typename T> XlsxCell Pod(SqlValueKind kind, const T& value)
    {
        return Mapped(SqlValue::StorePod(m_arena, kind, value));
    }

    // A payload whose body is too short for its kind, so the kind's accessor declines it.
    XlsxCell Malformed(SqlValueKind kind)
    {
        const unsigned char byte = 1;
        return Mapped(SqlValue::Store(m_arena, kind, SqlValues::SqlValueBody{&byte, 1}));
    }

    XlsxCell Text(const std::string& text)
    {
        return Mapped(SqlValue::StoreText(m_arena, text.data(), text.size()));
    }

private:
    XlsxCell Mapped(SqlValues::SqlArena::CellOffset offset)
    {
        REQUIRE(offset != SqlValues::SqlArena::NullOffset);
        return MapSqlValueToXlsx(SqlValue(m_arena.At(offset)), ExportText);
    }

    SqlValues::SqlArena m_arena;
};

// 2024-03-05 14:07:09.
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

SqlValues::SqlTimestamp SampleTimestamp(int fsec)
{
    SqlValues::SqlTimestamp timestamp{};
    static_cast<SqlValues::SqlDate&>(timestamp) = SampleDate();
    timestamp.fsec = fsec;
    return timestamp;
}

// The date and time of a datetime cell, as "Y-M-D h:m:s".
std::string WhenOf(const XlsxCell& cell)
{
    return std::to_string(cell.When.year) + "-" + std::to_string(cell.When.month) + "-" +
           std::to_string(cell.When.day) + " " + std::to_string(cell.When.hour) + ":" +
           std::to_string(cell.When.minute) + ":" + std::to_string(cell.When.sec);
}

bool IsExportText(const XlsxCell& cell)
{
    return OG2::XlsxCellType::String == cell.Type && ExportText == cell.Text && !cell.Cut;
}

std::string Cut(const std::string& text, std::size_t maxChars)
{
    bool cut = false;
    const std::string kept = OG2::Utf8Cut(text, maxChars, cut);
    return kept + (cut ? "|cut" : "|whole");
}

} // namespace

TEST_CASE("Utf8Cut_WhenTextFits_ReturnsItWhole")
{
    CHECK(Cut("abc", 3) == "abc|whole");
    CHECK(Cut("", 0) == "|whole");
}

TEST_CASE("Utf8Cut_WhenTextIsLonger_KeepsTheFirstCharacters")
{
    CHECK(Cut("abcdef", 4) == "abcd|cut");
    CHECK(Cut("abc", 0) == "|cut");
}

TEST_CASE("Utf8Cut_WhenCharactersSpanSeveralBytes_CountsCharactersNotBytes")
{
    const std::string mixed = "a\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80"
                              "b";

    CHECK(Cut(mixed, 4) == "a\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80|cut");
    CHECK(Cut(mixed, 5) == mixed + "|whole");
}

TEST_CASE("Utf8Cut_WhenTheLastCharacterIsIncomplete_StopsInFrontOfIt")
{
    CHECK(Cut("ab\xE2\x82", 10) == "ab|cut");
}

TEST_CASE("SignificantDigits_WhenNumberHasLeadingOrTrailingZeros_CountsFromFirstToLastNonZeroDigit")
{
    CHECK(OG2::SignificantDigits("0") == 0);
    CHECK(OG2::SignificantDigits("") == 0);
    CHECK(OG2::SignificantDigits("12300") == 3);
    CHECK(OG2::SignificantDigits("-0.000123") == 3);
    CHECK(OG2::SignificantDigits("1.05") == 3);
    CHECK(OG2::SignificantDigits("123456789012345") == 15);
}

TEST_CASE("MapSqlValueToXlsx_WhenValueIsNull_ReturnsABlankCell")
{
    const XlsxCell cell = MapSqlValueToXlsx(SqlValue(), ExportText);

    CHECK(OG2::XlsxCellType::Blank == cell.Type);
    CHECK(cell.Text.empty());
}

TEST_CASE("MapSqlValueToXlsx_WhenNumberFitsADouble_ReturnsANumberCell")
{
    Payloads payloads;

    const XlsxCell half = payloads.Number({0xC1, 13, 51});
    const XlsxCell minus = payloads.Number({0x3E, 100, 102});
    const XlsxCell fifteen = payloads.Number({0xC8, 2, 24, 46, 68, 90, 2, 24, 46});

    CHECK(OG2::XlsxCellType::Number == half.Type);
    CHECK(half.Number == doctest::Approx(12.5));
    CHECK(minus.Number == doctest::Approx(-1.0));
    CHECK(OG2::XlsxCellType::Number == fifteen.Type);
    CHECK(fifteen.Number == doctest::Approx(123456789012345.0));
}

TEST_CASE("MapSqlValueToXlsx_WhenNumberHasMoreThanFifteenDigits_WritesItsCanonicalText")
{
    Payloads payloads;

    const XlsxCell cell = payloads.Number({0xC8, 13, 35, 57, 79, 91, 13, 35, 57});

    CHECK(OG2::XlsxCellType::String == cell.Type);
    CHECK(cell.Text == "1234567890123456");
}

TEST_CASE("MapSqlValueToXlsx_WhenBinaryNumberIsFinite_ReturnsANumberCell")
{
    Payloads payloads;

    const XlsxCell single = payloads.Pod(SqlValueKind::BinaryFloat, 1.5F);
    const XlsxCell twice = payloads.Pod(SqlValueKind::BinaryDouble, -2.25);

    CHECK(OG2::XlsxCellType::Number == single.Type);
    CHECK(single.Number == doctest::Approx(1.5));
    CHECK(OG2::XlsxCellType::Number == twice.Type);
    CHECK(twice.Number == doctest::Approx(-2.25));
}

TEST_CASE("MapSqlValueToXlsx_WhenBinaryNumberIsNotFinite_WritesTheJsonSpelling")
{
    Payloads payloads;

    CHECK(payloads.Pod(SqlValueKind::BinaryDouble, std::numeric_limits<double>::quiet_NaN()).Text == "NaN");
    CHECK(payloads.Pod(SqlValueKind::BinaryFloat, std::numeric_limits<float>::quiet_NaN()).Text == "NaN");
    CHECK(payloads.Pod(SqlValueKind::BinaryDouble, std::numeric_limits<double>::infinity()).Text ==
          "Infinity");
    CHECK(payloads.Pod(SqlValueKind::BinaryFloat, -std::numeric_limits<float>::infinity()).Text ==
          "-Infinity");
}

TEST_CASE("MapSqlValueToXlsx_WhenDateIsInExcelsRange_ReturnsAWholeSecondDateTime")
{
    Payloads payloads;

    const XlsxCell cell = payloads.Pod(SqlValueKind::Date, SampleDate());

    CHECK(OG2::XlsxCellType::DateTime == cell.Type);
    CHECK(WhenOf(cell) == "2024-3-5 14:7:9.000000");
    CHECK_FALSE(cell.Millis);
}

TEST_CASE("MapSqlValueToXlsx_WhenYearIsOutsideExcelsRange_WritesTheExportText")
{
    Payloads payloads;
    SqlValues::SqlDate before = SampleDate();
    before.year = 1899;
    SqlValues::SqlTimestamp after = SampleTimestamp(0);
    after.year = 10000;
    SqlValues::SqlDate first = SampleDate();
    first.year = 1900;

    CHECK(IsExportText(payloads.Pod(SqlValueKind::Date, before)));
    CHECK(IsExportText(payloads.Pod(SqlValueKind::Timestamp, after)));
    CHECK(OG2::XlsxCellType::DateTime == payloads.Pod(SqlValueKind::Date, first).Type);
}

TEST_CASE("MapSqlValueToXlsx_WhenTimestampHasWholeMilliseconds_KeepsThemAndAsksForTheMillisecondFormat")
{
    Payloads payloads;

    const XlsxCell cell = payloads.Pod(SqlValueKind::Timestamp, SampleTimestamp(123000000));

    CHECK(OG2::XlsxCellType::DateTime == cell.Type);
    CHECK(WhenOf(cell) == "2024-3-5 14:7:9.123000");
    CHECK(cell.Millis);
}

TEST_CASE("MapSqlValueToXlsx_WhenTimestampHasNoFraction_UsesTheWholeSecondFormat")
{
    Payloads payloads;

    const XlsxCell cell = payloads.Pod(SqlValueKind::Timestamp, SampleTimestamp(0));

    CHECK(OG2::XlsxCellType::DateTime == cell.Type);
    CHECK_FALSE(cell.Millis);
}

TEST_CASE("MapSqlValueToXlsx_WhenTimestampFractionIsFinerThanAMillisecond_WritesTheExportText")
{
    Payloads payloads;

    CHECK(IsExportText(payloads.Pod(SqlValueKind::Timestamp, SampleTimestamp(123456789))));
    CHECK(IsExportText(payloads.Pod(SqlValueKind::Timestamp, SampleTimestamp(-1000000))));
}

TEST_CASE("MapSqlValueToXlsx_WhenKindHasNoWorksheetType_WritesTheExportText")
{
    Payloads payloads;
    const SqlValues::SqlIntervalDs interval{};
    const unsigned char raw = 0xAB;

    CHECK(IsExportText(payloads.Pod(SqlValueKind::TimestampTz, SampleTimestamp(0))));
    CHECK(IsExportText(payloads.Pod(SqlValueKind::TimestampLtz, SampleTimestamp(0))));
    CHECK(IsExportText(payloads.Pod(SqlValueKind::IntervalDs, interval)));
    CHECK(IsExportText(payloads.Pod(SqlValueKind::Raw, raw)));
    CHECK(IsExportText(payloads.Text("payload")));
}

TEST_CASE("MapSqlValueToXlsx_WhenTheKindsAccessorDeclinesThePayload_WritesTheExportText")
{
    Payloads payloads;

    CHECK(IsExportText(payloads.Malformed(SqlValueKind::Number)));
    CHECK(IsExportText(payloads.Malformed(SqlValueKind::BinaryFloat)));
    CHECK(IsExportText(payloads.Malformed(SqlValueKind::BinaryDouble)));
    CHECK(IsExportText(payloads.Malformed(SqlValueKind::Date)));
    CHECK(IsExportText(payloads.Malformed(SqlValueKind::Timestamp)));
}

TEST_CASE("MapSqlValueToXlsx_WhenTextPassesExcelsCellLimit_CutsItAndSaysSo")
{
    SqlValues::SqlArena arena;
    REQUIRE(arena.Reserve(4096));
    const SqlValues::SqlArena::CellOffset offset = SqlValue::StoreText(arena, "x", 1);
    REQUIRE(offset != SqlValues::SqlArena::NullOffset);
    const std::string longText(OG2::kXlsxMaxCellChars + 1, 'x');

    const XlsxCell cell = MapSqlValueToXlsx(SqlValue(arena.At(offset)), longText);

    CHECK(OG2::XlsxCellType::String == cell.Type);
    CHECK(cell.Cut);
    CHECK(cell.Text.size() == OG2::kXlsxMaxCellChars);
}

TEST_CASE("FileBaseName_WhenPathHasDirectoriesAndAnExtension_ReturnsTheNameAlone")
{
    CHECK(OG2::FileBaseName(L"C:\\dir.v2\\report.final.xlsx") == L"report.final");
    CHECK(OG2::FileBaseName(L"a/b/c.xlsx") == L"c");
    CHECK(OG2::FileBaseName(L"dir.d\\name") == L"name");
    CHECK(OG2::FileBaseName(L"plain") == L"plain");
    CHECK(OG2::FileBaseName(L"").empty());
}

TEST_CASE("SanitizeXlsxSheetName_WhenNameHasCharactersExcelRefuses_ReplacesEachWithAnUnderscore")
{
    CHECK(OG2::SanitizeXlsxSheetName("q1/q2[x]:*?\\") == "q1_q2_x_____");
    CHECK(OG2::SanitizeXlsxSheetName("\xC3\xA9t\xC3\xA9/hiver") == "\xC3\xA9t\xC3\xA9_hiver");
}

TEST_CASE("SanitizeXlsxSheetName_WhenNameIsTooLong_KeepsThirtyOneCharacters")
{
    const std::string name = OG2::SanitizeXlsxSheetName(std::string(40, 'n'));

    CHECK(name == std::string(31, 'n'));
}

TEST_CASE("SanitizeXlsxSheetName_WhenNameStartsOrEndsWithApostrophes_StripsThem")
{
    CHECK(OG2::SanitizeXlsxSheetName("''abc'") == "abc");
    CHECK(OG2::SanitizeXlsxSheetName("a'b") == "a'b");
    CHECK(OG2::SanitizeXlsxSheetName("'''").empty());
    CHECK(OG2::SanitizeXlsxSheetName("").empty());
}

TEST_CASE("SanitizeXlsxSheetName_WhenTheCutExposesAnApostrophe_StripsItToo")
{
    CHECK(OG2::SanitizeXlsxSheetName(std::string(30, 'a') + "'b") == std::string(30, 'a'));
}
