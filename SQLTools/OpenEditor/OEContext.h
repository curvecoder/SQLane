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

// 2011.09.13 bug fix, the application hangs if user sets either Indent or Tab size to 0

#pragma once

#include "Common/OEString.h"
#include "OpenEditor/BlockMode.h"
#include "OpenEditor/DelimitersMap.h"
#include "OpenEditor/EditContextBase.h"
#include "OpenEditor/LineId.h"
#include "OpenEditor/MultilineQuotesScanner.h"
#include "OpenEditor/OELanguageSupport.h"
#include "OpenEditor/OESettings.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/OETemplates.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/RandomBookmark.h"
#include "OpenEditor/Searcher.h"
#include "OpenEditor/SequenceId.h"
#include "OpenEditor/Square.h"
#include "OpenEditor/StorageString.h"
#include "OpenEditor/TabColumns.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <istream>
#include <map>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

// A getter of the settings of the text, defined once for the many settings the view reads.
#define OEC_DECLARE_GET_PROPERTY(T, N)                                                                       \
    [[nodiscard]] const T& Get##N() const                                                                    \
    {                                                                                                        \
        return linkedStorage().GetSettings().Get##N();                                                       \
    }

namespace OpenEditor {
// Kept for the sources that include this header and name these types unqualified.
using std::istream;
using std::map;
using std::ostream;
using std::string;
using std::vector;

class GeneralMatchSearcher;
class LineSplitter;
class PlSqlMatchSearcher;
struct SortCtx;

// The two characters a column selection is surrounded with, on each side of each of its lines.
struct SurroundPair {
    wchar_t opener = 0;
    wchar_t closer = 0;
};

// Where the scan stands: its line, and the character indexes of the part of that line it reads.
struct ScanPosition {
    int line = 0;
    int start = 0;
    int end = 0;
};

class EditContext : public EditContextBase {
public:
    // Rewrites a line of a scan in place; returns false to stop the scan there.
    using LineRewrite = bool (*)(const EditContext& context, std::wstring& line);

    EditContext() = default;
    virtual ~EditContext();
    // A view is linked to its storage by its address.
    EditContext(const EditContext&) = delete;
    EditContext& operator=(const EditContext&) = delete;
    EditContext(EditContext&&) = delete;
    EditContext& operator=(EditContext&&) = delete;

    [[nodiscard]] bool IsLocked() const;
    void Lock(bool lock);

    void Init();
    void SetStorage(Storage* pStorage);

    [[nodiscard]] int GetLineCount() const;
    [[nodiscard]] LineId GetLineId(int line) const;
    [[nodiscard]] int GetLineLength(int line) const;
    void GetLineA(int line, const char*& ptr, int& len) const;
    void GetLineW(int line, OEStringW& str) const;

    [[nodiscard]] int GetCursorLine() const;
    [[nodiscard]] int GetCursorColumn() const;
    [[nodiscard]] Position GetPosition() const;

    [[nodiscard]] int InxToPos(int line, int col) const;
    [[nodiscard]] int PosToInx(int line, int col, bool force = false) const;

    /*
       all navigation methods return true
       if action is successful and false if it is not,
       but cursor position may be changed by adjustment in any case
    */
    bool GoToUp(bool force = false);
    bool GoToDown(bool force = false);
    bool GoToLeft(bool force = false);
    bool GoToRight(bool force = false);

    bool GoToTop();
    bool GoToBottom();
    bool GoToStart(bool force = false);
    bool GoToEnd(bool force = false);

    bool WordRight();
    bool WordLeft();

    bool MoveTo(Position pos, bool force = false);
    void AdjustPosition(Position& pos, bool force = false) const;
    bool SmartGoToStart();
    bool SmartGoToEnd();

    void DoIndent(bool moveOnly = false);
    void DoUndent();
    void DoCarriageReturn();

    void Insert(wchar_t chr);
    void Overwrite(wchar_t chr);
    void Backspace();
    void Delete();

    void DeleteLine();
    void DeleteWordToLeft();
    void DeleteWordToRight();

    [[nodiscard]] bool CanUndo() const;
    [[nodiscard]] bool CanRedo() const;
    void Undo();
    void Redo();

