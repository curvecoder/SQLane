#include "OpenEditor/DelimitersMap.h"
#include "OpenEditor/Searcher.h"
#include "Platform/ExceptionHandling.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using OpenEditor::DelimitersMap;
using OpenEditor::ESearchBatch;
using OpenEditor::FindCtx;
using OpenEditor::Searcher;
using OpenEditor::SearchOptions;
using OpenEditor::SearchTarget;

std::string Narrow(std::wstring_view text)
{
    std::string narrow;
    for (const wchar_t ch : text) {
        narrow += static_cast<char>(ch);
    }
    return narrow;
}

// What the searcher did to the texts of a test. Each entry ends with the scopes open at that moment, in the
// order they were opened: closing a scope only lowers its flag, since a destructor must not throw.
class Journal {
public:
    [[nodiscard]] const std::vector<std::string>& Entries() const { return m_entries; }

    [[nodiscard]] bool HasOpenScope() const
    {
        return std::any_of(m_scopes.begin(), m_scopes.end(), [](const auto& scope) { return scope.second; });
    }

    void Record(const std::string& event)
    {
        std::string open;
        for (const auto& [name, isOpen] : m_scopes) {
            if (isOpen) {
                open += (open.empty() ? "" : ", ") + name;
            }
        }
        m_entries.push_back(event + " [" + open + "]");
    }

    // The flag the scope lowers when it closes.
    bool& Open(const std::string& name)
    {
        Record(name);
        return m_scopes.emplace_back(name, true).second;
    }

private:
    std::vector<std::string> m_entries;
    // A list, so that the flags stay where the scopes point.
    std::list<std::pair<std::string, bool>> m_scopes;
};

class FlagScope final : public SearchTarget::Scope {
public:
    explicit FlagScope(bool& open) : m_open(&open) {}
    FlagScope(const FlagScope&) = delete;
    FlagScope(FlagScope&&) = delete;
    FlagScope& operator=(const FlagScope&) = delete;
    FlagScope& operator=(FlagScope&&) = delete;
    ~FlagScope() override { *m_open = false; }

private:
    bool* m_open;
};

// A text that records every edit and every scope the searcher opens on it.
class RecordedText final : public SearchTarget {
public:
    RecordedText(std::string name, std::vector<std::wstring> lines, Journal& journal)
        : m_name(std::move(name)), m_lines(std::move(lines)), m_journal(&journal), m_delimiters(L" ,.;()")
    {
    }

    [[nodiscard]] const std::string& Name() const { return m_name; }
    [[nodiscard]] const std::vector<std::wstring>& Lines() const { return m_lines; }

    [[nodiscard]] int LineCount() const override { return static_cast<int>(m_lines.size()); }
    [[nodiscard]] std::wstring LineText(int line) const override
    {
        return m_lines.at(static_cast<std::size_t>(line));
    }
    [[nodiscard]] const DelimitersMap& Delimiters() const override { return m_delimiters; }

    void ReplaceInLine(int line, int from, int to, std::wstring_view text) override
    {
        std::wstring& target = m_lines.at(static_cast<std::size_t>(line));
        target.replace(static_cast<std::size_t>(from), static_cast<std::size_t>(to - from), text);
        m_journal->Record("replace " + m_name + " " + std::to_string(line) + ":" + std::to_string(from) +
                          "-" + std::to_string(to) + " '" + Narrow(text) + "'");
    }

    void BookmarkLine(int line) override
    {
        m_journal->Record("bookmark " + m_name + " " + std::to_string(line));
    }

    [[nodiscard]] std::unique_ptr<Scope> GroupEdits() override
    {
        return std::make_unique<FlagScope>(m_journal->Open("group " + m_name));
    }

    [[nodiscard]] std::unique_ptr<Scope> SuspendNotifications(bool undoable) override
    {
        return std::make_unique<FlagScope>(
            m_journal->Open("suspend " + m_name + (undoable ? " undoable" : " silent")));
    }

private:
    std::string m_name;
    std::vector<std::wstring> m_lines;
    Journal* m_journal;
    DelimitersMap m_delimiters;
};

void Configure(Searcher& searcher, const std::wstring& text, const SearchOptions& options = SearchOptions{})
{
    searcher.SetText(text);
    searcher.SetOptions(options);
}

struct Selection {
    int line = 0;
    int start = 0;
    int end = 0;
};

FindCtx At(RecordedText& text, const Selection& selection)
{
    FindCtx ctx;
    ctx.m_storage = &text;
    ctx.m_line = selection.line;
    ctx.m_start = selection.start;
    ctx.m_end = selection.end;
    return ctx;
}

