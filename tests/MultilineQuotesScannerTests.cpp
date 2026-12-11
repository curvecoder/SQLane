#include "OpenEditor/DelimitersMap.h"
#include "OpenEditor/MultilineQuotesScanner.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using OpenEditor::DelimitersMap;
using OpenEditor::MultilineQuotesScanner;
using OpenEditor::QuoteKind;
using OpenEditor::QuoteState;

class Lines final : public OpenEditor::LineSource {
public:
    explicit Lines(std::vector<std::wstring> lines) : m_lines(std::move(lines)) {}

    void Replace(int line, std::wstring text)
    {
        m_lines.at(static_cast<std::size_t>(line)) = std::move(text);
    }

    [[nodiscard]] int LineCount() const override { return static_cast<int>(m_lines.size()); }
    [[nodiscard]] std::wstring LineText(int line) const override
    {
        return m_lines.at(static_cast<std::size_t>(line));
    }

private:
    std::vector<std::wstring> m_lines;
};

// "plain", "multiline <quote id>" or "alternative <closer>", followed by " parsing" inside an XML tag.
std::string Describe(const QuoteState& state)
{
    std::string text;
    switch (state.kind) {
    case QuoteKind::Plain:
        text = "plain";
        break;
    case QuoteKind::Multiline:
        text = "multiline " + std::to_string(state.quoteId);
        break;
    case QuoteKind::Alternative:
        text = std::string("alternative ") + static_cast<char>(state.closer);
        break;
    }
    return state.parsing ? text + " parsing" : text;
}

QuoteState Comment()
{
    return QuoteState{QuoteKind::Multiline, 0, false, 0};
}

QuoteState String()
{
    return QuoteState{QuoteKind::Multiline, 1, false, 0};
}

QuoteState QLiteral(wchar_t closer)
{
    return QuoteState{QuoteKind::Alternative, 0, false, closer};
}

std::string Before(MultilineQuotesScanner& scanner, int line)
{
    return Describe(scanner.StateBefore(line));
}

std::string After(const MultilineQuotesScanner& scanner, std::wstring_view line,
                  const QuoteState& state = QuoteState{})
{
    return Describe(scanner.StateAfter(line, state));
}

// One character per position, '1' where the position is code and '0' where it is in a quote or comment.
std::string CodeMap(const MultilineQuotesScanner& scanner, std::wstring_view line,
                    const std::vector<int>& positions, const QuoteState& state = QuoteState{})
{
    std::string map;
    for (const bool code : scanner.CodePositions(line, state, positions)) {
        map += code ? '1' : '0';
    }
    return map;
}

// What KeywordHighlighter::InitStorageScanner sets up for PL/SQL: comment pair first, then string pair, then
// quoted names, q-literals opening with the string quote.
void ConfigurePlSql(MultilineQuotesScanner& scanner)
{
    scanner.ClearSettings();
    scanner.SetCaseSensitive(false);
    scanner.AddStartLineQuotes(L"REM");
    scanner.AddStartLineQuotes(L"PROMPT");
    scanner.AddSingleLineQuotes(L"--");
    scanner.AddMultilineQuotes({L"/*", L"*/"});
    scanner.AddMultilineQuotes({L"'", L"'"});
    scanner.AddMultilineQuotes({L"\"", L"\""});
    scanner.SetDelimitersMap(DelimitersMap(L",;:()[]{}+-*/=<>!|&'\".@%^~"));
    scanner.SetAlternativeQuotes(L'\'');
}

// A C-like language: a string with a backslash escape.
void ConfigureEscaped(MultilineQuotesScanner& scanner)
{
    scanner.ClearSettings();
    scanner.AddMultilineQuotes({L"/*", L"*/"});
    scanner.AddMultilineQuotes({L"\"", L"\""});
    scanner.SetEscape(L"\\");
    scanner.SetDelimitersMap(DelimitersMap(L",;()\"\\/*"));
}

// What XmlHighlighter adds: the quotes count only between < and >.
void ConfigureXml(MultilineQuotesScanner& scanner)
{
    scanner.ClearSettings();
    scanner.AddMultilineQuotes({L"<!--", L"-->"});
    scanner.AddMultilineQuotes({L"\"", L"\""});
    scanner.SetDelimitersMap(DelimitersMap(L"<>=\"!-/"));
    scanner.SetParsingQuotes({L"<", L">"});
}

} // namespace

TEST_CASE("StateAfter_WhenLineHasNoQuote_StaysPlain")
{
    const Lines lines({});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);

    CHECK(After(scanner, L"select a, b from t;") == "plain");
}

TEST_CASE("StateAfter_WhenQuotesOpenAndStayOpen_ReportsTheOpenOne")
{
    const Lines lines({});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);

    CHECK(After(scanner, L"select /* note") == "multiline 0");
    CHECK(After(scanner, L"x := 'abc") == "multiline 1");
    CHECK(After(scanner, L"select \"Mixed") == "multiline 2");
    CHECK(After(scanner, L"x := 'a' || 'b") == "multiline 1");
    CHECK(After(scanner, L"x := '/* not a comment") == "multiline 1");
}

