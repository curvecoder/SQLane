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

/***************************************************************************/
/*  Purpose: what one typed grid value becomes in one XLSX worksheet cell   */
/***************************************************************************/

// No precompiled header here, deliberately: this file is compiled both with and without one, so
// it has to stay self-contained.

#include "XlsxCellMap.h"

#include "SqlValues/SqlNumber.h"
#include "SqlValues/SqlValue.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace OG2 {

namespace {

using SqlValues::SqlValue;
using SqlValues::SqlValueKind;

// A double carries 15 decimal digits without a promise being broken. Above it the value goes
// out as its canonical text: showing 123456789012345680000 is worse than showing the digits.
constexpr int kMaxExactDigits = 15;

// lxw_datetime documents 1900 - 9999 and Excel's serial starts at 1900-01-01, while an Oracle
// DATE reaches back to -4712: outside the range the value becomes text and keeps its digits.
constexpr int kMinExcelYear = 1900;
constexpr int kMaxExcelYear = 9999;

// Nanoseconds per millisecond: the granularity of SqlTimestamp::fsec against the granularity
// of an Excel serial, which is a double and so cannot hold the ninth digit Oracle stores.
constexpr int kNanosPerMilli = 1000000;

bool YearFitsExcel(int year)
{
    return year >= kMinExcelYear && year <= kMaxExcelYear;
}

// The bytes of the UTF-8 character `lead` starts.
std::size_t Utf8Width(unsigned char lead)
{
    if (lead >= 0xF0U) {
        return 4;
    }
    if (lead >= 0xE0U) {
        return 3;
    }
    return lead >= 0xC0U ? 2 : 1;
}

XlsxCell TextCell(const std::string& text)
{
    XlsxCell cell;
    cell.Type = XlsxCellType::String;
    cell.Text = Utf8Cut(text, kXlsxMaxCellChars, cell.Cut);
    return cell;
}

XlsxCell NumericCell(double value)
{
    XlsxCell cell;
    cell.Type = XlsxCellType::Number;
    cell.Number = value;
    return cell;
}

XlsxCell DateTimeCell(const SqlValues::SqlDate& date, double seconds, bool millis)
{
    XlsxCell cell;
    cell.Type = XlsxCellType::DateTime;
    cell.When = XlsxDateTime{date.year, date.month, date.day, date.hour, date.minute, seconds};
    cell.Millis = millis;
    return cell;
}

std::optional<XlsxCell> OracleNumberCell(const SqlValues::SqlNumber* number)
{
    if (nullptr == number) {
        return std::nullopt;
    }

    const std::string canonical = number->ToCanonical();
    double value = 0;
    if (SignificantDigits(canonical) <= kMaxExactDigits && number->ToDouble(value) && std::isfinite(value)) {
        return NumericCell(value);
    }
    return TextCell(canonical); // full precision, as text
}

std::optional<double> BinaryValue(const SqlValue& v)
{
    if (SqlValueKind::BinaryFloat == v.Kind()) {
        float single = 0;
        return v.BinaryFloat(single) ? std::optional<double>(single) : std::nullopt;
    }
    double twice = 0;
    return v.BinaryDouble(twice) ? std::optional<double>(twice) : std::nullopt;
}

std::optional<XlsxCell> BinaryCell(const SqlValue& v)
{
    const std::optional<double> value = BinaryValue(v);
    if (!value.has_value()) {
        return std::nullopt;
    }

    // Excel has no NaN and no infinity and the format has no spelling for either, so they go out
    // as the same three words the JSON export uses and read the same in both.
    if (std::isnan(*value)) {
        return TextCell("NaN");
    }
    if (std::isinf(*value)) {
        return TextCell(*value < 0 ? "-Infinity" : "Infinity");
    }
    return NumericCell(*value);
}

std::optional<XlsxCell> DateCell(const SqlValues::SqlDate* date)
{
    if (nullptr == date || !YearFitsExcel(date->year)) {
        return std::nullopt;
    }
    return DateTimeCell(*date, date->second, false); // a DATE carries no fraction
}

std::optional<XlsxCell> TimestampCell(const SqlValues::SqlTimestamp* timestamp)
{
    // Whole milliseconds only: an Excel serial is a double, so a microsecond would be rounded away
    // with nothing in the file to say so. A negative fsec is refused likewise.
    if (nullptr == timestamp || !YearFitsExcel(timestamp->year) || timestamp->fsec < 0 ||
        0 != (timestamp->fsec % kNanosPerMilli)) {
        return std::nullopt;
    }

    const int millis = timestamp->fsec / kNanosPerMilli;
    return DateTimeCell(*timestamp, timestamp->second + (millis / 1000.0), 0 != timestamp->fsec);
}

// The cell a kind with a worksheet type of its own becomes, or nothing for the kinds that go out as
// the export text: Text and Unsupported carry their bytes directly, and so does any kind whose
// accessor declined - the same last resort JsonStreamer::writeValue ends on.
std::optional<XlsxCell> TypedCell(const SqlValue& v)
{
    switch (v.Kind()) {
    case SqlValueKind::Number:
        return OracleNumberCell(v.Number());
    case SqlValueKind::BinaryFloat:
    case SqlValueKind::BinaryDouble:
        return BinaryCell(v);
    case SqlValueKind::Date:
        return DateCell(v.Date());
    case SqlValueKind::Timestamp:
        return TimestampCell(v.Timestamp());
    default:
        // TIMESTAMP WITH (LOCAL) TIME ZONE: an Excel serial carries no zone, so writing the wall
        // clock would drop the offset and quietly change the instant.
        // INTERVAL: a worksheet has no interval type. Excel's "duration" number formats are a way
        // of showing a serial, not a value, and an INTERVAL YEAR TO MONTH has no serial at all.
        // RAW: hex, as every other text exporter writes it, rather than the base64 JSON chose: a
        // sheet is read by a person, and hex is what the grid showed.
        return std::nullopt;
    }
}

// A switch would do as well: what matters is comparing chars, as a UTF-8 continuation byte is
// negative in a plain char and must never be taken for one of these.
bool IllegalInSheetName(char c)
{
    return std::string_view("[]:*?/\\").find(c) != std::string_view::npos;
}

} // namespace