    [[nodiscard]] bool IsSelectionEmpty() const;
    void SetSelection(const Square& square, bool clearAltColumnarMode = false);
    void GetSelection(Square& pos) const;
    void ClearSelection(bool clearAltColumnarMode = false);
    void ConvertSelectionToLines();

    void SelectAll();
    void SelectLine(int line);
    void SelectByCursor(Position prevPos);

    bool WordFromPoint(Position pos, Square& sqr, const char* delims = nullptr) const;
    bool GetBlockOrWordUnderCursor(std::wstring& buff, Square& sqr, bool onlyOneLine,
                                   const char* delims = nullptr);
    bool WordOrSpaceFromPoint(Position pos, Square& sqr, const char* delims = nullptr) const;

    void UntabifyForColumnarOperation(Square blk);
    void ColumnarInsert(wchar_t ch);
    // wrap every line of a non-zero-width column selection in an opener/closer pair
    void ColumnarSurround(SurroundPair pair);
    void ColumnarIndent();
    void ColumnarUndent();
    void ColumnarBackspace();
    void ColumnarDelete();

    virtual void GetBlock(std::wstring& str, const Square* sqr = nullptr) const;
    virtual void InsertBlock(const wchar_t* str);
    virtual void InsertBlock(const wchar_t* str, bool hideSelection, bool putSelInUndo = true);
    virtual void DeleteBlock(bool putSelInUndo = true);

    void IndentBlock();
    void UndentBlock();
    void Sort(const SortCtx& sortCtx);

    void CopyBookmarkedLines(std::wstring& buff) const;
    void DeleteBookmarkedLines();
    void RemoveBlankLines(bool excessiveOnly);

    int AlignCodeFragment(const wchar_t* text, std::wstring& buff) const;

    virtual bool ExpandTemplate(const OpenEditor::TemplatePtr& tmpl, int index = -1);

    bool GetMatchInfo(Position pos, LanguageSupport::Match& match);
    void FindMatch(bool select = false);

    void SetBlockMode(EBlockMode mode, bool altColumnarMode = false);
    [[nodiscard]] EBlockMode GetBlockMode() const;
    [[nodiscard]] bool IsAltColumnarMode() const;

    void ScanMultilineQuotes(int to_line, int& state, int& quoteId, bool& parsing, wchar_t& qClose) const;
    MultilineQuotesScanner& GetMultilineQuotesScanner();
    [[nodiscard]] SequenceId GetActionId() const;

    void OnSettingsChanged() override;

    virtual void AdjustCaretPosition() = 0;
    virtual void InvalidateWindow() = 0;
    virtual void InvalidateLines(int start, int end) = 0;
    virtual void InvalidateSquare(const Square& square) = 0;
    virtual void MoveToAndCenter(Position pos) = 0;

    // The status bar and the bell belong to the window: EditContext reports through the view, the same
    // way it asks for repaints, so that it can run without one (the tests give it a recording view).
    virtual void ShowStatus(const char* text) = 0;
    virtual void Beep() = 0;

    // The line a one-line vertical caret step from `line` lands on.
    //
    // EditContext works in BUFFER lines only and must never see a visual row
    // (md/CodeFolding.md section 4, constraint C3), so it cannot work out for
    // itself which lines are currently hidden inside a collapsed fold - it
    // has to ask the view, the same way it already asks for AdjustCaretPosition
    // and MoveToAndCenter. The default is the plain line + delta that vertical
    // navigation has always done, so every EditContext that is not a view -
    // and every view while folding is off - behaves exactly as before.
    // COEditorView overrides it to skip hidden lines, which is what makes one
    // arrow press move exactly one visible ROW.
    virtual int NextNavigableLine(int line, int delta) { return line + delta; }

    // Makes `line` visible if a collapsed fold is hiding it, and reports whether
    // anything opened.
    //
    // Same reason as NextNavigableLine: an edit that rewrites a range of BUFFER
    // lines cannot tell which of them the user can actually see, so a columnar
    // write over rows 2..9 space-pads and deletes rows a fold hides without the
    // user ever seeing it (md/CodeFolding.md B8/B9). The default does nothing, so
    // every EditContext that is not a view - and every view while folding is off -
    // behaves exactly as before. COEditorView overrides it with the fold-aware
    // reveal that also re-snaps the caret and repaints.
    virtual bool RevealLine(int /*line*/) { return false; }

