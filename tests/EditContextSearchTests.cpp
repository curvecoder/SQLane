// EditContext, OEContext_1.cpp: linking to a storage, line lengths, and the search, whose matches are
// searched in character indexes and reported to the view in screen columns.
#include "OpenEditor/BlockMode.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Searcher.h"
#include "OpenEditor/Square.h"
#include "RecordingEditView.h"
#include "TestEditor.h"

#include <doctest/doctest.h>

#include <stdexcept>
#include <vector>

namespace {

constexpr int wideTabs = 4;

OpenEditor::FindCtx SearchFrom(OpenEditor::Position position)
{
    OpenEditor::FindCtx ctx;
    ctx.m_line = position.line;
    ctx.m_start = position.column;
    ctx.m_end = position.column;
    return ctx;
}

} // namespace

TEST_CASE("Constructor_WhenNoStorageIsSet_StartsAtTheOriginWithNothingSelected")
{
    const RecordingEditView view;

    CHECK(view.GetPosition() == OpenEditor::Position{});
    CHECK(view.IsSelectionEmpty());
    CHECK(view.GetBlockMode() == OpenEditor::EBlockMode::Stream);
    CHECK_FALSE(view.IsAltColumnarMode());
    CHECK(view.IsCurrentLineHighlighted());
}

TEST_CASE("SetStorage_WhenTheStorageIsNull_Throws")
{
    RecordingEditView view;

    CHECK_THROWS_AS(view.SetStorage(nullptr), std::runtime_error);
}

TEST_CASE("SetStorage_WhenTheViewHadMovedAndSelected_StartsAgainAtTheOrigin")
{
    TestEditor editor("select 1\r\nfrom dual");
    REQUIRE(editor.View().MoveTo(OpenEditor::Position{4, 1}));
    editor.View().SetSelection(OpenEditor::Square{OpenEditor::Position{0, 0}, OpenEditor::Position{4, 1}});

    editor.View().SetStorage(&editor.TextStorage());

    CHECK(editor.View().GetPosition() == OpenEditor::Position{});
    CHECK(editor.View().IsSelectionEmpty());
    CHECK(editor.View().GetLineCount() == 2);
}

TEST_CASE("GetLineLength_WhenTheLineHasATab_CountsTheScreenColumns")
{
    TestEditor editor("a\tb");
    editor.FileSettings().SetTabSpacing(wideTabs);

    CHECK(editor.View().GetLineLength(0) == 5);
}

TEST_CASE("GetLineLength_WhenTheLineIsPastTheEnd_ReturnsZero")
{
    TestEditor editor("abc");

    CHECK(editor.View().GetLineLength(1) == 0);
}

TEST_CASE("OnSettingsChanged_WhenTheCursorIsPastTheEndOfItsLine_BringsItBackAndRepaints")
{
    TestEditor editor("abc");
    editor.Global().SetCursorBeyondEOL(true);
    REQUIRE(editor.View().MoveTo(OpenEditor::Position{10, 0}));
    const int repaints = editor.View().RepaintCount();

    editor.Global().SetCursorBeyondEOL(false);

    CHECK(editor.View().GetPosition() == OpenEditor::Position{3, 0});
    CHECK(editor.View().RepaintCount() > repaints);
}

TEST_CASE("Find_WhenTheTextFollowsATab_ReportsTheMatchInScreenColumns")
{
    TestEditor editor("select 1\r\n\tfrom dual");
    editor.FileSettings().SetTabSpacing(wideTabs);
    editor.View().SetSearchText(L"dual");
    OpenEditor::FindCtx ctx = SearchFrom(OpenEditor::Position{});
    const OpenEditor::EditContext* found = nullptr;

    CHECK(editor.View().Find(found, ctx));

    CHECK(found == &editor.View());
    CHECK(ctx.m_line == 1);
    CHECK(ctx.m_start == 9);
    CHECK(ctx.m_end == 13);
}

TEST_CASE("Find_WhenTheSearchStartsInsideATab_StartsFromTheIndexOfTheTab")
{
    TestEditor editor("\tdual dual");
    editor.FileSettings().SetTabSpacing(wideTabs);
    editor.View().SetSearchText(L"dual");
    OpenEditor::FindCtx ctx = SearchFrom(OpenEditor::Position{2, 0});
    const OpenEditor::EditContext* found = nullptr;

    CHECK(editor.View().Find(found, ctx));

    CHECK(ctx.m_start == 4);
    CHECK(ctx.m_end == 8);
}