std::string Utf8Cut(const std::string& s, std::size_t maxChars, bool& cut)
{
    // Walk whole characters: cutting a multi-byte one makes the string invalid UTF-8, and a
    // worksheet is XML, which a parser rejects - Excel would refuse the whole file over two bytes.
    // No "it already fits" shortcut: a character count would take the incomplete tail of a value
    // cut at a fetch limit for one character, and only the walk notices it must not be written.
    std::size_t chars = 0;
    std::size_t pos = 0;
    while (pos < s.size() && chars < maxChars) {
        const std::size_t width = Utf8Width(static_cast<unsigned char>(s.at(pos)));
        if (pos + width > s.size()) {
            break; // a truncated tail: stop in front of it rather than emit half of it
        }
        pos += width;
        ++chars;
    }

    cut = pos < s.size();
    return s.substr(0, pos);
}

int SignificantDigits(const std::string& canonicalNumber)
{
    // Precision is the span from the first non-zero digit to the last: the zeros in front of
    // 0.000123 are place, and the zeros behind 12300 are not precision either.
    int first = -1;
    int last = -1;
    int index = 0;
    for (const char c : canonicalNumber) {
        if (c < '0' || c > '9') {
            continue; // a sign or the point; ToCanonical writes no exponent
        }
        if ('0' != c) {
            first = first < 0 ? index : first;
            last = index;
        }
        ++index;
    }
    return first < 0 ? 0 : last - first + 1;
}

XlsxCell MapSqlValueToXlsx(const SqlValue& v, const std::string& exportText)
{
    // A NULL becomes a blank cell, never an empty string: the payload knows the difference and so
    // does Excel, and losing it here would undo the reason the typed path exists.
    if (v.IsNull()) {
        return {};
    }
    if (std::optional<XlsxCell> typed = TypedCell(v)) {
        return *std::move(typed);
    }
    return TextCell(exportText);
}

std::wstring FileBaseName(const std::wstring& path)
{
    // Separators first, so a dot in a directory name is not taken for the one starting the extension.
    const std::size_t slash = path.find_last_of(L"\\/");
    std::wstring name = path.substr(slash == std::wstring::npos ? 0 : slash + 1);

    const std::size_t dot = name.find_last_of(L'.');
    if (dot != std::wstring::npos) {
        name.erase(dot);
    }
    return name;
}

std::string SanitizeXlsxSheetName(const std::string& utf8Candidate)
{
    // Replaced rather than dropped, so "q1/q2" reads as "q1_q2" and not as "q1q2".
    std::string name = utf8Candidate;
    std::replace_if(name.begin(), name.end(), IllegalInSheetName, '_');

    bool cut = false;
    name = Utf8Cut(name, kXlsxMaxSheetNameChars, cut);

    // After the cut, which can expose an apostrophe at the new end; stripping only shortens.
    const std::size_t first = name.find_first_not_of('\'');
    if (std::string::npos == first) {
        return {};
    }
    return name.substr(first, name.find_last_not_of('\'') - first + 1);
}

} // namespace OG2