// "<text>:<line>:<start>-<end>", or "none", followed by " eof" when the search went past the end.
std::string Describe(bool found, const FindCtx& ctx)
{
    std::string text = "none";
    const auto* target = dynamic_cast<const RecordedText*>(ctx.m_storage);
    if (found && target != nullptr) {
        text = target->Name() + ":" + std::to_string(ctx.m_line) + ":" + std::to_string(ctx.m_start) + "-" +
               std::to_string(ctx.m_end);
    }
    return ctx.m_eofPassed ? text + " eof" : text;
}

std::string Find(const Searcher& searcher, FindCtx ctx)
{
    const bool found = searcher.Find(ctx);
    return Describe(found, ctx);
}

std::string FindBackward(const Searcher& searcher, FindCtx ctx)
{
    ctx.m_backward = true;
    const bool found = searcher.Find(ctx);
    return Describe(found, ctx);
}

// The message of the Platform::AppException the search throws, empty when it throws none.
std::string ErrorOf(const Searcher& searcher, FindCtx ctx)
{
    try {
        searcher.Find(ctx);
    } catch (const Platform::AppException& error) {
        return error.what();
    }
    return {};
}

struct Batch {
    int count = 0;
    int line = -1;
    int start = -1;
    int end = -1;
    std::vector<int> changedLines;
};

Batch RunBatch(const Searcher& searcher, RecordedText& text, const std::wstring& replacement,
               ESearchBatch mode)
{
    const OpenEditor::BatchResult result = searcher.DoBatch(text, replacement, mode);
    Batch batch;
    batch.count = result.count;
    if (result.replaced) {
        batch.line = result.line;
        batch.start = result.start;
        batch.end = result.end;
    }
    batch.changedLines = result.changedLines;
    return batch;
}

constexpr auto CountMode = ESearchBatch::Count;
constexpr auto MarkMode = ESearchBatch::Mark;
constexpr auto ReplaceMode = ESearchBatch::Replace;

} // namespace

TEST_CASE("Find_WhenTextIsOnALaterLine_ReturnsItsPosition")
{
    Journal journal;
    RecordedText text("A", {L"alpha", L"beta gamma", L"gamma"}, journal);
    Searcher searcher;
    Configure(searcher, L"gamma");

    CHECK(Find(searcher, At(text, {0, 0, 0})) == "A:1:5-10");
    CHECK(Find(searcher, At(text, {1, 10, 10})) == "A:2:0-5");
}

TEST_CASE("Find_WhenStartingInsideALine_SkipsTheMatchesBeforeTheColumn")
{
    Journal journal;
    RecordedText text("A", {L"ab ab"}, journal);
    Searcher searcher;
    Configure(searcher, L"ab");

    CHECK(Find(searcher, At(text, {0, 1, 1})) == "A:0:3-5");
}

TEST_CASE("Find_WhenNothingIsBelow_WrapsToTheTopAndReportsIt")
{
    Journal journal;
    RecordedText text("A", {L"x", L"y", L"x"}, journal);
    Searcher searcher;
    Configure(searcher, L"x");

    CHECK(Find(searcher, At(text, {2, 1, 1})) == "A:0:0-1 eof");
    CHECK(Find(searcher, At(text, {5, 0, 0})) == "A:0:0-1 eof");

    FindCtx noWrap = At(text, {2, 1, 1});
    noWrap.m_thruEof = false;
    CHECK(Find(searcher, noWrap) == "none eof");
}

TEST_CASE("Find_WhenForwardFromTheStartOfAMatch_FindsThatMatch")
{
    // The callers search on from the end of the selection.
    Journal journal;
    RecordedText text("A", {L"x", L"y"}, journal);
    Searcher searcher;
    Configure(searcher, L"x");

    CHECK(Find(searcher, At(text, {0, 0, 1})) == "A:0:0-1");
    CHECK(Find(searcher, At(text, {0, 1, 1})) == "A:0:0-1 eof");
}

TEST_CASE("Find_WhenMatchCaseIsOff_IgnoresCase")
{
    Journal journal;
    RecordedText text("A", {L"Alpha"}, journal);
    Searcher searcher;

    Configure(searcher, L"ALPHA");
    CHECK(Find(searcher, At(text, {0, 0, 0})) == "A:0:0-5");

    Configure(searcher, L"ALPHA", SearchOptions{false, true, false, false});
    CHECK(Find(searcher, At(text, {0, 0, 0})) == "none eof");
}

