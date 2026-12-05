/*
    Copyright (C) 2002 Aleksey Kochetov

    This program is free software; you can redistribute it and/or
 * modify
    it under the terms of the GNU General Public License as published by
    the Free Software
 * Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program
 * is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied
 * warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public
 * License for more details.

    You should have received a copy of the GNU General Public License
    along
 * with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330,
 * Boston, MA  02111-1307  USA
*/

#pragma once

#include "OpenEditor/DelimitersMap.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace OpenEditor {

// The lines the scanner reads ahead of the one being drawn: the editor's storage, or a test's lines.
class LineSource {
public:
    virtual ~LineSource() = default;

    [[nodiscard]] virtual int LineCount() const = 0;
    [[nodiscard]] virtual std::wstring LineText(int line) const = 0;

protected:
    LineSource() = default;
    LineSource(const LineSource&) = default;
    LineSource(LineSource&&) = default;
    LineSource& operator=(const LineSource&) = default;
    LineSource& operator=(LineSource&&) = default;
};

// The highlighter receives the kind as an int (HighlighterBase::SetMultilineQuotesState): the values are
// part of that contract and of the automated tests' "lexstate" expectation.
enum class QuoteKind : std::uint8_t { Plain = 0, Multiline = 1, Alternative = 2 };

// Whether a line boundary falls inside a quote or a comment, and which one.
//
// Alternative (Oracle q'X ... X') is a kind of its own and not a sentinel quoteId: the highlighter maps
// quoteId positionally onto the language's comment, string and char pairs, and a q-literal's delimiter,
// chosen as the literal opens, has no slot there. See md/Oracle alternative quoting (q-quote).md,
// section 4.5 item 6.
struct QuoteState {
    QuoteKind kind = QuoteKind::Plain;
    // The pair given to AddMultilineQuotes, in the order they were added. A closed quote leaves it as it
    // was: the storage compares whole states to decide how far an edit has to be redrawn.
    int quoteId = 0;
    // Inside the parsing quotes, an XML tag; without parsing quotes, the scanner's own records carry true.
    bool parsing = false;
    // The character that ends the q-literal, for Alternative only.
    wchar_t closer = 0;
};

bool operator==(const QuoteState& left, const QuoteState& right);
bool operator!=(const QuoteState& left, const QuoteState& right);

struct QuotePair {
    std::wstring opening;
    std::wstring closing;
};

// The kinds of quote a character can open, defined with the scanner, which alone reads them.
enum class QuoteOpening : std::uint8_t;

// Tells, for any line of a text, whether it starts inside a comment or a quote opened on an earlier line,
// so that the editor can draw a line without reading the text above it. The states found are kept per
// line, read 100 lines ahead of the request, and invalidated from the first edited line.
class MultilineQuotesScanner {
public:
    // The lines must outlive the scanner.
    explicit MultilineQuotesScanner(const LineSource& lines);

    [[nodiscard]] bool IsCaseSensitive() const;
    void SetCaseSensitive(bool caseSensitive);

    // Also forgets the scanned lines, which depend on the settings. The delimiters are kept.
    void ClearSettings();
    // Quotes then count only between these two, as in an XML tag.
    void SetParsingQuotes(QuotePair quotes);
    // Comments that run to the end of the line when they are the first word of it, like REM.
    void AddStartLineQuotes(std::wstring quote);
    // Comments that run to the end of the line, like --.
    void AddSingleLineQuotes(std::wstring quote);
    void AddMultilineQuotes(QuotePair quotes);
    // A closing quote preceded by the escape does not close, unless the escape is itself escaped.
    void SetEscape(std::wstring escape);
    // Word boundaries for the quotes that begin or end with a letter, and for the q of a q-literal.
    void SetDelimitersMap(DelimitersMap delimiters);
    [[nodiscard]] const DelimitersMap& GetDelimitersMap() const;

    // Oracle alternative quoting: q'X ... X' and nq'X ... X'. See md/Oracle alternative quoting
    // (q-quote).md, section 4.
    //
    // `quote` is the character that both opens an ordinary string and follows the q of a q-literal, the
    // language's StringPairFirst, exactly what KeywordHighlighter::qQuoteChar() derives; 0 disables the
    // construct. A single value rather than a bool and a character, so that the switch and the quote
    // cannot drift apart. A language that does not opt in keeps q as an ordinary letter.
    void SetAlternativeQuotes(wchar_t quote);

    // The lines from this one on have changed.
    void Invalidate(int fromLine);

    // The state at the start of the line, all default when no earlier line leaves a quote open.
    [[nodiscard]] QuoteState StateBefore(int line);

    // The state at the end of the line, given the state at its start.
    [[nodiscard]] QuoteState StateAfter(std::wstring_view line, const QuoteState& before) const;

    // For each position, sorted ascending, whether it is code rather than inside a quote or a comment. A
    // position inside a quote's opening, or past a comment that runs to the end of the line, is not code.
    //
    // One walk of the line answers every position: restarting the scan for each one is O(N*L), and the
    // brace matching asks for every brace of the line; one 435 K-character JSON line, about 20 K braces,
    // froze the idle handler that HighlightBraces runs in.
    [[nodiscard]] std::vector<bool> CodePositions(std::wstring_view line, const QuoteState& before,
                                                  const std::vector<int>& positions) const;

private:
    class LineWalk;

    // The kinds of quote whose first character this is, read for every character scanned: the first 256
    // in a table, the rest by binary search.
    class OpeningMarks {
    public:
        void Clear();
        void Mark(wchar_t ch, QuoteOpening kind);
        [[nodiscard]] std::uint8_t operator[](wchar_t ch) const;

    private:
        std::array<std::uint8_t, 256> m_latin1{};
        std::vector<std::pair<unsigned int, std::uint8_t>> m_others;
    };

    struct AlternativeOpening {
        std::size_t length = 0;
        wchar_t closer = 0;
    };

    void Rescan(int toLine);
    [[nodiscard]] QuoteState RecordedBefore(int line, const QuoteState& otherwise) const;
    void RebuildOpenings();
    void MarkFirst(const std::wstring& quote, QuoteOpening kind);
    [[nodiscard]] bool SameText(std::wstring_view text, std::wstring_view shape) const;
    [[nodiscard]] bool MatchesAt(std::wstring_view line, std::size_t offset, std::wstring_view shape) const;
    [[nodiscard]] bool AnyMatchesAt(std::wstring_view line, std::size_t offset,
                                    const std::vector<std::wstring>& shapes) const;
    [[nodiscard]] AlternativeOpening AlternativeOpeningAt(std::wstring_view line, std::size_t offset) const;

    const LineSource* m_lines;
    DelimitersMap m_delimiters;

    bool m_caseSensitive = false;
    std::vector<std::wstring> m_startLineQuotes;
    std::vector<std::wstring> m_singleLineQuotes;
    std::vector<QuotePair> m_multilineQuotes;
    std::wstring m_escape;
    wchar_t m_alternativeQuote = 0;
    bool m_parsingAlways = true;
    QuotePair m_parsingQuotes;
    OpeningMarks m_openings;

    // The state at the end of each line that ends in another state than it started in; the lines below
    // m_validLines have been scanned.
    std::map<int, QuoteState> m_recorded;
    int m_validLines = 0;
};

} // namespace OpenEditor