    // Text searching
    [[nodiscard]] bool IsSearchTextEmpty() const;
    [[nodiscard]] const wchar_t* GetSearchText() const;
    void SetSearchText(const wchar_t* str);
    void SetSearchOption(bool wholeWords, bool matchCase, bool regExpr, bool searchAll);

    bool Find(const EditContext*& pEditContext, FindCtx& ctx) const;
    bool Replace(FindCtx& ctx);
    int SearchBatch(const wchar_t* text, ESearchBatch mode);

    // Bookmark supporting
    [[nodiscard]] bool IsBookmarked(int line, EBookmarkGroup group) const;
    void SetBookmark(int line, EBookmarkGroup group, bool on);
    void RemoveAllBookmark(EBookmarkGroup group);
    int GetBookmarkNumber(EBookmarkGroup group);
    bool NextBookmark(int& line, EBookmarkGroup group) const;
    bool PreviousBookmark(int& line, EBookmarkGroup group) const;

    bool IsRandomBookmarked(int line, RandomBookmark& bookmarkId) const;
    void SetRandomBookmark(RandomBookmark bookmark, int line, bool on);
    bool GetRandomBookmark(RandomBookmark bookmark, int& line) const;
    // the bookmarks will be valid untill storage content is not changed
    [[nodiscard]] const RandomBookmarkArray& GetRandomBookmarks() const;

    [[nodiscard]] ELineStatus GetLineStatus(int line) const;
    bool FindById(LineId id, int& line) const;

    // Scan for reading and writing (see OEContext_5.cpp). Without a block, or with an empty one, the scan
    // reads every line whole.
    void StartScan(EBlockMode blkMode, const Square* pSqr = nullptr);
    bool Next();
    [[nodiscard]] bool Eof() const;
    void GetScanLine(std::wstring& str) const;
    [[nodiscard]] ScanPosition GetScanPosition() const;
    void PutLine(const std::wstring& str);
    void StopScan();

    // Text manipulation utilities (see OEContext_5.cpp)
    void ScanAndReplaceText(LineRewrite rewrite, bool curentWord);
    static bool LowerText(const EditContext& context, std::wstring& str);
    static bool UpperText(const EditContext& context, std::wstring& str);
    static bool CapitalizeText(const EditContext& context, std::wstring& str);
    static bool InvertCaseText(const EditContext& context, std::wstring& str);
    static bool TabifyText(const EditContext& context, std::wstring& str);
    static bool TabifyLeadingSpaces(const EditContext& context, std::wstring& str);
    static bool UntabifyText(const EditContext& context, std::wstring& str);
    static bool UntabifyLeadingSpaces(const EditContext& context, std::wstring& str);
    static bool ColumnLeftJustify(const EditContext& context, std::wstring& str);
    static bool ColumnCenterJustify(const EditContext& context, std::wstring& str);
    static bool ColumnRightJustify(const EditContext& context, std::wstring& str);
    static bool TrimLeadingSpaces(const EditContext& context, std::wstring& str);
    static bool TrimExcessiveSpaces(const EditContext& context, std::wstring& str);
    static bool TrimTrailingSpaces(const EditContext& context, std::wstring& str);

    // Settings
    [[nodiscard]] const Settings& GetSettings() const;
    [[nodiscard]] const DelimitersMap& GetDelimiters() const;

    static constexpr int MIN_TAB_SIZE = 1;
    static constexpr int MAX_TAB_SIZE = 32;

    [[nodiscard]] int GetTabSpacing() const;
    [[nodiscard]] int GetIndentSpacing() const;

    OEC_DECLARE_GET_PROPERTY(int, IndentType)
    OEC_DECLARE_GET_PROPERTY(bool, TabExpand)
    OEC_DECLARE_GET_PROPERTY(bool, CursorBeyondEOL)
    OEC_DECLARE_GET_PROPERTY(bool, CursorBeyondEOF)