TEST_CASE("Find_WhenWholeWordsIsOn_SkipsMatchesInsideWords")
{
    Journal journal;
    RecordedText text("A", {L"cab ab(ab)"}, journal);
    Searcher searcher;

    Configure(searcher, L"ab");
    CHECK(Find(searcher, At(text, {0, 0, 0})) == "A:0:1-3");

    Configure(searcher, L"ab", SearchOptions{true, false, false, false});
    CHECK(Find(searcher, At(text, {0, 0, 0})) == "A:0:4-6");
    CHECK(Find(searcher, At(text, {0, 6, 6})) == "A:0:7-9");
}

TEST_CASE("Find_WhenTextHasRegexCharacters_MatchesThemLiterally")
{
    Journal journal;
    RecordedText text("A", {L"axb*", L"a.b* [x] ^$ a+b (c)"}, journal);
    Searcher searcher;

    Configure(searcher, L"a.b*");
    CHECK(Find(searcher, At(text, {0, 0, 0})) == "A:1:0-4");
    Configure(searcher, L"[x]");
    CHECK(Find(searcher, At(text, {0, 0, 0})) == "A:1:5-8");
    Configure(searcher, L"^$");
    CHECK(Find(searcher, At(text, {0, 0, 0})) == "A:1:9-11");
    Configure(searcher, L"a+b");
    CHECK(Find(searcher, At(text, {0, 0, 0})) == "A:1:12-15");
    Configure(searcher, L"(c)");
    CHECK(Find(searcher, At(text, {0, 0, 0})) == "A:1:16-19");
}

TEST_CASE("Find_WhenRegExprIsOn_UsesExtendedSyntax")
{
    Journal journal;
    RecordedText text("A", {L"xaab", L"start here"}, journal);
    Searcher searcher;

    Configure(searcher, L"a+b", SearchOptions{false, false, true, false});
    CHECK(Find(searcher, At(text, {0, 0, 0})) == "A:0:1-4");

    Configure(searcher, L"^here", SearchOptions{false, false, true, false});
    CHECK(Find(searcher, At(text, {1, 6, 6})) == "none eof");

    Configure(searcher, L"^start", SearchOptions{false, false, true, false});
    CHECK(Find(searcher, At(text, {1, 0, 0})) == "A:1:0-5");
}

TEST_CASE("Find_WhenTheExpressionIsInvalid_ThrowsAtEverySearch")
{
    Journal journal;
    RecordedText text("A", {L"a("}, journal);
    Searcher searcher;
    Configure(searcher, L"a(", SearchOptions{false, false, true, false});

    const std::string message = ErrorOf(searcher, At(text, {0, 0, 0}));
    CHECK(message.rfind("Regular expression error:\n", 0) == 0);
    CHECK(message.size() > 26);
    // Anomaly n° 32: the second search used to find the whole line.
    CHECK(ErrorOf(searcher, At(text, {0, 0, 0})) == message);
}

TEST_CASE("Find_WhenBackward_FindsTheMatchBeforeTheSelection")
{
    Journal journal;
    RecordedText text("A", {L"x a", L"a x a"}, journal);
    Searcher searcher;
    Configure(searcher, L"a");

    CHECK(FindBackward(searcher, At(text, {1, 4, 5})) == "A:1:0-1");
    CHECK(FindBackward(searcher, At(text, {1, 0, 1})) == "A:0:2-3");
    CHECK(FindBackward(searcher, At(text, {1, 3, 3})) == "A:1:0-1");
}

TEST_CASE("Find_WhenBackwardFindsNothingAbove_WrapsToTheBottom")
{
    Journal journal;
    RecordedText text("A", {L"x", L"a", L"y a"}, journal);
    Searcher searcher;
    Configure(searcher, L"a");

    CHECK(FindBackward(searcher, At(text, {0, 0, 0})) == "A:2:2-3 eof");

    FindCtx noWrap = At(text, {0, 0, 0});
    noWrap.m_thruEof = false;
    CHECK(FindBackward(searcher, noWrap) == "none eof");
}

TEST_CASE("Find_WhenSearchingEmptyLines_MovesFromOneToTheNext")
{
    Journal journal;
    RecordedText text("A", {L"a", L"", L"b", L""}, journal);
    Searcher searcher;
    Configure(searcher, L"^$", SearchOptions{false, false, true, false});

    CHECK(Find(searcher, At(text, {0, 0, 0})) == "A:1:0-0");
    CHECK(Find(searcher, At(text, {1, 0, 0})) == "A:3:0-0");
    CHECK(Find(searcher, At(text, {3, 0, 0})) == "A:1:0-0 eof");
    CHECK(FindBackward(searcher, At(text, {3, 0, 0})) == "A:1:0-0");
    CHECK(FindBackward(searcher, At(text, {1, 0, 0})) == "A:3:0-0 eof");
}