TEST_CASE("Find_WhenTheTextIsMissing_ReturnsFalseAndLeavesTheContextUnset")
{
    TestEditor editor("select 1 from dual");
    editor.View().SetSearchText(L"where");
    OpenEditor::FindCtx ctx = SearchFrom(OpenEditor::Position{});
    const OpenEditor::EditContext* found = nullptr;

    CHECK_FALSE(editor.View().Find(found, ctx));

    CHECK(found == nullptr);
}

TEST_CASE("Find_WhenTheMatchIsInAnotherText_ReportsTheViewOfThatText")
{
    TestEditor first("select 1");
    TestEditor second("\tfrom dual", first);
    second.FileSettings().SetTabSpacing(wideTabs);
    first.View().SetSearchText(L"dual");
    first.View().SetSearchOption(false, false, false, true);
    OpenEditor::FindCtx ctx = SearchFrom(OpenEditor::Position{});
    const OpenEditor::EditContext* found = nullptr;

    CHECK(first.View().Find(found, ctx));

    CHECK(found == &second.View());
    CHECK(ctx.m_line == 0);
    CHECK(ctx.m_start == 9); // in the columns of the other text, whose tabs are wider
    CHECK(ctx.m_end == 13);
}

TEST_CASE("Replace_WhenTheSelectionIsTheMatch_ReplacesItAndSelectsTheReplacement")
{
    TestEditor editor("\tselect dummy");
    editor.FileSettings().SetTabSpacing(wideTabs);
    editor.View().SetSearchText(L"dummy");
    OpenEditor::FindCtx ctx = SearchFrom(OpenEditor::Position{});
    ctx.m_start = 11;
    ctx.m_end = 16;
    ctx.m_text = L"dual";

    CHECK(editor.View().Replace(ctx));

    CHECK(editor.Line(0) == L"\tselect dual");
    CHECK(ctx.m_start == 11);
    CHECK(ctx.m_end == 15);
    OpenEditor::Square selection;
    editor.View().GetSelection(selection);
    CHECK(selection.start == OpenEditor::Position{11, 0});
    CHECK(selection.end == OpenEditor::Position{15, 0});
    CHECK(editor.View().GetPosition() == OpenEditor::Position{15, 0});
}

TEST_CASE("Replace_WhenTheSelectionIsNotTheMatch_LeavesTheTextAlone")
{
    TestEditor editor("select dummy");
    editor.View().SetSearchText(L"dummy");
    OpenEditor::FindCtx ctx = SearchFrom(OpenEditor::Position{});
    ctx.m_text = L"dual";

    CHECK_FALSE(editor.View().Replace(ctx));

    CHECK(editor.Line(0) == L"select dummy");
    CHECK(editor.View().IsSelectionEmpty());
}

TEST_CASE("SearchBatch_WhenReplacingEveryMatch_RevealsEachChangedLineAndSelectsTheLastReplacement")
{
    TestEditor editor("dummy\r\nselect\r\n\tdummy, dummy");
    editor.FileSettings().SetTabSpacing(wideTabs);
    editor.View().SetSearchText(L"dummy");

    CHECK(editor.View().SearchBatch(L"dual", OpenEditor::ESearchBatch::Replace) == 3);

    CHECK(editor.Line(0) == L"dual");
    CHECK(editor.Line(2) == L"\tdual, dual");
    CHECK(editor.View().RevealedLines() == std::vector<int>{0, 2, 2});
    OpenEditor::Square selection;
    editor.View().GetSelection(selection);
    CHECK(selection.start == OpenEditor::Position{10, 2});
    CHECK(selection.end == OpenEditor::Position{14, 2});
    CHECK(editor.View().GetPosition() == OpenEditor::Position{14, 2});
}

TEST_CASE("SearchBatch_WhenCounting_ChangesNeitherTheTextNorTheSelection")
{
    TestEditor editor("dummy\r\ndummy");
    editor.View().SetSearchText(L"dummy");

    CHECK(editor.View().SearchBatch(L"", OpenEditor::ESearchBatch::Count) == 2);

    CHECK(editor.Line(0) == L"dummy");
    CHECK(editor.View().RevealedLines().empty());
    CHECK(editor.View().IsSelectionEmpty());
}

TEST_CASE("SearchBatch_WhenNothingMatches_ReturnsZeroAndRevealsNothing")
{
    TestEditor editor("select 1");
    editor.View().SetSearchText(L"dummy");

    CHECK(editor.View().SearchBatch(L"dual", OpenEditor::ESearchBatch::Replace) == 0);

    CHECK(editor.View().RevealedLines().empty());
    CHECK(editor.View().IsSelectionEmpty());
}