    OEC_DECLARE_GET_PROPERTY(bool, BlockKeepMarking)
    OEC_DECLARE_GET_PROPERTY(bool, BlockKeepMarkingAfterDragAndDrop)
    OEC_DECLARE_GET_PROPERTY(bool, BlockDelAndBSDelete)
    OEC_DECLARE_GET_PROPERTY(bool, BlockTypingOverwrite)
    OEC_DECLARE_GET_PROPERTY(bool, BlockTabIndent)
    OEC_DECLARE_GET_PROPERTY(bool, ColBlockDeleteSpaceAfterMove)
    OEC_DECLARE_GET_PROPERTY(bool, ColBlockCursorToStartAfterPaste)
    OEC_DECLARE_GET_PROPERTY(bool, ColBlockEditMode)
    OEC_DECLARE_GET_PROPERTY(bool, ColInsertRevealLine)
    OEC_DECLARE_GET_PROPERTY(std::string, MouseSelectionDelimiters)

    OEC_DECLARE_GET_PROPERTY(bool, AutoCloseBrackets)
    OEC_DECLARE_GET_PROPERTY(bool, AutoCloseBeforeWhitespaceOnly)
    OEC_DECLARE_GET_PROPERTY(bool, AutoSurroundQuotes)
    OEC_DECLARE_GET_PROPERTY(bool, AutoSurroundBrackets)
    OEC_DECLARE_GET_PROPERTY(bool, AutoSurroundPlsqlQuoting)

    OEC_DECLARE_GET_PROPERTY(std::string, PrintHeader)
    OEC_DECLARE_GET_PROPERTY(std::string, PrintFooter)
    OEC_DECLARE_GET_PROPERTY(int, PrintMarginMeasurement)
    OEC_DECLARE_GET_PROPERTY(double, PrintLeftMargin)
    OEC_DECLARE_GET_PROPERTY(double, PrintRightMargin)
    OEC_DECLARE_GET_PROPERTY(double, PrintTopMargin)
    OEC_DECLARE_GET_PROPERTY(double, PrintBottomMargin)

    void HighlightCurrentLine(bool enable);
    [[nodiscard]] bool IsCurrentLineHighlighted() const;

    [[nodiscard]] LanguageSupportPtr GetLanguageSupport() const
    {
        return linkedStorage().GetLanguageSupport();
    }

    class UndoGroup : public Storage::UndoGroup {
    public:
        explicit UndoGroup(EditContext& context);
    };

    void PushInUndoStack(Position pos);
    void PushInUndoStack(EBlockMode mode, bool altColumnarMode, Square sel);

    // Memory usage reporting
    void GetMemoryUsage(unsigned& usage, unsigned& allocated, unsigned& undo) const;

private:
    friend UndoGroup;

    // The storage the view is linked to; throws std::runtime_error when there is none.
    [[nodiscard]] Storage& linkedStorage() const;

    void calculateScanLine();
    // The screen column where the scan starts on its line.
    [[nodiscard]] int scanStartColumn() const;
    // Rewrites each line of the scan through `rewrite` until it refuses one; returns the lines it changed.
    std::vector<int> rewriteScannedLines(LineRewrite rewrite);

    // The text mustn't have '\r' or '\n'. Positions and spans are screen columns.
    void InsertLinePart(Position at, std::wstring_view text);
    void DeleteLinePart(int line, ColumnSpan columns);
    void SplitLine(Position at);

    // Adds the lines missing up to the line of `at`, then pads that line with blanks up to its column.
    void expandVirtualSpace(Position at);
    // The blanks that move a text from columns.start to columns.end: tabs, then spaces past the last tab
    // stop, or spaces only when the tabs are expanded.
    [[nodiscard]] std::wstring blanksBetween(ColumnSpan columns) const;

    // The two halves of Backspace: within the line, past its start; past the end of the line or of the text.
    void deleteCharacterBeforeCursor();
    void backspaceBeyondEnd(int lineLength);