TEST_CASE("Find_WhenSearchAllIsOn_LooksInTheOtherTextsInOrder")
{
    Journal journal;
    RecordedText first("A", {L"x", L"y"}, journal);
    RecordedText second("B", {L"y", L"z"}, journal);
    RecordedText third("C", {L"z"}, journal);
    Searcher searcher;
    searcher.Attach(&first);
    searcher.Attach(&second);
    searcher.Attach(&third);
    searcher.Attach(&second);
    Configure(searcher, L"z", SearchOptions{false, false, false, true});

    CHECK(searcher.IsSearchAll());
    CHECK(Find(searcher, At(first, {0, 0, 0})) == "B:1:0-1 eof");
    CHECK(Find(searcher, At(second, {1, 1, 1})) == "C:0:0-1 eof");
    CHECK(FindBackward(searcher, At(first, {0, 0, 0})) == "C:0:0-1 eof");

    Configure(searcher, L"y", SearchOptions{false, false, false, true});
    CHECK(Find(searcher, At(first, {1, 1, 1})) == "B:0:0-1 eof");

    searcher.Detach(&second);
    Configure(searcher, L"z", SearchOptions{false, false, false, true});
    CHECK(Find(searcher, At(first, {0, 0, 0})) == "C:0:0-1 eof");
}

TEST_CASE("Replace_WhenTheSelectionMatches_ReplacesIt")
{
    Journal journal;
    RecordedText text("A", {L"one two one"}, journal);
    Searcher searcher;
    Configure(searcher, L"one");

    FindCtx ctx = At(text, {0, 8, 11});
    ctx.m_text = L"three";
    CHECK(searcher.Replace(ctx));
    CHECK(ctx.m_end == 13);
    CHECK(Narrow(text.Lines().at(0)) == "one two three");

    FindCtx elsewhere = At(text, {0, 1, 4});
    elsewhere.m_text = L"x";
    CHECK_FALSE(searcher.Replace(elsewhere));

    FindCtx pastEnd = At(text, {3, 0, 3});
    pastEnd.m_text = L"x";
    CHECK_FALSE(searcher.Replace(pastEnd));
    CHECK(journal.Entries() == std::vector<std::string>{"replace A 0:8-11 'three' []"});
}

TEST_CASE("Replace_WhenTheReplacementHasALineBreak_Throws")
{
    Journal journal;
    RecordedText text("A", {L"one"}, journal);
    Searcher searcher;
    Configure(searcher, L"one");

    FindCtx ctx = At(text, {0, 0, 3});
    ctx.m_text = L"a\nb";
    CHECK_THROWS_AS(searcher.Replace(ctx), Platform::AppException);
    ctx.m_text = L"a\rb";
    CHECK_THROWS_AS(searcher.Replace(ctx), Platform::AppException);
}

TEST_CASE("Replace_WhenRegExprIsOn_SubstitutesTheGroups")
{
    Journal journal;
    RecordedText text("A", {L"x aab y", L"a"}, journal);
    Searcher searcher;
    Configure(searcher, L"(a+)(b)|(q)", SearchOptions{false, false, true, false});

    FindCtx ctx = At(text, {0, 2, 5});
    ctx.m_text = L"<\\2\\1\\3\\x\\>";
    CHECK(searcher.Replace(ctx));
    CHECK(Narrow(text.Lines().at(0)) == "x <baa\\x\\> y");
    CHECK(ctx.m_end == 10);
}

TEST_CASE("DoBatch_WhenCounting_CountsEveryMatchWithoutEditing")
{
    Journal journal;
    RecordedText text("A", {L"a a", L"b", L"a"}, journal);
    Searcher searcher;
    Configure(searcher, L"a");

    const Batch batch = RunBatch(searcher, text, L"", CountMode);

    CHECK(batch.count == 3);
    CHECK(batch.line == -1);
    CHECK(batch.changedLines.empty());
    CHECK(journal.Entries().empty());
}

TEST_CASE("DoBatch_WhenMarking_BookmarksEachLineOnce")
{
    Journal journal;
    RecordedText text("A", {L"a a", L"b", L"a"}, journal);
    Searcher searcher;
    Configure(searcher, L"a");

    const Batch batch = RunBatch(searcher, text, L"", MarkMode);

    CHECK(batch.count == 2);
    CHECK(journal.Entries() == std::vector<std::string>{"suspend A silent []",
                                                        "bookmark A 0 [suspend A silent]",
                                                        "bookmark A 2 [suspend A silent]"});
    CHECK_FALSE(journal.HasOpenScope());
}

