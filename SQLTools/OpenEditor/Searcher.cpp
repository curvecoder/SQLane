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

#include "OpenEditor/Searcher.h"

#include "OpenEditor/DelimitersMap.h"
#include "Platform/ExceptionHandling.h"

#include <algorithm>
#include <array>
// The POSIX interface itself: <boost/cregex.hpp> only chooses between the v4 and v5 versions of it.
#include <boost/regex/v5/cregex.hpp>
#include <cstddef>
#include <cwctype>
#include <iterator>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace OpenEditor {

namespace {

// The whole match and its groups; a replacement can use \0 to \9.
using Groups = std::array<boost::regmatch_t, 100>;

// Count, Mark and Replace All stop there rather than run for ever.
constexpr int BatchLimit = 10000000;

struct Span {
    int start = 0;
    int end = 0;
};

int Offset(boost::regoff_t offset)
{
    return static_cast<int>(offset);
}

} // namespace

// A POSIX expression compiled by Boost.Regex, through its wide interface as the application has always used
// it.
//
// One that failed to compile must not be searched with: Boost's regexecW answers "matched" for it without
// writing the groups, so every search would find the whole range it was asked to search.
class SearchPattern {
public:
    SearchPattern(const std::wstring& expression, int flags)
        : m_error(boost::regcompW(&m_regex, expression.c_str(), flags))
    {
    }
    SearchPattern(const SearchPattern&) = delete;
    SearchPattern(SearchPattern&&) = delete;
    SearchPattern& operator=(const SearchPattern&) = delete;
    SearchPattern& operator=(SearchPattern&&) = delete;
    ~SearchPattern() { boost::regfreeW(&m_regex); }

    [[nodiscard]] bool Failed() const { return m_error != 0; }

    // Boost's messages are ASCII.
    [[nodiscard]] std::string Message() const
    {
        std::array<wchar_t, 256> buffer{};
        boost::regerrorW(m_error, &m_regex, buffer.data(), buffer.size());
        std::string message;
        for (const wchar_t ch : buffer) {
            if (ch == 0) {
                break;
            }
            message += static_cast<unsigned int>(ch) < 128U ? static_cast<char>(ch) : '?';
        }
        return message;
    }

    // Searches the range groups.front() of the line; the offsets found count from the start of the line.
    bool Search(const std::wstring& line, Groups& groups, bool notAtLineStart) const
    {
        const int flags = static_cast<int>(boost::REG_STARTEND) |
                          (notAtLineStart ? static_cast<int>(boost::REG_NOTBOL) : 0);
        return boost::regexecW(&m_regex, line.c_str(), groups.size(), groups.data(), flags) == 0;
    }

private:
    boost::regex_tW m_regex{};
    int m_error;
};

namespace {

// The matches of one pattern in the lines of one text.
class LineMatcher {
public:
    LineMatcher(const SearchPattern& pattern, const DelimitersMap& delimiters, bool wholeWords)
        : m_pattern(&pattern), m_delimiters(&delimiters), m_wholeWords(wholeWords)
    {
    }

    // The first match starting at `offset` or after.
    [[nodiscard]] std::optional<Groups> Forward(const std::wstring& line, int offset) const
    {
        const int length = static_cast<int>(line.size());
        if (offset > length) {
            return std::nullopt;
        }
        Groups groups{};
        groups.front().rm_so = offset;
        groups.front().rm_eo = length;
        // "^$" must be able to match an empty line, where the range is empty from the start.
        bool emptyLine = length == 0;
        // The line start is decided by the requested offset, not by the place a whole-word retry starts.
        while ((groups.front().rm_so < length || emptyLine) && m_pattern->Search(line, groups, offset != 0)) {
            emptyLine = false;
            if (m_wholeWords && !IsWholeWord(line, groups.front())) {
                ++groups.front().rm_so;
                groups.front().rm_eo = length;
                continue;
            }
            return groups;
        }
        return std::nullopt;
    }

