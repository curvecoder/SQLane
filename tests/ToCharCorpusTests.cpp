#include "SqlValues/SqlArena.h"
#include "SqlValues/SqlFormat.h"
#include "SqlValues/SqlNumber.h"
#include "SqlValues/SqlValue.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstring>
#include <fstream>
#include <ios>
#include <istream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

// Replays the TO_CHAR corpus of tests/oracle, written from a live database by Export-ToCharCorpus.ps1:
// for the same value and the same format model, the grid writes the text Oracle writes, except for its
// leading blanks (the sign position and the padding to the width of the model), which the grid drops.

namespace {

using SqlValues::SqlValueKind;
using Row = std::vector<std::string>;

Row SplitFields(std::string_view line)
{
    Row fields;
    std::size_t start = 0;
    std::size_t tab = line.find('\t');
    while (std::string_view::npos != tab) {
        fields.emplace_back(line.substr(start, tab - start));
        start = tab + 1;
        tab = line.find('\t', start);
    }
    fields.emplace_back(line.substr(start));
    return fields;
}

// Tab-separated fields, '#' comment lines skipped. The '\r' of a CRLF line is dropped, since Git checks
// the corpus out with Windows line endings on every system.
std::vector<Row> ReadRows(std::istream& text)
{
    std::vector<Row> rows;
    std::string line;
    while (std::getline(text, line)) {
        if (!line.empty() && '\r' == line.back()) {
            line.pop_back();
        }
        if (!line.empty() && '#' != line.front()) {
            rows.push_back(SplitFields(line));
        }
    }
    return rows;
}

std::vector<Row> ReadCorpus(const std::string& name)
{
    std::ifstream file(std::string(SQLTOOLS_TOCHAR_CORPUS_DIR) + '/' + name, std::ios::binary);
    REQUIRE_MESSAGE(file.is_open(), name);
    std::vector<Row> rows = ReadRows(file);
    REQUIRE_MESSAGE(!rows.empty(), name);
    return rows;
}

// A trailing empty field (the region of a numeric offset) may have been trimmed off the line.
std::string Field(const Row& row, std::size_t index)
{
    return index < row.size() ? row.at(index) : std::string();
}

int IntegerField(const Row& row, std::size_t index)
{
    return std::stoi(Field(row, index));
}

// The columns after "expected", which describe the value in a mismatch report.
std::string ValueColumns(const Row& row, std::size_t first)
{
    std::string text;
    for (std::size_t i = first; i < row.size(); ++i) {
        text += (first == i ? "" : " ") + row.at(i);
    }
    return text;
}

std::string WithoutLeadingBlanks(const std::string& text)
{
    const std::size_t first = text.find_first_not_of(' ');
    return std::string::npos == first ? std::string() : text.substr(first);
}

// The cases where the grid differs from Oracle. Each one is listed, so that a failure names every case
// rather than stopping at the first.
class Mismatches {
public:
    void Compare(const std::string& model, const std::string& value, const std::string& oracle,
                 const std::string& grid)
    {
        ++m_cases;
        if (WithoutLeadingBlanks(oracle) == grid) {
            return;
        }
        ++m_count;
        m_report << '[' << model << "] " << value << ": oracle [" << oracle << "] grid [" << grid << "]\n";
    }

    [[nodiscard]] int Count() const { return m_count; }

    [[nodiscard]] std::string Report() const
    {
        return std::to_string(m_count) + " of " + std::to_string(m_cases) + " cases differ\n" +
               m_report.str();
    }

private:
    int m_cases = 0;
    int m_count = 0;
    std::ostringstream m_report;
};

// One arena for a whole corpus, emptied before each value: ValueTable hands SqlFormat arena cells.
class Renderer {
public:
    Renderer() { REQUIRE(m_arena.Reserve(4096)); }

    std::string Number(const SqlValues::SqlFormat& format, const SqlValues::SqlNumber& number)
    {
        m_arena.Reset();
        return format.Render(
            SqlValues::SqlValue(m_arena.At(SqlValues::SqlValue::StoreNumber(m_arena, number))));
    }

