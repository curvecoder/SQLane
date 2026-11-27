// The editor assembled as COEDocument assembles it (settings, storage, language support, a view), built from
// the legacy sources of the sqltools_editor library: a check that the foundation holds before EditContext
// goes strict, file by file.
#include "Common/OEString.h"
#include "ExceptionHandlingStandIn.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/OELanguage.h"
#include "OpenEditor/OELanguageSupport.h"
#include "OpenEditor/OELanguageXmlStreamer.h"
#include "OpenEditor/OESettings.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/Position.h"
#include "RecordingEditView.h"
#include "Win32Api.h"
#include "afxmt.h"

#include <doctest/doctest.h>

#include <cstring>
#include <string>
#include <vector>

namespace {

class Editor {
public:
    explicit Editor(const char* text) : m_settings(Configured(m_manager))
    {
        m_storage.SetSettings(&m_settings);
        m_view.SetStorage(&m_storage);
        m_view.OnSettingsChanged(); // as COEditorView::OnInitialUpdate does
        m_storage.SetText(text, static_cast<unsigned long>(std::strlen(text)));
    }

    // The view unlinks itself from the storage when it is destroyed; it is declared last, so it goes first.
    Editor(const Editor&) = delete;
    Editor& operator=(const Editor&) = delete;
    Editor(Editor&&) = delete;
    Editor& operator=(Editor&&) = delete;
    ~Editor() = default;

    RecordingEditView& View() { return m_view; }

    std::wstring Line(int line) const
    {
        Common::OEStringW text;
        m_view.GetLineW(line, text);
        return {text.data(), text.length()};
    }

    // COEDocument::WaitForParseQuiescent without its deadline: the PL/SQL parse runs on the worker thread of
    // ParseQueue, and each idle tick publishes what the worker has finished.
    bool WaitForParse()
    {
        constexpr int maximumTurns = 1000;
        constexpr DWORD turnTimeout = 5000;
        for (int turn = 0; turn < maximumTurns; ++turn) {
            const OpenEditor::LanguageSupportPtr support = m_storage.GetLanguageSupport();
            if (support->IsParseDone()) {
                return true;
            }
            HANDLE completion = support->GetParseCompletionEvent();
            if (completion != nullptr && WaitForSingleObject(completion, turnTimeout) != WAIT_OBJECT_0) {
                return false;
            }
            if (!support->OnIdle() && !support->IsParseDone()) {
                return false;
            }
        }
        return false;
    }

private:
    // The languages the application ships, and its PL/SQL class of files as
    // SQLTools/Settings/Data/settings.xml defines it.
    static const OpenEditor::SettingsManager& Configured(OpenEditor::SettingsManager& manager)
    {
        OpenEditor::LanguagesCollection languages;
        OpenEditor::LanguageXmlStreamer(SQLTOOLS_LANGUAGES_XML) >> languages;
        OpenEditor::ClassSettings& plsql = manager.CreateClass("PL/SQL");
        plsql.SetLanguage("PL/SQL");
        plsql.SetDelimiters(" \t'\\()[]{}+-*/.,!?;:=><%|@&^");
        plsql.SetTabSpacing(2);
        plsql.SetIndentSpacing(2);
        plsql.SetIndentType(1);
        plsql.SetTabExpand(true);
        plsql.SetNormalizeKeywords(true);
        return manager;
    }

    OpenEditor::SettingsManager m_manager;
    OpenEditor::Settings m_settings;
    OpenEditor::Storage m_storage;
    RecordingEditView m_view;
};

} // namespace

TEST_CASE("SetText_WhenTextHasThreeLines_ShowsEachLineToTheView")
{
    Editor editor("select *\r\nfrom dual\r\nwhere 1 = 1");

    CHECK(editor.View().GetLineCount() == 3);
    CHECK(editor.Line(0) == L"select *");
    CHECK(editor.Line(1) == L"from dual");
    CHECK(editor.Line(2) == L"where 1 = 1");
}

TEST_CASE("GoToDown_WhenCursorIsOnTheFirstLine_MovesToTheSameColumnOfTheNextLine")
{
    Editor editor("select *\r\nfrom dual");
    REQUIRE(editor.View().MoveTo(OpenEditor::Position{3, 0}));

    CHECK(editor.View().GoToDown());

    CHECK(editor.View().GetPosition() == OpenEditor::Position{3, 1});
}

TEST_CASE("GoToEnd_WhenCursorIsAtTheStartOfALine_MovesAfterItsLastCharacter")
{
    Editor editor("select *\r\nfrom dual");

    CHECK(editor.View().GoToEnd());

    CHECK(editor.View().GetPosition() == OpenEditor::Position{8, 0});
}

TEST_CASE("Sort_WhenNothingIsSelected_SortsEveryLineAndReportsThroughTheView")
{
    Editor editor("charlie\r\nalpha\r\nbravo");
    OpenEditor::SortCtx order;
    order.mKeyStartColumn = 1;

    editor.View().Sort(order);

    CHECK(editor.Line(0) == L"alpha");
    CHECK(editor.Line(1) == L"bravo");
    CHECK(editor.Line(2) == L"charlie");
    CHECK(editor.View().Statuses() ==
          std::vector<std::string>{"Sorting...", "Moving...", "3 line(s) sorted."});
    CHECK(compat::HandledExceptionCount() == 0);
}

TEST_CASE("FindMatch_WhenTheBracketIsClosed_ReportsTheMatchWithoutBeeping")
{
    Editor editor("select (1) from dual");
    REQUIRE(editor.View().MoveTo(OpenEditor::Position{7, 0}));

    editor.View().FindMatch();

    CHECK(editor.View().BeepCount() == 0);
    CHECK(editor.View().Statuses() == std::vector<std::string>{"Match found."});
    CHECK(editor.View().GetPosition() == OpenEditor::Position{9, 0}); // on the closing bracket
}

TEST_CASE("FindMatch_WhenTheBracketIsClosedByAnotherKind_BeepsAndReportsABrokenMatch")
{
    Editor editor("select (1] from dual");
    REQUIRE(editor.View().MoveTo(OpenEditor::Position{7, 0}));

    editor.View().FindMatch();

    CHECK(editor.View().BeepCount() == 1);
    CHECK(editor.View().Statuses() == std::vector<std::string>{"Match brocken."});
}

TEST_CASE("FindMatch_WhenTheBackgroundParseHasFinished_GoesFromBeginToItsEnd")
{
    Editor editor("begin\r\n  null;\r\nend;");
    REQUIRE(editor.WaitForParse());

    editor.View().FindMatch();

    CHECK(editor.View().Statuses() == std::vector<std::string>{"Match found."});
    CHECK(editor.View().GetPosition() ==
          OpenEditor::Position{3, 2}); // on the semicolon that closes the block
}
