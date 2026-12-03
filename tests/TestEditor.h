#pragma once

// The editor assembled as COEDocument assembles it (settings, searcher, storage, language support, a view),
// built from the sources of the sqltools_editor library, for the tests of EditContext.
#include "Common/OEString.h"
#include "OpenEditor/OELanguage.h"
#include "OpenEditor/OELanguageSupport.h"
#include "OpenEditor/OELanguageXmlStreamer.h"
#include "OpenEditor/OESettings.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/Searcher.h"
#include "RecordingEditView.h"
#include "Win32Api.h"
#include "afxmt.h"

#include <cstring>
#include <string>

class TestEditor {
public:
    explicit TestEditor(const char* text) : TestEditor(text, nullptr) {}

    // A text searched together with the text of `other`, as the documents of the application share one
    // searcher; `other` must outlive it.
    TestEditor(const char* text, TestEditor& other) : TestEditor(text, &other.m_searcher) {}

    // The view unlinks itself from the storage when it is destroyed; it is declared last, so it goes first.
    TestEditor(const TestEditor&) = delete;
    TestEditor& operator=(const TestEditor&) = delete;
    TestEditor(TestEditor&&) = delete;
    TestEditor& operator=(TestEditor&&) = delete;
    ~TestEditor() = default;

    RecordingEditView& View() { return m_view; }
    OpenEditor::Storage& TextStorage() { return m_storage; }

    // The settings of the text, where a class setting (tab spacing) is overridden.
    OpenEditor::Settings& FileSettings() { return m_settings; }

    // The class of the text, which holds its language.
    OpenEditor::ClassSettings& TextClass() { return m_manager.GetByName("PL/SQL"); }

    // The settings shared by every text (cursor beyond the end of a line).
    OpenEditor::GlobalSettings& Global() { return *m_manager.GetGlobalSettings(); }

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
    TestEditor(const char* text, OpenEditor::Searcher* shared) : m_settings(Configured(m_manager))
    {
        m_storage.SetSettings(&m_settings);
        m_storage.SetSearcher(shared != nullptr ? shared : &m_searcher);
        m_view.SetStorage(&m_storage);
        m_view.OnSettingsChanged(); // as COEditorView::OnInitialUpdate does
        m_storage.SetText(text, static_cast<unsigned long>(std::strlen(text)));
    }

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
    OpenEditor::Searcher m_searcher;
    OpenEditor::Storage m_storage;
    RecordingEditView m_view;
};