    template <typename T>
    std::string Pod(const SqlValues::SqlFormat& format, SqlValueKind kind, const T& value)
    {
        m_arena.Reset();
        return format.Render(
            SqlValues::SqlValue(m_arena.At(SqlValues::SqlValue::StorePod(m_arena, kind, value))));
    }

private:
    SqlValues::SqlArena m_arena;
};

// The hexadecimal DUMP of a NUMBER: "c2,d,23".
std::vector<unsigned char> DumpBytes(const std::string& dump)
{
    std::vector<unsigned char> bytes;
    std::istringstream text(dump);
    std::string byte;
    while (std::getline(text, byte, ',')) {
        bytes.push_back(static_cast<unsigned char>(std::stoul(byte, nullptr, 16)));
    }
    return bytes;
}

// nls, model, expected, bytes.
std::string RenderedNumberRow(Renderer& renderer, const Row& row)
{
    const std::string nls = Field(row, 0);
    REQUIRE(2 == nls.size());
    const std::vector<unsigned char> bytes = DumpBytes(Field(row, 3));
    SqlValues::SqlNumber number;
    if (!SqlValues::SqlNumber::Decode(bytes.data(), static_cast<int>(bytes.size()), number)) {
        return "<not decoded>";
    }
    SqlValues::SqlFormat format;
    format.SetNumberFormat(Field(row, 1));
    format.SetDecimalChar(nls.front());
    format.SetGroupChar(nls.back());
    return renderer.Number(format, number);
}

// model, expected, Y, M, D, h, m, s.
SqlValues::SqlDate DateOf(const Row& row)
{
    SqlValues::SqlDate date{};
    date.year = static_cast<short>(IntegerField(row, 2));
    date.month = static_cast<unsigned char>(IntegerField(row, 3));
    date.day = static_cast<unsigned char>(IntegerField(row, 4));
    date.hour = static_cast<unsigned char>(IntegerField(row, 5));
    date.minute = static_cast<unsigned char>(IntegerField(row, 6));
    date.second = static_cast<unsigned char>(IntegerField(row, 7));
    return date;
}

// ... then fsec, and tzh, tzm, region for a TIMESTAMP WITH TIME ZONE.
SqlValues::SqlTimestamp TimestampOf(const Row& row)
{
    SqlValues::SqlTimestamp timestamp{};
    static_cast<SqlValues::SqlDate&>(timestamp) = DateOf(row);
    timestamp.fsec = IntegerField(row, 8);
    return timestamp;
}

SqlValues::SqlTimestamp ZonedTimestampOf(const Row& row)
{
    SqlValues::SqlTimestamp timestamp = TimestampOf(row);
    timestamp.tzHour = static_cast<signed char>(IntegerField(row, 9));
    timestamp.tzMinute = static_cast<signed char>(IntegerField(row, 10));
    const std::string region = Field(row, 11);
    REQUIRE(region.size() <= timestamp.tzRegion.size());
    if (!region.empty()) {
        std::memcpy(timestamp.tzRegion.data(), region.data(), region.size());
        timestamp.tzRegionLen = static_cast<unsigned char>(region.size());
        timestamp.tzFlags = SqlValues::etfRegion;
    }
    return timestamp;
}

} // namespace

TEST_CASE("Render_WhenNumberCorpusIsReplayed_WritesWhatToCharWrites")
{
    Renderer renderer;
    Mismatches mismatches;

    for (const Row& row : ReadCorpus("ToCharNumber.tsv")) {
        mismatches.Compare(Field(row, 1), "nls [" + Field(row, 0) + "] bytes " + Field(row, 3), Field(row, 2),
                           RenderedNumberRow(renderer, row));
    }

    CHECK_MESSAGE(0 == mismatches.Count(), mismatches.Report());
}

TEST_CASE("Render_WhenDateCorpusIsReplayed_WritesWhatToCharWrites")
{
    Renderer renderer;
    Mismatches mismatches;

    for (const Row& row : ReadCorpus("ToCharDate.tsv")) {
        SqlValues::SqlFormat format;
        format.SetDateFormat(Field(row, 0));
        mismatches.Compare(Field(row, 0), ValueColumns(row, 2), Field(row, 1),
                           renderer.Pod(format, SqlValueKind::Date, DateOf(row)));
    }

    CHECK_MESSAGE(0 == mismatches.Count(), mismatches.Report());
}

TEST_CASE("Render_WhenTimestampCorpusIsReplayed_WritesWhatToCharWrites")
{
    Renderer renderer;
    Mismatches mismatches;

    for (const Row& row : ReadCorpus("ToCharTimestamp.tsv")) {
        SqlValues::SqlFormat format;
        format.SetTimestampFormat(Field(row, 0));
        mismatches.Compare(Field(row, 0), ValueColumns(row, 2), Field(row, 1),
                           renderer.Pod(format, SqlValueKind::Timestamp, TimestampOf(row)));
    }

    CHECK_MESSAGE(0 == mismatches.Count(), mismatches.Report());
}

TEST_CASE("Render_WhenTimestampTzCorpusIsReplayed_WritesWhatToCharWrites")
{
    Renderer renderer;
    Mismatches mismatches;

    for (const Row& row : ReadCorpus("ToCharTimestampTz.tsv")) {
        SqlValues::SqlFormat format;
        format.SetTimestampTzFormat(Field(row, 0));
        mismatches.Compare(Field(row, 0), ValueColumns(row, 2), Field(row, 1),
                           renderer.Pod(format, SqlValueKind::TimestampTz, ZonedTimestampOf(row)));
    }

    CHECK_MESSAGE(0 == mismatches.Count(), mismatches.Report());
}
