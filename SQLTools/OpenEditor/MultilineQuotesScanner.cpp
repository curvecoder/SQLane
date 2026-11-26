/*
    Copyright (C) 2002 Aleksey Kochetov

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

#include "OpenEditor/MultilineQuotesScanner.h"

#include "Common/AlternativeQuote.h"
#include "OpenEditor/DelimitersMap.h"

#include <algorithm>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cwctype>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace OpenEditor {

// Bits of OpeningMarks.
enum class QuoteOpening : std::uint8_t {
    StartLine = 0x01,
    // A bit of its own rather than Multiline: sharing it would send every q of the text, the ones of
    // UNIQUE or SEQUENCE included, through the search of the multiline quotes (section 4.2).
    Alternative = 0x02,
    SingleLine = 0x04,
    Multiline = 0x08,
    TagOpening = 0x10,
    TagClosing = 0x20,
};

namespace {

// How far beyond the requested line a rescan reads, so that scrolling down does not rescan at each line.
constexpr int ReadAhead = 100;

bool HasMark(std::uint8_t marks, QuoteOpening kind)
{
    return (marks & static_cast<std::uint8_t>(kind)) != 0;
}

unsigned int Code(wchar_t ch)
{
    return static_cast<unsigned int>(ch);
}

wchar_t Lower(wchar_t ch)
{
    return static_cast<wchar_t>(std::towlower(static_cast<std::wint_t>(ch)));
}

wchar_t Upper(wchar_t ch)
{
    return static_cast<wchar_t>(std::towupper(static_cast<std::wint_t>(ch)));
}

// Answers, during one walk of a line, whether each requested position is code. The positions are sorted
// ascending; one that the walk steps over, inside a quote's opening or closing, or never reaches, stays
// "not code".
class PositionProbe {
public:
    explicit PositionProbe(const std::vector<int>& positions)
        : m_positions(&positions), m_isCode(positions.size(), false)
    {
    }

    // The walk is at `index`, which is code or not; every position up to it is answered.
    void Pass(std::size_t index, bool isCode)
    {
        while (m_next < m_positions->size() && IsAtOrBefore((*m_positions)[m_next], index)) {
            if (isCode && static_cast<std::size_t>((*m_positions)[m_next]) == index) {
                m_isCode[m_next] = true;
            }
            ++m_next;
        }
    }

    [[nodiscard]] std::vector<bool> TakeResult() { return std::move(m_isCode); }

private:
    static bool IsAtOrBefore(int position, std::size_t index)
    {
        return position < 0 || static_cast<std::size_t>(position) <= index;
    }

    const std::vector<int>* m_positions;
    std::vector<bool> m_isCode;
    std::size_t m_next = 0;
};

} // namespace

bool operator==(const QuoteState& left, const QuoteState& right)
{
    return left.kind == right.kind && left.quoteId == right.quoteId && left.parsing == right.parsing &&
           left.closer == right.closer;
}

bool operator!=(const QuoteState& left, const QuoteState& right)
{
    return !(left == right);
}

// One pass over one line, from the state at its start. Each character is read in the light of the state
// it finds: in code, a quote may open; in a quote, only its closer counts.
class MultilineQuotesScanner::LineWalk {
public:
    LineWalk(const MultilineQuotesScanner& scanner, std::wstring_view line, const QuoteState& state)
        : m_scanner(&scanner), m_line(line), m_state(state), m_closingChar(ClosingCharOf(scanner, state))
    {
    }

    // Walks the line, or up to a comment that runs to its end. True when the line opens or closes a
    // quote or a tag on balance, which is when the scanner records the state it ends in.
    bool Run(PositionProbe* probe)
    {
        for (m_pos = 0; m_pos < m_line.size(); ++m_pos) {
            // First: the state still describes exactly the characters before m_pos.
            if (probe != nullptr) {
                probe->Pass(m_pos, m_state.kind == QuoteKind::Plain);
            }
            const wchar_t ch = m_line[m_pos];
            const std::uint8_t marks = m_scanner->m_openings[ch];
            if (!InsideTag(marks)) {
                continue;
            }
            if (!Step(marks)) {
                break;
            }
            if (m_atLineStart && std::iswspace(static_cast<std::wint_t>(ch)) == 0) {
                m_atLineStart = false;
            }
            LeaveTag(marks);
        }
        return m_quotesBalance != 0 || m_parsingBalance != 0;
    }

    [[nodiscard]] const QuoteState& State() const { return m_state; }

private:
    // For a q-literal, the closer comes with the state: quoteId is not an index then, and reading the
    // configured pairs with it would fail on the first line that starts inside one (section 4.5 item 1).
    static wchar_t ClosingCharOf(const MultilineQuotesScanner& scanner, const QuoteState& state)
    {
        switch (state.kind) {
        case QuoteKind::Multiline:
            return scanner.m_multilineQuotes.at(static_cast<std::size_t>(state.quoteId)).closing.at(0);
        case QuoteKind::Alternative:
            return state.closer;
        case QuoteKind::Plain:
            break;
        }
        return 0;
    }

    // With parsing quotes, nothing outside them is a quote: only the opening of a tag is looked for.
    bool InsideTag(std::uint8_t marks)
    {
        if (m_scanner->m_parsingAlways || m_state.parsing) {
            return true;
        }
        if (!HasMark(marks, QuoteOpening::TagOpening) ||
            !m_scanner->MatchesAt(m_line, m_pos, m_scanner->m_parsingQuotes.opening)) {
            return false;
        }
        m_state.parsing = true;
        ++m_parsingBalance;
        return true;
    }

    // Only in code: the closing quote of a tag ends it, and with it any quote state.
    void LeaveTag(std::uint8_t marks)
    {
        if (m_scanner->m_parsingAlways || m_state.kind != QuoteKind::Plain ||
            !HasMark(marks, QuoteOpening::TagClosing) ||
            !m_scanner->MatchesAt(m_line, m_pos, m_scanner->m_parsingQuotes.closing)) {
            return;
        }
        m_state = QuoteState{};
        --m_parsingBalance;
    }

    // False when the rest of the line is a comment.
    bool Step(std::uint8_t marks)
    {
        const wchar_t ch = m_line[m_pos];
        switch (m_state.kind) {
        case QuoteKind::Plain:
            return StepInCode(marks);
        case QuoteKind::Alternative:
            StepInAlternative(ch);
            break;
        case QuoteKind::Multiline:
            StepInMultiline(ch);
            break;
        }
        return true;
    }

    bool StepInCode(std::uint8_t marks)
    {
        if (m_atLineStart && HasMark(marks, QuoteOpening::StartLine) &&
            m_scanner->AnyMatchesAt(m_line, m_pos, m_scanner->m_startLineQuotes)) {
            return false;
        }
        if (HasMark(marks, QuoteOpening::SingleLine) &&
            m_scanner->AnyMatchesAt(m_line, m_pos, m_scanner->m_singleLineQuotes)) {
            return false;
        }
        // Before the multiline quotes: a q-literal's closer is chosen as it opens, so it has no pair there.
        if (HasMark(marks, QuoteOpening::Alternative) && OpenAlternative()) {
            return true;
        }
        if (HasMark(marks, QuoteOpening::Multiline)) {
            OpenMultiline();
        }
        return true;
    }

    bool OpenAlternative()
    {
        const AlternativeOpening opening = m_scanner->AlternativeOpeningAt(m_line, m_pos);
        if (opening.length == 0) {
            return false;
        }
        m_state.kind = QuoteKind::Alternative;
        m_state.quoteId = 0;
        m_state.closer = opening.closer;
        m_closingChar = opening.closer;
        // Without it, a line ending inside the literal would not be recorded, and every line below would
        // be read as code (section 4.5 item 3).
        ++m_quotesBalance;
        m_pos += opening.length - 1;
        return true;
    }

    void OpenMultiline()
    {
        const std::vector<QuotePair>& quotes = m_scanner->m_multilineQuotes;
        const auto found = std::find_if(quotes.begin(), quotes.end(), [this](const QuotePair& quote) {
            return m_scanner->MatchesAt(m_line, m_pos, quote.opening);
        });
        if (found == quotes.end()) {
            return;
        }
        m_state.kind = QuoteKind::Multiline;
        m_state.quoteId = static_cast<int>(std::distance(quotes.begin(), found));
        m_closingChar = found->closing.at(0);
        ++m_quotesBalance;
        m_pos += found->opening.size() - 1;
    }

    // A q-literal ends only at its closer followed by the quote: a bare quote, "--" or "/*" are text, and
    // Oracle defines no escape in it (P5).
    void StepInAlternative(wchar_t ch)
    {
        if (ch != m_closingChar || m_pos + 1 >= m_line.size() ||
            m_line[m_pos + 1] != m_scanner->m_alternativeQuote) {
            return;
        }
        m_state.kind = QuoteKind::Plain;
        m_state.closer = 0;
        m_closingChar = 0;
        --m_quotesBalance;
        m_pos += 1;
    }

    void StepInMultiline(wchar_t ch)
    {
        if (ch != m_closingChar) {
            return;
        }
        const std::wstring& closing =
            m_scanner->m_multilineQuotes.at(static_cast<std::size_t>(m_state.quoteId)).closing;
        if (!m_scanner->MatchesAt(m_line, m_pos, closing) || IsEscaped()) {
            return;
        }
        m_state.kind = QuoteKind::Plain;
        --m_quotesBalance;
        m_pos += closing.size() - 1;
    }

    [[nodiscard]] bool IsEscaped() const
    {
        const std::wstring& escape = m_scanner->m_escape;
        const std::size_t size = escape.size();
        if (size == 0 || m_pos < size || m_line.substr(m_pos - size, size) != escape) {
            return false;
        }
        return m_pos < 2 * size || m_line.substr(m_pos - (2 * size), size) != escape;
    }

    const MultilineQuotesScanner* m_scanner;
    std::wstring_view m_line;
    QuoteState m_state;
    wchar_t m_closingChar;
    std::size_t m_pos = 0;
    int m_quotesBalance = 0;
    int m_parsingBalance = 0;
    bool m_atLineStart = true;
};

void MultilineQuotesScanner::OpeningMarks::Clear()
{
    m_latin1.fill(0);
    m_others.clear();
}

void MultilineQuotesScanner::OpeningMarks::Mark(wchar_t ch, QuoteOpening kind)
{
    const auto kinds = static_cast<std::uint8_t>(kind);
    const unsigned int code = Code(ch);
    if (code < m_latin1.size()) {
        m_latin1.at(code) = static_cast<std::uint8_t>(m_latin1.at(code) | kinds);
        return;
    }
    auto found = std::lower_bound(m_others.begin(), m_others.end(), code,
                                  [](const auto& entry, unsigned int value) { return entry.first < value; });
    if (found == m_others.end() || found->first != code) {
        found = m_others.insert(found, {code, std::uint8_t{0}});
    }
    found->second = static_cast<std::uint8_t>(found->second | kinds);
}

std::uint8_t MultilineQuotesScanner::OpeningMarks::operator[](wchar_t ch) const
{
    const unsigned int code = Code(ch);
    if (code < m_latin1.size()) {
        return m_latin1.at(code);
    }
    const auto found =
        std::lower_bound(m_others.begin(), m_others.end(), code,
                         [](const auto& entry, unsigned int value) { return entry.first < value; });
    return found != m_others.end() && found->first == code ? found->second : std::uint8_t{0};
}

MultilineQuotesScanner::MultilineQuotesScanner(const LineSource& lines) : m_lines(&lines) {}

bool MultilineQuotesScanner::IsCaseSensitive() const
{
    return m_caseSensitive;
}

void MultilineQuotesScanner::SetCaseSensitive(bool caseSensitive)
{
    m_caseSensitive = caseSensitive;
    RebuildOpenings();
}

void MultilineQuotesScanner::ClearSettings()
{
    m_recorded.clear();
    m_validLines = 0;

    m_startLineQuotes.clear();
    m_singleLineQuotes.clear();
    m_multilineQuotes.clear();
    m_escape.clear();
    m_alternativeQuote = 0;
    m_parsingAlways = true;
    m_parsingQuotes = QuotePair{};
    RebuildOpenings();
}

void MultilineQuotesScanner::SetParsingQuotes(QuotePair quotes)
{
    m_parsingAlways = false;
    m_parsingQuotes = std::move(quotes);
    RebuildOpenings();
}

void MultilineQuotesScanner::AddStartLineQuotes(std::wstring quote)
{
    m_startLineQuotes.push_back(std::move(quote));
    RebuildOpenings();
}

void MultilineQuotesScanner::AddSingleLineQuotes(std::wstring quote)
{
    m_singleLineQuotes.push_back(std::move(quote));
    RebuildOpenings();
}

void MultilineQuotesScanner::AddMultilineQuotes(QuotePair quotes)
{
    m_multilineQuotes.push_back(std::move(quotes));
    RebuildOpenings();
}

void MultilineQuotesScanner::SetEscape(std::wstring escape)
{
    m_escape = std::move(escape);
}

void MultilineQuotesScanner::SetDelimitersMap(DelimitersMap delimiters)
{
    m_delimiters = std::move(delimiters);
}

const DelimitersMap& MultilineQuotesScanner::GetDelimitersMap() const
{
    return m_delimiters;
}

void MultilineQuotesScanner::SetAlternativeQuotes(wchar_t quote)
{
    m_alternativeQuote = quote;
    RebuildOpenings();
}

void MultilineQuotesScanner::Invalidate(int fromLine)
{
    if (fromLine < m_validLines) {
        m_validLines = std::max(0, fromLine);
    }
}

QuoteState MultilineQuotesScanner::StateBefore(int line)
{
    if (line > m_validLines) {
        Rescan(line > INT_MAX - ReadAhead ? INT_MAX : line + ReadAhead);
    }
    return RecordedBefore(line, QuoteState{});
}

QuoteState MultilineQuotesScanner::StateAfter(std::wstring_view line, const QuoteState& before) const
{
    LineWalk walk(*this, line, before);
    walk.Run(nullptr);
    return walk.State();
}

std::vector<bool> MultilineQuotesScanner::CodePositions(std::wstring_view line, const QuoteState& before,
                                                        const std::vector<int>& positions) const
{
    PositionProbe probe(positions);
    LineWalk walk(*this, line, before);
    walk.Run(&probe);
    return probe.TakeResult();
}

void MultilineQuotesScanner::Rescan(int toLine)
{
    m_recorded.erase(m_recorded.lower_bound(m_validLines), m_recorded.end());

    QuoteState state = RecordedBefore(m_validLines, QuoteState{QuoteKind::Plain, 0, m_parsingAlways, 0});
    const int last = std::min(toLine, m_lines->LineCount());
    for (int line = m_validLines; line < last; ++line) {
        const std::wstring text = m_lines->LineText(line);
        LineWalk walk(*this, text, state);
        if (walk.Run(nullptr)) {
            m_recorded.emplace(line, walk.State());
        }
        state = walk.State();
    }
    m_validLines = last;
}

QuoteState MultilineQuotesScanner::RecordedBefore(int line, const QuoteState& otherwise) const
{
    const auto next = m_recorded.lower_bound(line);
    return next == m_recorded.begin() ? otherwise : std::prev(next)->second;
}

void MultilineQuotesScanner::RebuildOpenings()
{
    m_openings.Clear();

    if (!m_parsingQuotes.opening.empty()) {
        m_openings.Mark(m_parsingQuotes.opening.front(), QuoteOpening::TagOpening);
    }
    if (!m_parsingQuotes.closing.empty()) {
        m_openings.Mark(m_parsingQuotes.closing.front(), QuoteOpening::TagClosing);
    }
    for (const std::wstring& quote : m_startLineQuotes) {
        MarkFirst(quote, QuoteOpening::StartLine);
    }
    for (const std::wstring& quote : m_singleLineQuotes) {
        MarkFirst(quote, QuoteOpening::SingleLine);
    }
    for (const QuotePair& quotes : m_multilineQuotes) {
        MarkFirst(quotes.opening, QuoteOpening::Multiline);
    }
    // Only the letters that can begin the prefix, and only when the language opted in: any other q costs
    // a single lookup (section 4.2).
    if (m_alternativeQuote != 0) {
        for (const wchar_t letter : {L'q', L'Q', L'n', L'N'}) {
            m_openings.Mark(letter, QuoteOpening::Alternative);
        }
    }
}

void MultilineQuotesScanner::MarkFirst(const std::wstring& quote, QuoteOpening kind)
{
    const wchar_t first = quote.at(0);
    if (m_caseSensitive) {
        m_openings.Mark(first, kind);
        return;
    }
    m_openings.Mark(Upper(first), kind);
    m_openings.Mark(Lower(first), kind);
}

bool MultilineQuotesScanner::SameText(std::wstring_view text, std::wstring_view shape) const
{
    if (m_caseSensitive) {
        return text == shape;
    }
    return std::equal(text.begin(), text.end(), shape.begin(), shape.end(),
                      [](wchar_t left, wchar_t right) { return Lower(left) == Lower(right); });
}

// A shape that begins (ends) with a word character must begin (end) a word: "remark" is no REM.
bool MultilineQuotesScanner::MatchesAt(std::wstring_view line, std::size_t offset,
                                       std::wstring_view shape) const
{
    if (shape.empty() || offset > line.size() || line.size() - offset < shape.size() ||
        !SameText(line.substr(offset, shape.size()), shape)) {
        return false;
    }
    if (!m_delimiters[Code(shape.front())] && offset > 0 && !m_delimiters[Code(line[offset - 1])]) {
        return false;
    }
    const std::size_t end = offset + shape.size();
    return m_delimiters[Code(shape.back())] || end >= line.size() || line[end] == 0 ||
           m_delimiters[Code(line[end])];
}

bool MultilineQuotesScanner::AnyMatchesAt(std::wstring_view line, std::size_t offset,
                                          const std::vector<std::wstring>& shapes) const
{
    return std::any_of(shapes.begin(), shapes.end(),
                       [&](const std::wstring& shape) { return MatchesAt(line, offset, shape); });
}

// Unlike CommonHighlighter::openingOfQSeq, which is handed whole words, this runs over a raw line and finds
// the word boundary from the delimiters, as MatchesAt does: "myq'[x]'" stays an identifier followed by a
// string. The letters are matched in either case even in a case-sensitive language, as Oracle does. The
// prefix and its delimiter cannot be split across lines.
MultilineQuotesScanner::AlternativeOpening
MultilineQuotesScanner::AlternativeOpeningAt(std::wstring_view line, std::size_t offset) const
{
    if (m_alternativeQuote == 0) {
        return {};
    }
    std::size_t prefix = 0;
    if (Lower(line[offset]) == L'q') {
        prefix = 1;
    } else if (offset + 1 < line.size() && Lower(line[offset]) == L'n' && Lower(line[offset + 1]) == L'q') {
        prefix = 2;
    }
    if (prefix == 0 || (offset > 0 && !m_delimiters[Code(line[offset - 1])])) {
        return {};
    }
    if (offset + prefix + 1 >= line.size() || line[offset + prefix] != m_alternativeQuote) {
        return {};
    }
    // 0 for a blank or the quote itself: the construct is rejected rather than left open for ever.
    const wchar_t closer = Common::q_closer_for(line[offset + prefix + 1]);
    if (closer == 0) {
        return {};
    }
    return AlternativeOpening{prefix + 2, closer};
}

} // namespace OpenEditor