    // Appends a normalized block to `text`: its lines joined by "\r\n", or the columns of each of its lines,
    // padded with blanks past the end of a line.
    void appendStreamBlock(const Square& block, std::wstring& text) const;
    void appendColumnBlock(Square block, std::wstring& text) const;
    // Pastes at the cursor, which goes after the text, and selects what it pasted.
    void insertStream(std::wstring_view text);
    // The lines of a pasted text after its first line break: the whole lines below the cursor line, and the
    // part after the last line break at the start of the line that follows them.
    void insertFollowingLines(LineSplitter& splitter);
    // Writes a one-line text on each line of a column selection without width, then moves the cursor and
    // that selection after the text.
    void fillColumnSelection(std::wstring_view text, Square selection);
    // Pastes the lines of a text as a rectangle as wide as its widest line, and selects it.
    void pasteRectangle(std::wstring_view text, Square selection);
    void deleteStream(const Square& block);
    void deleteColumns(Square block);
    // The column where the blanks before columns.end start on a line, no further back than columns.start;
    // columns.start when the line ends before it.
    [[nodiscard]] int blanksStartBefore(int line, ColumnSpan columns) const;
    // Deletes the column at `column` on each line of a column selection without width, which then stays
    // there.
    void deleteColumn(Square block, int column);

    // The indentation of the line Enter opened, under EIndent::Auto or EIndent::Smart. Columns, not character
    // indexes: a tab counts as its width.
    void indentNewLine();
    // The indentation of the last line with text above the line.
    [[nodiscard]] int autoIndentColumn(int line) const;
    // The column the rules of the language give a line, from the column `base` the line above gives it;
    // nothing when the language has none, or in a comment, a string, or where the rules cannot tell.
    [[nodiscard]] std::optional<int> smartIndentColumn(Position base) const;
    // Removes the blanks that start the line; the second only when nothing else is on it.
    void clearLeadingWhitespace(int line);
    void clearLineIfBlank(int line);

    // The column where the text of a line of a block was, and the column it was moved to.
    struct IndentShift {
        int from = 0;
        int to = 0;
    };
    enum class BlockShift : std::uint8_t { Indent, Undent };

    void shiftBlock(BlockShift shift);
    // Moves the text of a line to the next indent stop, or back to the previous one; nothing for an empty or
    // blank line, or for a line flush left when it goes back.
    std::optional<IndentShift> indentLine(int line);
    std::optional<IndentShift> undentLine(int line);

    // Stage 3(a) dedent-while-typing. smartDedentColumn is a pure QUERY, so the caller opens an
    // undo group only once something will change; setLineIndent then performs the rewrite.
protected:
    // Protected rather than private: the View calls both, and protected inheritance does
    // not make a PRIVATE base member reachable from a derived class.
    [[nodiscard]] int smartDedentColumn(Position caret) const;
    // Rewrites the indentation of the line of the cursor up to `wantColumn`, and moves the cursor with the
    // text; returns the change in characters.
    int setLineIndent(int wantColumn, Position caret);
    void insertAutoIndent(const Position& base);

    // Shift+Tab with no selection: the POSITION column `line` outdents to, or -1 to leave it.
    // Pure query, rewritten via setLineIndent so both outdent routes share one tab handling.
    [[nodiscard]] int undentTargetColumn(int line) const;

    // True when `ch` would complete a line-start dedent token - smartDedentColumn's pre-filter
    // run one character EARLY, because the merge barrier must precede the character (§3.6).
    [[nodiscard]] bool completesDedentToken(wchar_t ch, Position caret) const;

private:
    bool adjustCursorPosition();

protected:
    // The screen column of a character of the text: `raw` holds its line and its character index. Past the
    // end of the line, each index is one column.
    [[nodiscard]] int inx2pos(Position raw) const;
    [[nodiscard]] int inx2pos(std::wstring_view line, int inx) const;
    // The character index at a screen column: a column inside a tab gives the index after the tab. Past the
    // end of the line, the end of the line, or one index per column with `virtualSpaces`. A line past the
    // end of the text gives the column.
    [[nodiscard]] int pos2inx(Position pos, bool virtualSpaces = false) const;
    [[nodiscard]] int pos2inx(std::wstring_view line, int pos, bool virtualSpaces = false) const;
    void moveCurrentLine(int line);

private:
    [[nodiscard]] int adjustPosByTab(Position pos, TabSnap snap = TabSnap::Before) const;

    // Appends the columns of `line` to `result`, its tabs counted as their width.
    void line2buff(int line, ColumnSpan columns, std::wstring& result,
                   SliceFill fill = SliceFill::Exact) const;