    // The last match ending at `limit` or before, or an empty match at the line start.
    [[nodiscard]] std::optional<Span> Backward(const std::wstring& line, int limit) const
    {
        const int length = static_cast<int>(line.size());
        Groups groups{};
        groups.front().rm_so = 0;
        groups.front().rm_eo = length;
        bool emptyLine = length == 0;
        std::optional<Span> found;
        while ((groups.front().rm_so < length || emptyLine) && m_pattern->Search(line, groups, false)) {
            emptyLine = false;
            const boost::regmatch_t match = groups.front();
            if (m_wholeWords && !IsWholeWord(line, match)) {
                ++groups.front().rm_so;
                groups.front().rm_eo = length;
                continue;
            }
            if (match.rm_eo > limit && (match.rm_so != 0 || match.rm_eo != 0)) {
                break;
            }
            found = Span{Offset(match.rm_so), Offset(match.rm_eo)};
            groups.front().rm_so = match.rm_so + 1;
            groups.front().rm_eo = length;
        }
        return found;
    }

private:
    [[nodiscard]] bool IsWholeWord(const std::wstring& line, const boost::regmatch_t& match) const
    {
        const auto start = static_cast<std::size_t>(match.rm_so);
        const auto end = static_cast<std::size_t>(match.rm_eo);
        const bool startsWord = start == 0 || IsDelimiter(line.at(start - 1));
        const bool endsWord = end >= line.size() || IsDelimiter(line.at(end));
        return startsWord && endsWord;
    }

    [[nodiscard]] bool IsDelimiter(wchar_t ch) const
    {
        return m_delimiters->Contains(static_cast<unsigned int>(ch));
    }

    const SearchPattern* m_pattern;
    const DelimitersMap* m_delimiters;
    bool m_wholeWords;
};

// Whether the selection of the context is itself a match, the whole-words option aside.
bool IsSelectionMatched(const SearchPattern& pattern, const FindCtx& ctx)
{
    if (ctx.m_line >= ctx.m_storage->LineCount()) {
        return false;
    }
    const std::wstring line = ctx.m_storage->LineText(ctx.m_line);
    Groups groups{};
    groups.front().rm_so = ctx.m_start;
    groups.front().rm_eo = ctx.m_end;
    return static_cast<int>(line.size()) >= ctx.m_end && pattern.Search(line, groups, false);
}

// One Find: the texts in turn, each from the context's position to its end then from its start back to that
// position, unless the search is told not to go round or goes on in the other texts.
class FindRun {
public:
    FindRun(const SearchPattern& pattern, bool wholeWords, FindCtx& ctx)
        : m_pattern(&pattern), m_wholeWords(wholeWords), m_ctx(&ctx), m_left(ctx.m_start), m_right(ctx.m_end)
    {
    }

    // A selection that is a match is not found again: forward an empty match moves to the next line,
    // backward the search ends before the selection. Going round drops the first text of the order when
    // there are others, the context's text coming last again.
    void StepOverSelection(std::vector<SearchTarget*>& order)
    {
        FindCtx& ctx = *m_ctx;
        const bool emptySelection = ctx.m_start == 0 && ctx.m_end == 0;
        if (!ctx.m_backward) {
            if (emptySelection && ++ctx.m_line == ctx.m_storage->LineCount()) {
                ctx.m_line = 0;
                ctx.m_eofPassed = true;
            }
        } else if (!emptySelection) {
            m_right = ctx.m_start;
        } else {
            if (--ctx.m_line < 0) {
                ctx.m_line = ctx.m_storage->LineCount() - 1;
                ctx.m_eofPassed = true;
            }
            m_right = -1;
        }
        if (ctx.m_eofPassed && order.size() > 1) {
            order.erase(order.begin());
        }
    }