TEST_CASE("StateAfter_WhenStartingInsideAQuote_EndsAtItsCloser")
{
    const Lines lines({});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);

    CHECK(After(scanner, L"still */ code", Comment()) == "plain");
    CHECK(After(scanner, L"still comment ' -- */ x := '", Comment()) == "multiline 1");
    CHECK(After(scanner, L"no closer here", Comment()) == "multiline 0");
    CHECK(After(scanner, L"end of string' /* new", String()) == "multiline 0");
}

TEST_CASE("StateAfter_WhenLineCommentComesFirst_IgnoresTheRest")
{
    const Lines lines({});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);

    CHECK(After(scanner, L"x := 1; -- it's /* not") == "plain");
    CHECK(After(scanner, L"x := 'a -- b") == "multiline 1");
}

TEST_CASE("StateAfter_WhenStartLineCommentIsAWordAtLineStart_IgnoresTheRest")
{
    const Lines lines({});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);

    CHECK(After(scanner, L"  rem it's") == "plain");
    CHECK(After(scanner, L"Prompt don't") == "plain");
    CHECK(After(scanner, L"x rem it's") == "multiline 1");
    CHECK(After(scanner, L"remark it's") == "multiline 1");
    CHECK(After(scanner, L"rem") == "plain");
}

TEST_CASE("StateAfter_WhenCaseSensitive_MatchesOnlyTheExactSpelling")
{
    const Lines lines({});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);
    scanner.SetCaseSensitive(true);

    CHECK(scanner.IsCaseSensitive());
    CHECK(After(scanner, L"rem it's") == "multiline 1");
    CHECK(After(scanner, L"REM it's") == "plain");
}

TEST_CASE("StateAfter_WhenQLiteralOpens_CarriesItsCloser")
{
    const Lines lines({});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);

    CHECK(After(scanner, L"x := q'[it's") == "alternative ]");
    CHECK(After(scanner, L"x := Nq'{a") == "alternative }");
    CHECK(After(scanner, L"x := Q'#a") == "alternative #");
    CHECK(After(scanner, L"x := q'[it's]' || 'b") == "multiline 1");
    CHECK(After(scanner, L"x := myq'[a") == "multiline 1");
    CHECK(After(scanner, L"x := q' a") == "multiline 1");
    CHECK(After(scanner, L"x := q'") == "multiline 1");
}

TEST_CASE("StateAfter_WhenInsideQLiteral_EndsOnlyAtCloserAndQuote")
{
    const Lines lines({});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);

    CHECK(After(scanner, L"it's -- /* ] x", QLiteral(L']')) == "alternative ]");
    CHECK(After(scanner, L"done]' x := 'a", QLiteral(L']')) == "multiline 1");
    CHECK(After(scanner, L"done]'", QLiteral(L']')) == "plain");
}

TEST_CASE("StateAfter_WhenAlternativeQuotesAreOff_ReadsQAsALetter")
{
    const Lines lines({});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);
    scanner.SetAlternativeQuotes(0);

    CHECK(After(scanner, L"x := q'[a") == "multiline 1");
}

TEST_CASE("StateAfter_WhenCloserIsEscaped_StaysInTheString")
{
    const Lines lines({});
    MultilineQuotesScanner scanner(lines);
    ConfigureEscaped(scanner);

    CHECK(After(scanner, L"x = \"a\\\" b") == "multiline 1");
    CHECK(After(scanner, L"x = \"a\\\\\" b") == "plain");
    CHECK(After(scanner, L"\" b", String()) == "plain");
}

TEST_CASE("StateAfter_WhenParsingQuotesAreSet_CountsQuotesOnlyInsideATag")
{
    const Lines lines({});
    MultilineQuotesScanner scanner(lines);
    ConfigureXml(scanner);

    CHECK(After(scanner, L"text \"x") == "plain");
    CHECK(After(scanner, L"text <a b=\"v") == "multiline 1 parsing");
    CHECK(After(scanner, L"<a b=\"v\"> \"x") == "plain");
    CHECK(After(scanner, L"<!-- x") == "multiline 0 parsing");
    CHECK(After(scanner, L"x -->", QuoteState{QuoteKind::Multiline, 0, true, 0}) == "plain parsing");
}

TEST_CASE("CodePositions_WhenGivenPositions_TellsWhichPositionsAreCode")
{
    const Lines lines({});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);

    //                          0123456789012345678
    CHECK(CodeMap(scanner, L"a '(' ( /* ( */ (", {3, 6, 11, 16}) == "0101");
    // The first character of an opening quote is still code; the characters it spans are not.
    CHECK(CodeMap(scanner, L"x /* y", {2, 3}) == "10");
    CHECK(CodeMap(scanner, L"( -- (", {0, 5}) == "10");
    CHECK(CodeMap(scanner, L"a */ (", {0, 5}, Comment()) == "01");
    CHECK(CodeMap(scanner, L"(", {0, 7}) == "10");
}

