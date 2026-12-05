#pragma once

#include "OpenEditor/OEContext.h"
#include "OpenEditor/OEHighlighter.h"
#include "OpenEditor/OELanguageSupportFactory.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"

#include <string>
#include <utility>
#include <vector>

// A view without a window, for the tests of EditContext: it implements what EditContext asks of COEditorView
// (repaints, caret, status bar, bell) and records what the tests look at.
class RecordingEditView : public OpenEditor::EditContext {
public:
    // What COEditorView calls while typing (dedent of a closing keyword, Shift+Tab, a pasted line break).
    using EditContext::completesDedentToken;
    using EditContext::insertAutoIndent;
    using EditContext::setLineIndent;
    using EditContext::smartDedentColumn;
    using EditContext::undentTargetColumn;

    [[nodiscard]] const std::vector<std::string>& Statuses() const { return m_statuses; }
    [[nodiscard]] int BeepCount() const { return m_beepCount; }
    [[nodiscard]] int RepaintCount() const { return m_repaintCount; }
    [[nodiscard]] const std::vector<int>& RevealedLines() const { return m_revealedLines; }
    // The ranges of lines repainted one by one (the highlighted current line), in order.
    [[nodiscard]] const std::vector<std::pair<int, int>>& InvalidatedLines() const
    {
        return m_invalidatedLines;
    }
    [[nodiscard]] int CaretAdjustmentCount() const { return m_caretAdjustments; }
    void ForgetInvalidatedLines() { m_invalidatedLines.clear(); }

    // A collapsed fold, as the folding of COEditorView: the lines after `anchor` up to `last` are hidden, and
    // a vertical step that would land on one of them lands on the anchor going up, after `last` going down.
    void Fold(int anchor, int last)
    {
        m_foldAnchor = anchor;
        m_foldLast = last;
    }

    int NextNavigableLine(int line, int delta) override
    {
        const int target = line + delta;
        if (target <= m_foldAnchor || target > m_foldLast) {
            return target;
        }
        return delta < 0 ? m_foldAnchor : m_foldLast + 1;
    }

    // What COEditorView::OnSettingsChanged does besides painting: the highlighter of the language sets up the
    // quote scanner of the storage (delimiters, comments, strings), which bracket matching reads.
    void OnSettingsChanged() override
    {
        EditContext::OnSettingsChanged();
        m_highlighter = OpenEditor::LanguageSupportFactory::CreateHighlighter(GetSettings().GetLanguage());
        if (m_highlighter) {
            m_highlighter->InitStorageScanner(GetMultilineQuotesScanner());
        }
    }

    void AdjustCaretPosition() override { ++m_caretAdjustments; }
    void InvalidateWindow() override { ++m_repaintCount; }
    void InvalidateLines(int start, int end) override
    {
        m_invalidatedLines.emplace_back(start, end);
        ++m_repaintCount;
    }
    void InvalidateSquare(const OpenEditor::Square& /*square*/) override { ++m_repaintCount; }
    void MoveToAndCenter(OpenEditor::Position pos) override { MoveTo(pos); }
    void ShowStatus(const char* text) override { m_statuses.emplace_back(text); }
    void Beep() override { ++m_beepCount; }
    // Folding belongs to the view: nothing is hidden here, so no line opens.
    bool RevealLine(int line) override
    {
        m_revealedLines.push_back(line);
        return false;
    }
    void OnChangedLines(int /*startLine*/, int /*endLine*/) override { ++m_repaintCount; }
    void OnChangedLinesQuantity(int /*line*/, int /*quantity*/) override { ++m_repaintCount; }
    void OnChangedLinesStatus(int /*startLine*/, int /*endLine*/) override { ++m_repaintCount; }

private:
    OpenEditor::HighlighterBasePtr m_highlighter;
    std::vector<std::string> m_statuses;
    std::vector<int> m_revealedLines;
    std::vector<std::pair<int, int>> m_invalidatedLines;
    int m_beepCount = 0;
    int m_repaintCount = 0;
    int m_caretAdjustments = 0;
    int m_foldAnchor = -1;
    int m_foldLast = -1;
};