    bool SearchIn(SearchTarget& target, int passes)
    {
        const LineMatcher matcher(*m_pattern, target.Delimiters(), m_wholeWords);
        int lineCount = target.LineCount();
        int firstLine = 0;
        for (int pass = 0; pass < passes; ++pass) {
            const bool found = m_ctx->m_backward ? BackwardPass(target, matcher, lineCount, firstLine)
                                                 : ForwardPass(target, matcher, lineCount);
            if (found) {
                return true;
            }
            m_ctx->m_eofPassed = true;
        }
        return false;
    }

private:
    // The second pass ends on the line the first one started from: an earlier match on it comes last.
    bool ForwardPass(SearchTarget& target, const LineMatcher& matcher, int& lineCount)
    {
        for (int line = m_ctx->m_line; line < lineCount; ++line) {
            if (const auto groups = matcher.Forward(target.LineText(line), m_left)) {
                return Found(target, line,
                             Span{Offset(groups->front().rm_so), Offset(groups->front().rm_eo)});
            }
            m_left = 0;
        }
        lineCount = std::min(lineCount, m_ctx->m_line + 1);
        m_ctx->m_line = 0;
        m_left = 0;
        return false;
    }

    // -1 for the line or the limit: from the last line, from the end of the line.
    bool BackwardPass(SearchTarget& target, const LineMatcher& matcher, int lineCount, int& firstLine)
    {
        if (m_ctx->m_line == -1 || m_ctx->m_line > lineCount - 1) {
            m_ctx->m_line = lineCount - 1;
            m_right = -1;
        }
        for (int line = m_ctx->m_line; line >= firstLine; --line) {
            const std::wstring text = target.LineText(line);
            if (m_right == -1) {
                m_right = static_cast<int>(text.size());
            }
            if (const auto span = matcher.Backward(text, m_right)) {
                return Found(target, line, *span);
            }
            m_right = -1;
        }
        firstLine = m_ctx->m_line;
        m_ctx->m_line = -1;
        m_right = -1;
        return false;
    }

    bool Found(SearchTarget& target, int line, Span span)
    {
        m_ctx->m_storage = &target;
        m_ctx->m_line = line;
        m_ctx->m_start = span.start;
        m_ctx->m_end = span.end;
        return true;
    }

    const SearchPattern* m_pattern;
    bool m_wholeWords;
    FindCtx* m_ctx;
    // The column the forward search starts from on its first line, and the one the backward search ends at.
    int m_left;
    int m_right;
};

// The undo group and the notification scope of the text a batch is in. Reaching another text opens its own
// before closing those of the previous one.
class BatchScopes {
public:
    explicit BatchScopes(ESearchBatch mode) : m_mode(mode) {}

    [[nodiscard]] const SearchTarget* Current() const { return m_current; }

