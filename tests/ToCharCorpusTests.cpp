#include "Common/SqlArena.h"
#include "Common/SqlFormat.h"
#include "Common/SqlNumber.h"
#include "Common/SqlValue.h"

#include <doctest/doctest.h>

#include <cstddef>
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

    std::string Number(const Common::SqlFormat& format, const Common::SqlNumber& number)
    {
        m_arena.Reset();
        return format.Render(Common::SqlValue(m_arena.At(Common::SqlValue::StoreNumber(m_arena, number))));
    }

private:
    Common::SqlArena m_arena;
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
    Common::SqlNumber number;
    if (!Common::SqlNumber::Decode(bytes.data(), static_cast<int>(bytes.size()), number)) {
        return "<not decoded>";
    }
    Common::SqlFormat format;
    format.SetNumberFormat(Field(row, 1));
    format.SetDecimalChar(nls.front());
    format.SetGroupChar(nls.back());
    return renderer.Number(format, number);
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