TEST_CASE("StateBefore_WhenEarlierLinesLeaveAQuoteOpen_ReportsTheStateAtLineStart")
{
    const Lines lines({L"a /* b", L"c", L"d */ e", L"f 'g", L"h' i", L"j"});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);

    // A recorded line carries the scan's own "parsing", always on outside XML.
    CHECK(Before(scanner, 0) == "plain");
    CHECK(Before(scanner, 1) == "multiline 0 parsing");
    CHECK(Before(scanner, 2) == "multiline 0 parsing");
    CHECK(Before(scanner, 3) == "plain parsing");
    CHECK(Before(scanner, 4) == "multiline 1 parsing");
    CHECK(Before(scanner, 5) == "plain parsing");
    CHECK(Before(scanner, 50) == "plain parsing");
}

TEST_CASE("StateBefore_WhenQLiteralSpansLines_ReportsItsCloser")
{
    const Lines lines({L"x := q'[a", L"it's", L"]' y"});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);

    CHECK(Before(scanner, 1) == "alternative ] parsing");
    CHECK(Before(scanner, 2) == "alternative ] parsing");
    CHECK(Before(scanner, 3) == "plain parsing");
}

TEST_CASE("StateBefore_WhenALineClosesOneQuoteAndOpensAnother_ReportsTheOneLeftOpen")
{
    // Anomaly 31: line 1 balances to zero, and the scan used to record only unbalanced lines, so line 2
    // inherited the comment of line 0 instead of the string of line 1.
    const Lines lines({L"a /* b", L"*/ x := 'y", L"z", L"w"});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);

    CHECK(Before(scanner, 2) == "multiline 1 parsing");
    CHECK(Before(scanner, 3) == "multiline 1 parsing");
}

TEST_CASE("StateBefore_WhenALineClosesAQLiteralAndOpensAString_ReportsTheString")
{
    const Lines lines({L"x := q'[a", L"]' y := 'b", L"c"});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);

    CHECK(Before(scanner, 2) == "multiline 1 parsing");
}

TEST_CASE("StateBefore_WhenALineClosesAndReopensTheSameQuote_StaysInIt")
{
    const Lines lines({L"a /* b", L"*/ x /* y", L"z"});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);

    CHECK(Before(scanner, 2) == "multiline 0 parsing");
}

TEST_CASE("StateBefore_WhenParsingAlways_ReportsParsingOnlyAfterARecordedLine")
{
    const Lines lines({L"a", L"b /* c", L"d"});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);

    CHECK(Before(scanner, 1) == "plain");
    CHECK(Before(scanner, 2) == "multiline 0 parsing");
}

TEST_CASE("Invalidate_WhenALineChanged_RescansFromThatLine")
{
    Lines lines({L"a /* b", L"c", L"d"});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);
    REQUIRE(Before(scanner, 2) == "multiline 0 parsing");

    lines.Replace(1, L"c */");
    CHECK(Before(scanner, 2) == "multiline 0 parsing");

    scanner.Invalidate(1);
    CHECK(Before(scanner, 2) == "plain parsing");

    lines.Replace(0, L"a");
    scanner.Invalidate(0);
    CHECK(Before(scanner, 1) == "plain");
}

TEST_CASE("ClearSettings_WhenCalled_ForgetsQuotesAndScannedLines")
{
    const Lines lines({L"a /* b", L"c"});
    MultilineQuotesScanner scanner(lines);
    ConfigurePlSql(scanner);
    REQUIRE(Before(scanner, 1) == "multiline 0 parsing");

    scanner.ClearSettings();
    scanner.SetDelimitersMap(DelimitersMap(L" "));

    CHECK(Before(scanner, 1) == "plain");
    CHECK(After(scanner, L"x := 'a") == "plain");
}

TEST_CASE("GetDelimitersMap_WhenSet_ReturnsTheSameDelimiters")
{
    const Lines lines({});
    MultilineQuotesScanner scanner(lines);

    scanner.SetDelimitersMap(DelimitersMap(L",;"));

    CHECK(scanner.GetDelimitersMap().Contains(L';'));
    CHECK_FALSE(scanner.GetDelimitersMap().Contains(L'a'));
}

TEST_CASE("StateAfter_WhenQuoteIsBeyondLatin1_OpensAndClosesIt")
{
    const Lines lines({});
    MultilineQuotesScanner scanner(lines);
    scanner.AddMultilineQuotes({L"\u2018", L"\u2019"});
    scanner.SetDelimitersMap(DelimitersMap(L"\u2018\u2019"));

    CHECK(After(scanner, L"x = \u4e2d \u2018abc") == "multiline 0");
    CHECK(After(scanner, L"abc\u2019 \u4e2d", Comment()) == "plain");
}