    void Enter(SearchTarget& target)
    {
        if (&target == m_current) {
            return;
        }
        if (m_mode == ESearchBatch::Replace) {
            m_undoGroup = target.GroupEdits();
        }
        if (m_mode != ESearchBatch::Count) {
            m_silence = target.SuspendNotifications(m_mode == ESearchBatch::Replace);
        }
        m_current = &target;
    }

private:
    ESearchBatch m_mode;
    const SearchTarget* m_current = nullptr;
    // Declared first, closed last: the notifications come back inside the undo group.
    std::unique_ptr<SearchTarget::Scope> m_undoGroup;
    std::unique_ptr<SearchTarget::Scope> m_silence;
};

// Without this exit, Count and Mark All went round for ever with "search all".
bool IsBackAtFirstText(const FindCtx& ctx, const SearchTarget& first, const SearchTarget* current)
{
    return ctx.m_storage == &first && (ctx.m_eofPassed || (current != nullptr && current != &first));
}

// A plain text is compiled as a basic expression, where only these characters are special.
std::wstring EscapePlainText(const std::wstring& text)
{
    static constexpr std::wstring_view special = L".*\\[]^$";
    std::wstring pattern;
    for (const wchar_t ch : text) {
        if (special.find(ch) != std::wstring_view::npos) {
            pattern += L'\\';
        }
        pattern += ch;
    }
    return pattern;
}

// \0 to \9 stand for the groups of the match; a group that did not take part adds nothing.
std::wstring ExpandGroups(const std::wstring& replacement, const Groups& groups, const std::wstring& line)
{
    std::wstring expanded;
    for (std::size_t index = 0; index < replacement.size(); ++index) {
        const wchar_t ch = replacement.at(index);
        const bool isGroup = ch == L'\\' && index + 1 < replacement.size() &&
                             std::iswdigit(static_cast<std::wint_t>(replacement.at(index + 1))) != 0;
        if (!isGroup) {
            expanded += ch;
            continue;
        }
        const wchar_t digit = replacement.at(++index);
        // A digit outside 0-9 reads as 0, as _wtoi read it.
        const auto group = static_cast<std::size_t>(digit >= L'0' && digit <= L'9' ? digit - L'0' : 0);
        const boost::regmatch_t& match = groups.at(group);
        if (match.rm_so == -1 || match.rm_eo == -1) {
            continue;
        }
        if (match.rm_so > static_cast<boost::regoff_t>(line.size()) ||
            match.rm_eo > static_cast<boost::regoff_t>(line.size())) {
            throw std::runtime_error("Replace error: regular expresion match group failured!");
        }
        expanded.append(line, static_cast<std::size_t>(match.rm_so),
                        static_cast<std::size_t>(match.rm_eo - match.rm_so));
    }
    return expanded;
}

} // namespace

Searcher::Searcher() = default;

Searcher::~Searcher() = default;

void Searcher::Attach(SearchTarget* target)
{
    if (target != nullptr && std::find(m_targets.begin(), m_targets.end(), target) == m_targets.end()) {
        m_targets.push_back(target);
    }
}

void Searcher::Detach(SearchTarget* target)
{
    const auto found = std::find(m_targets.begin(), m_targets.end(), target);
    if (found != m_targets.end()) {
        m_targets.erase(found);
    }
}

bool Searcher::IsTextEmpty() const
{
    return m_text.empty();
}

const std::wstring& Searcher::GetText() const
{
    return m_text;
}

void Searcher::SetText(std::wstring text)
{
    m_text = std::move(text);
    m_pattern.reset();
}

void Searcher::SetOptions(const SearchOptions& options)
{
    m_options = options;
    m_pattern.reset();
}

bool Searcher::IsSearchAll() const
{
    return m_options.searchAll;
}

const SearchPattern& Searcher::Pattern() const
{
    if (m_pattern) {
        return *m_pattern;
    }
    const int flags = (m_options.regExpr ? static_cast<int>(boost::REG_EXTENDED) : 0) |
                      (m_options.matchCase ? 0 : static_cast<int>(boost::REG_ICASE));
    auto pattern =
        std::make_unique<SearchPattern>(m_options.regExpr ? m_text : EscapePlainText(m_text), flags);
    // Not kept, so that every search reports the error again: kept, it would select whole lines, and Replace
    // All would rewrite every line of the text (anomaly n° 32).
    if (pattern->Failed()) {
        throw Platform::AppException("Regular expression error:\n" + pattern->Message());
    }
    m_pattern = std::move(pattern);
    return *m_pattern;
}

// With "search all", the texts from the context's one on (backward: before it), going round; the context's
// text always comes last again, so that it is searched up to the starting point.
std::vector<SearchTarget*> Searcher::SearchOrder(const FindCtx& ctx) const
{
    std::vector<SearchTarget*> order;
    if (m_options.searchAll) {
        const auto current = std::find(m_targets.begin(), m_targets.end(), ctx.m_storage);
        if (!ctx.m_backward) {
            order.insert(order.end(), current, m_targets.end());
            order.insert(order.end(), m_targets.begin(), current);
        } else {
            const auto next = current == m_targets.end() ? current : std::next(current);
            order.insert(order.end(), next, m_targets.end());
            order.insert(order.end(), m_targets.begin(), next);
            std::reverse(order.begin(), order.end());
        }
    }
    order.push_back(ctx.m_storage);
    return order;
}