TEST_CASE("DoBatch_WhenReplacing_ReplacesEveryMatchInOneUndoGroup")
{
    Journal journal;
    RecordedText text("A", {L"a a", L"b", L"a"}, journal);
    Searcher searcher;
    Configure(searcher, L"a");

    const Batch batch = RunBatch(searcher, text, L"xy", ReplaceMode);

    CHECK(batch.count == 3);
    CHECK(batch.line == 2);
    CHECK(batch.start == 0);
    CHECK(batch.end == 2);
    CHECK(batch.changedLines == std::vector<int>{0, 0, 2});
    CHECK(text.Lines() == std::vector<std::wstring>{L"xy xy", L"b", L"xy"});
    CHECK(journal.Entries() ==
          std::vector<std::string>{"group A []", "suspend A undoable [group A]",
                                   "replace A 0:0-1 'xy' [group A, suspend A undoable]",
                                   "replace A 0:3-4 'xy' [group A, suspend A undoable]",
                                   "replace A 2:0-1 'xy' [group A, suspend A undoable]"});
    CHECK_FALSE(journal.HasOpenScope());
}

TEST_CASE("DoBatch_WhenReplacingTheSearchedText_DoesNotLoop")
{
    Journal journal;
    RecordedText text("A", {L"a", L"a"}, journal);
    Searcher searcher;
    Configure(searcher, L"a");

    const Batch batch = RunBatch(searcher, text, L"aa", ReplaceMode);

    CHECK(batch.count == 2);
    CHECK(text.Lines() == std::vector<std::wstring>{L"aa", L"aa"});
}

TEST_CASE("DoBatch_WhenSearchAllIsOn_EditsEveryTextButReportsOnlyTheFirst")
{
    Journal journal;
    RecordedText first("A", {L"a"}, journal);
    RecordedText second("B", {L"b a"}, journal);
    Searcher searcher;
    searcher.Attach(&first);
    searcher.Attach(&second);
    Configure(searcher, L"a", SearchOptions{false, false, false, true});

    const Batch batch = RunBatch(searcher, first, L"c", ReplaceMode);

    CHECK(batch.count == 2);
    CHECK(batch.line == 0);
    CHECK(batch.changedLines == std::vector<int>{0});
    CHECK(first.Lines() == std::vector<std::wstring>{L"c"});
    CHECK(second.Lines() == std::vector<std::wstring>{L"b c"});
    // Reaching B, its undo group opens before A's closes, then its notification scope before A's closes.
    CHECK(journal.Entries() == std::vector<std::string>{"group A []", "suspend A undoable [group A]",
                                                        "replace A 0:0-1 'c' [group A, suspend A undoable]",
                                                        "group B [group A, suspend A undoable]",
                                                        "suspend B undoable [suspend A undoable, group B]",
                                                        "replace B 0:2-3 'c' [group B, suspend B undoable]"});
    CHECK_FALSE(journal.HasOpenScope());
}

TEST_CASE("DoBatch_WhenNothingMatches_ReturnsZero")
{
    Journal journal;
    RecordedText text("A", {L"b"}, journal);
    Searcher searcher;
    Configure(searcher, L"a");

    CHECK(RunBatch(searcher, text, L"x", ReplaceMode).count == 0);
    CHECK(RunBatch(searcher, text, L"x", CountMode).count == 0);
}

TEST_CASE("SetText_WhenCalled_IsReadBack")
{
    Searcher searcher;
    CHECK(searcher.IsTextEmpty());

    searcher.SetText(L"abc");

    CHECK_FALSE(searcher.IsTextEmpty());
    CHECK(Narrow(searcher.GetText()) == "abc");
    CHECK_FALSE(searcher.IsSearchAll());
}

TEST_CASE("DoBatch_WhenTheExpressionIsInvalid_ThrowsAndLeavesTheTextAsItWas")
{
    // Anomaly n° 32: the second Replace All used to replace every line whole.
    Journal journal;
    RecordedText text("A", {L"a(", L"xyz"}, journal);
    Searcher searcher;
    Configure(searcher, L"a(", SearchOptions{false, false, true, false});

    CHECK_THROWS_AS(RunBatch(searcher, text, L"c", ReplaceMode), Platform::AppException);
    CHECK_THROWS_AS(RunBatch(searcher, text, L"c", ReplaceMode), Platform::AppException);

    CHECK(text.Lines() == std::vector<std::wstring>{L"a(", L"xyz"});
    CHECK_FALSE(journal.HasOpenScope());
}