    Position wordRight(bool hurry);
    Position wordLeft(bool hurry);

protected:
    [[nodiscard]] std::size_t scanBlockWidth() const;

    // Step 3.1 find-as-you-type preview: COEditorView::PreviewSearch drives a
    // TRANSIENT Searcher directly against this context's storage - the shared
    // COEDocument::m_searcher must keep the committed text/options while the
    // modeless dialog is typing.
    [[nodiscard]] Storage* GetStorage() const { return m_pStorage; }

private:
    Square m_ScanSquare;
    EBlockMode m_ScanBlockMode = EBlockMode::Stream;
    int m_nScanCurrentLine = 0;
    int m_nScanStartInx = 0;
    int m_nScanEndInx = 0;

    Storage* m_pStorage = nullptr;

    Position m_curPos;
    int m_orgHrzPos = 0;
    bool m_bDirtyPosition = false;
    bool m_bCurrentLineHighlighted = true;

    Square m_blkPos;
    EBlockMode m_BlockMode = EBlockMode::Stream;
    bool m_AltColumnarMode = false; // columnar mode was activated by pressed Alt key
};

///////////////////////////////////////////////////////////////////////////

struct SortCtx {
    int mKeyOrder = 0;
    int mKeyStartColumn = 0;
    int mKeyLength = 0;
    bool mRemoveDuplicates = false;
    bool mIgnoreCase = false;
};

///////////////////////////////////////////////////////////////////////////

inline bool EditContext::IsLocked() const
{
    return linkedStorage().IsLocked();
}

inline void EditContext::Lock(bool lock)
{
    linkedStorage().Lock(lock);
}

inline int EditContext::GetCursorLine() const
{
    return m_curPos.line;
}

inline int EditContext::GetCursorColumn() const
{
    return m_curPos.column;
}

inline Position EditContext::GetPosition() const
{
    return m_curPos;
}

inline int EditContext::InxToPos(int line, int col) const
{
    if (line < GetLineCount()) {
        return inx2pos(Position{col, line});
    }
    return col;
}

inline int EditContext::PosToInx(int line, int col, bool force) const
{
    if (line < GetLineCount()) {
        return pos2inx(Position{col, line}, force);
    }
    return col;
}

inline int EditContext::GetLineCount() const
{
    return linkedStorage().GetLineCount();
}

inline LineId EditContext::GetLineId(int line) const
{
    return linkedStorage().GetLineId(line);
}

inline void EditContext::GetLineA(int line, const char*& ptr, int& len) const
{
    linkedStorage().GetLineA(line, ptr, len);
}

inline void EditContext::GetLineW(int line, OEStringW& str) const
{
    linkedStorage().GetLineW(line, str);
}

inline bool EditContext::CanUndo() const
{
    return !IsLocked() && linkedStorage().CanUndo();
}

inline bool EditContext::CanRedo() const
{
    return !IsLocked() && linkedStorage().CanRedo();
}

inline bool EditContext::IsSelectionEmpty() const
{
    return m_blkPos.is_empty();
}

inline void EditContext::GetSelection(Square& pos) const
{
    if (m_blkPos.is_empty()) {
        pos.start = pos.end = m_curPos;
    } else {
        pos = m_blkPos;
    }
}

inline void EditContext::SetBlockMode(EBlockMode mode, bool altColumnarMode /*= false*/)
{
    m_BlockMode = mode;
    m_AltColumnarMode = altColumnarMode;
    InvalidateLines(m_blkPos.start.line, m_blkPos.end.line);
}

inline EBlockMode EditContext::GetBlockMode() const
{
    return m_BlockMode;
}

inline bool EditContext::IsAltColumnarMode() const
{
    return m_BlockMode == EBlockMode::Column && m_AltColumnarMode;
}

inline void EditContext::ScanMultilineQuotes(int to_line, int& state, int& quoteId, bool& parsing,
                                             wchar_t& qClose) const
{
    linkedStorage().ScanMultilineQuotes(to_line, state, quoteId, parsing, qClose);
}

inline SequenceId EditContext::GetActionId() const
{
    return linkedStorage().GetActionId();
}

inline MultilineQuotesScanner& EditContext::GetMultilineQuotesScanner()
{
    return linkedStorage().GetMultilineQuotesScanner();
}

// Text searching
inline bool EditContext::IsSearchTextEmpty() const
{
    return linkedStorage().IsSearchTextEmpty();
}

inline const wchar_t* EditContext::GetSearchText() const
{
    return linkedStorage().GetSearchText();
}

inline void EditContext::SetSearchText(const wchar_t* str)
{
    linkedStorage().SetSearchText(str);
}

inline void EditContext::SetSearchOption(bool wholeWords, bool matchCase, bool regExpr, bool searchAll)
{
    linkedStorage().SetSearchOption(wholeWords, matchCase, regExpr, searchAll);
}

// Bookmark supporting
inline bool EditContext::IsBookmarked(int line, EBookmarkGroup group) const
{
    return linkedStorage().IsBookmarked(line, group);
}

inline void EditContext::SetBookmark(int line, EBookmarkGroup group, bool on)
{
    linkedStorage().SetBookmark(line, group, on);
}

inline void EditContext::RemoveAllBookmark(EBookmarkGroup group)
{
    linkedStorage().RemoveAllBookmark(group);
}

inline int EditContext::GetBookmarkNumber(EBookmarkGroup group)
{
    return linkedStorage().GetBookmarkNumber(group);
}

inline bool EditContext::NextBookmark(int& line, EBookmarkGroup group) const
{
    return linkedStorage().NextBookmark(line, group);
}

inline bool EditContext::PreviousBookmark(int& line, EBookmarkGroup group) const
{
    return linkedStorage().PreviousBookmark(line, group);
}

inline bool EditContext::IsRandomBookmarked(int line, RandomBookmark& bookmarkId) const
{
    return linkedStorage().IsRandomBookmarked(line, bookmarkId);
}

inline void EditContext::SetRandomBookmark(RandomBookmark bookmark, int line, bool on)
{
    linkedStorage().SetRandomBookmark(bookmark, line, on);
}

inline bool EditContext::GetRandomBookmark(RandomBookmark bookmark, int& line) const
{
    return linkedStorage().GetRandomBookmark(bookmark, line);
}

inline const RandomBookmarkArray& EditContext::GetRandomBookmarks() const
{
    return linkedStorage().GetRandomBookmarks();
}

inline bool EditContext::FindById(LineId id, int& line) const
{
    return linkedStorage().FindById(id, line);
}

inline ELineStatus EditContext::GetLineStatus(int line) const
{
    return linkedStorage().GetLineStatus(line);
}

inline EditContext::UndoGroup::UndoGroup(EditContext& context) : Storage::UndoGroup(context.linkedStorage())
{
}

// Memory usage reporting
inline void EditContext::GetMemoryUsage(unsigned& usage, unsigned& allocated, unsigned& undo) const
{
    linkedStorage().GetMemoryUsage(usage, allocated, undo);
}

inline const Settings& EditContext::GetSettings() const
{
    return linkedStorage().GetSettings();
}

inline const DelimitersMap& EditContext::GetDelimiters() const
{
    return linkedStorage().GetDelimiters();
}

// the current line highlighting
inline void EditContext::HighlightCurrentLine(bool enable)
{
    m_bCurrentLineHighlighted = enable;
}

inline bool EditContext::IsCurrentLineHighlighted() const
{
    return m_bCurrentLineHighlighted;
}

inline void EditContext::moveCurrentLine(int line)
{
    m_curPos.line = line;
}

inline int EditContext::GetTabSpacing() const
{
    // Not std::clamp: cppcheck reads it as the upper bound and judges every comparison of the result known.
    return std::max(MIN_TAB_SIZE, std::min(linkedStorage().GetSettings().GetTabSpacing(), MAX_TAB_SIZE));
}

inline int EditContext::GetIndentSpacing() const
{
    // Not std::clamp: cppcheck reads it as the upper bound and judges every comparison of the result known.
    return std::max(MIN_TAB_SIZE, std::min(linkedStorage().GetSettings().GetIndentSpacing(), MAX_TAB_SIZE));
}

} // namespace OpenEditor