bool Searcher::Find(FindCtx& ctx) const
{
    ctx.m_eofPassed = false;
    const SearchPattern& pattern = Pattern();

    std::vector<SearchTarget*> order = SearchOrder(ctx);
    FindRun run(pattern, m_options.wholeWords, ctx);
    if (ctx.m_skipFirstNull && IsSelectionMatched(pattern, ctx)) {
        run.StepOverSelection(order);
    }

    const int passes = !ctx.m_thruEof || m_options.searchAll ? 1 : 2;
    return std::any_of(order.begin(), order.end(),
                       [&run, passes](SearchTarget* target) { return run.SearchIn(*target, passes); });
}

bool Searcher::Replace(FindCtx& ctx) const
{
    if (ctx.m_text.find_first_of(L"\n\r") != std::wstring::npos) {
        throw Platform::AppException("Replace error: replace string with <Carriage return> not supporded!");
    }
    if (ctx.m_line >= ctx.m_storage->LineCount()) {
        return false;
    }

    const std::wstring line = ctx.m_storage->LineText(ctx.m_line);
    const LineMatcher matcher(Pattern(), ctx.m_storage->Delimiters(), m_options.wholeWords);
    const auto groups = matcher.Forward(line, ctx.m_start);
    if (!groups || Offset(groups->front().rm_so) != ctx.m_start ||
        Offset(groups->front().rm_eo) != ctx.m_end) {
        return false;
    }

    const std::wstring replacement = m_options.regExpr ? ExpandGroups(ctx.m_text, *groups, line) : ctx.m_text;
    ctx.m_storage->ReplaceInLine(ctx.m_line, ctx.m_start, ctx.m_end, replacement);
    ctx.m_end = ctx.m_start + static_cast<int>(replacement.size());
    return true;
}

// The first pass only finds the first match, an empty match at the very start of the text allowed; each
// later pass acts on the match found, then finds the next. The batch ends when no match is left or when the
// search comes back to its first text.
BatchResult Searcher::DoBatch(SearchTarget& target, const std::wstring& replacement, ESearchBatch mode) const
{
    BatchResult result;
    BatchScopes scopes(mode);
    FindCtx ctx;
    ctx.m_text = replacement;
    ctx.m_storage = &target;
    for (int pass = 0;; ++pass) {
        if (IsBackAtFirstText(ctx, target, scopes.Current())) {
            result.count = pass - 1;
            return result;
        }
        scopes.Enter(*ctx.m_storage);
        if (pass > 0) {
            ApplyToMatch(ctx, mode, target, result);
        }
        if (pass >= BatchLimit) {
            throw std::runtime_error("Infinite cycle or the number of occurences is too much (> 10000000)! "
                                     "You can try to repeat it again.");
        }
        ctx.m_skipFirstNull = pass != 0;
        if (!Find(ctx)) {
            result.count = pass;
            return result;
        }
    }
}

void Searcher::ApplyToMatch(FindCtx& ctx, ESearchBatch mode, const SearchTarget& first,
                            BatchResult& result) const
{
    switch (mode) {
    case ESearchBatch::Replace:
        Replace(ctx);
        if (ctx.m_storage == &first) {
            result.replaced = true;
            result.line = ctx.m_line;
            result.start = ctx.m_start;
            result.end = ctx.m_end;
            result.changedLines.push_back(ctx.m_line);
        }
        ctx.m_start = ctx.m_end;
        break;
    case ESearchBatch::Mark:
        // The next line, not the next match: a line is bookmarked once.
        ctx.m_storage->BookmarkLine(ctx.m_line);
        ctx.m_start = 0;
        ctx.m_end = 0;
        ++ctx.m_line;
        break;
    case ESearchBatch::Count:
        ctx.m_start = ctx.m_end;
        break;
    }
}

} // namespace OpenEditor
