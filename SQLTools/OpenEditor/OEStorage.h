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

// 17.09.2002 performance tuning, insert/delete block operation
// 23.09.2002 improvement/performance tuning, undo has been reimplemented
// 06.12.2002 bug fix, in find dialog count and mark change "modified" status
// 30.06.2004 improvement/bug fix, text search/replace interface has been changed

#pragma once

#include "Common/OEString.h"
#include "OpenEditor/BlockMode.h"
#include "OpenEditor/DelimitersMap.h"
#include "OpenEditor/EditContextBase.h"
#include "OpenEditor/LineId.h"
#include "OpenEditor/MultilineQuotesScanner.h"
#include "OpenEditor/OELanguageSupport.h"
#include "OpenEditor/OESettings.h"
#include "OpenEditor/OEUndo.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/RandomBookmark.h"
#include "OpenEditor/Searcher.h"
#include "OpenEditor/SequenceId.h"
#include "OpenEditor/Square.h"
#include "OpenEditor/StorageString.h"
#include "OpenEditor/WordBounds.h"

#include <array>
#include <cstddef>
#include <deque>
#include <istream>
#include <map>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace OpenEditor {
// The legacy sources of the editor name these without their namespace.
using Common::OEString;
using Common::OEStringA;
using Common::OEStringW;
using std::deque;
using std::istream;
using std::map;
using std::ostream;
using std::pair;
using std::shared_ptr;
using std::string;
using std::vector;

// The code page number of UTF-16 little endian: the document saves in it, the storage never holds it.
constexpr int CP_UTF16 = 1200;

// How the text was given to SetText.
struct TextLoad {
    // The text stays alive and unchanged while the storage reads its lines from it (a mapped file).
    bool useBuffer = false;
    // The text replaces the lines in place: the lines keep their ids, undo and bookmarks stay.
    bool refresh = false;
    // The text was changed outside the editor: every view is redrawn and undo is cleared.
    bool external = false;
    // The text replaces a content that could not be read, even when the storage is locked.
    bool onError = false;
};

// The text of a document: lines of bytes in a code page, with their ids, statuses and bookmarks, the undo of
// their changes, and the views (EditContextBase) that each change is told to.
class Storage : SettingsSubscriber, public SearchTarget {
public:
    Storage();
    ~Storage() override;
    Storage(const Storage&) = delete;
    Storage& operator=(const Storage&) = delete;
    Storage(Storage&&) = delete;
    Storage& operator=(Storage&&) = delete;

    [[nodiscard]] bool IsLocked() const { return m_locked; }
    void Lock(bool locked);

    // Removes every line; `destroy` clears a locked storage too.
    void Clear(bool destroy);

    void LinkContext(EditContextBase* context);
    void UnlinkContext(EditContextBase* context);
    void Notify_ChangedLines(int startLine, int endLine);
    // A negative quantity is a number of lines removed from `line`.
    void Notify_ChangedLinesQuantity(int line, int quantity);
    void Notify_ChangedLinesStatus(int startLine, int endLine);
    void OnSettingsChanged() override;

    // Load & Save
    void SetText(std::string_view text, TextLoad load = {});
    // The length in bytes of GetTextA.
    [[nodiscard]] std::size_t GetTextLengthA() const;
    // The text in the code page, with the line ends of the file format.
    [[nodiscard]] std::string GetTextA() const;
    [[nodiscard]] std::wstring GetTextW() const;
    void TruncateSpaces(bool force = false);
    void SetSavedUndoPos();
    void SetUnconditionallyModified() { m_undoStack.SetUnconditionallyModified(); }

    [[nodiscard]] const wchar_t* GetFileFormatName() const;

    // Line
    [[nodiscard]] int GetLineCount() const { return static_cast<int>(m_lines.size()); }
    [[nodiscard]] int GetLineLengthW(int line) const;
    [[nodiscard]] LineId GetLineId(int line) const { return LineId(lineAt(line).tag.id); }

    [[nodiscard]] wchar_t GetCharW(int line, int pos) const;
    // The bytes of the line, valid until the line changes.
    [[nodiscard]] std::string_view GetLineA(int line) const;
    void GetLineW(int line, OEStringW& str) const;
    void GetLineW(int line, OEStringW& str, int codepage) const;
    [[nodiscard]] QuoteState QuoteStateBefore(int line) const { return m_scanner.StateBefore(line); }

    // Edit
    // get id of the last data-updating operation
    [[nodiscard]] SequenceId GetActionId() const { return m_actionSeq; }

    void Insert(wchar_t ch, int line, int pos);
    void Overwrite(wchar_t ch, int line, int pos);
    void Delete(int line, int pos);

    // The texts mustn't have '\r' or '\n'.
    void InsertLine(int line, std::wstring_view text, LineStatusPair statuses);
    void InsertLinePart(Position at, std::wstring_view text, ELineStatus status = ELineStatus::Updated);

    void ReplaceLinePart(int line, IndexSpan span, std::wstring_view text,
                         ELineStatus status = ELineStatus::Updated);
    void DeleteLine(int line, ELineStatus nextLineStatus = ELineStatus::Updated);
    void DeleteLinePart(int line, IndexSpan span, ELineStatus status = ELineStatus::Updated);
    void SplitLine(Position at, LineStatusPair statuses = {ELineStatus::Updated, ELineStatus::Updated});
    void MergeLines(int line, ELineStatus status = ELineStatus::Updated);
    void ExpandLinesTo(int line);

    void InsertLines(int line, const StringArrayW& lines, ELineStatus lineStatus = ELineStatus::Updated,
                     const std::vector<ELineStatus>* statuses = nullptr);
    void DeleteLines(int line, int count, ELineStatus status = ELineStatus::Updated);

    void Reorder(int top, const std::vector<int>& order, const std::vector<ELineStatus>* statuses = nullptr);

    // Undo
    [[nodiscard]] bool CanUndo() const { return m_undoEnabled && m_undoStack.CanUndo(); }
    [[nodiscard]] bool CanRedo() const { return m_undoEnabled && m_undoStack.CanRedo(); }
    bool Undo(UndoContext& cxt) { return m_undoStack.Undo(*this, cxt); }
    bool Redo(UndoContext& cxt) { return m_undoStack.Redo(*this, cxt); }
    void ClearUndo() { m_undoStack.Clear(); }
    [[nodiscard]] bool IsModified() const { return m_undoStack.IsDataModified(); }

    void PushInUndoStack(Position pos);
    void PushInUndoStack(EBlockMode mode, bool altColumnarMode, Square sel);

    // Settings
    [[nodiscard]] const Settings& GetSettings() const;
    void SetSettings(const Settings* settings);
    [[nodiscard]] const DelimitersMap& GetDelimiters() const { return m_delimitersMap; }

    [[nodiscard]] int GetCodepage() const { return m_codepage; }
    void SetCodepage(int codepage, bool undo);
    void ConvertToCodepage(int codepage);

    void SetFileFormat(EFileFormat format, bool undo = true);

    [[nodiscard]] bool IsMsDosFormat() const { return effectiveFormat() == EFileFormat::Dos; }
    [[nodiscard]] bool IsUnixFormat() const { return effectiveFormat() == EFileFormat::Unix; }
    [[nodiscard]] bool IsMacFormat() const { return effectiveFormat() == EFileFormat::Mac; }

    // Searcher
    void SetSearcher(Searcher* searcher);
    [[nodiscard]] Searcher& GetSearcher() { return *m_searcher; }
    [[nodiscard]] const Searcher& GetSearcher() const { return *m_searcher; }

    [[nodiscard]] bool IsSearchTextEmpty() const { return m_searcher->IsTextEmpty(); }
    [[nodiscard]] const wchar_t* GetSearchText() const { return m_searcher->GetText().c_str(); }
    void SetSearchText(const wchar_t* str) { m_searcher->SetText(str); }
    void SetSearchOption(SearchOptions options) { m_searcher->SetOptions(options); }

    bool Find(FindCtx& ctx);
    bool Replace(FindCtx& ctx);
    // changedLines: see BatchResult (Searcher.h). Only ESearchBatch::Replace fills it; Count and Mark leave
    // it untouched, and `last` too.
    int SearchBatch(const wchar_t* text, ESearchBatch mode, Square& last,
                    std::vector<int>* changedLines = nullptr);

    [[nodiscard]] MultilineQuotesScanner& GetMultilineQuotesScanner() { return m_scanner; }

    [[nodiscard]] const EditContextBase* GetFirstEditContext() const;

    // Bookmark supporting
    [[nodiscard]] bool IsBookmarked(int line, EBookmarkGroup group) const;
    void SetBookmark(int line, EBookmarkGroup group, bool on);
    void RemoveAllBookmark(EBookmarkGroup group);
    [[nodiscard]] int GetBookmarkNumber(EBookmarkGroup group) const;
    bool NextBookmark(int& line, EBookmarkGroup group) const;
    bool PreviousBookmark(int& line, EBookmarkGroup group) const;
    void GetBookmarkedLines(std::vector<int>& lines, EBookmarkGroup group) const;

    bool IsRandomBookmarked(int line, RandomBookmark& bookmarkId) const;
    void SetRandomBookmark(RandomBookmark bookmark, int line, bool on);
    bool GetRandomBookmark(RandomBookmark bookmark, int& line) const;
    // the bookmarks will be valid untill storage content is not changed
    [[nodiscard]] const RandomBookmarkArray& GetRandomBookmarks() const;

    bool FindById(LineId id, int& line) const;

    [[nodiscard]] ELineStatus GetLineStatus(int line) const { return lineAt(line).get_status(); }

    // The bytes of the lines, those reserved for them, and those of the undo stack.
    struct MemoryUsage {
        unsigned used = 0;
        unsigned allocated = 0;
        unsigned undo = 0;
    };
    [[nodiscard]] MemoryUsage GetMemoryUsage() const;

    // The views are told nothing while it is alive, and are redrawn whole when it ends (Enable, or the
    // destructor). Unless `noNotificationUndo`, undoing the edits made meanwhile redraws them whole again.
    class NotificationDisabler {
    public:
        explicit NotificationDisabler(Storage& owner, bool noNotificationUndo = false);
        ~NotificationDisabler();
        NotificationDisabler(const NotificationDisabler&) = delete;
        NotificationDisabler& operator=(const NotificationDisabler&) = delete;
        NotificationDisabler(NotificationDisabler&&) = delete;
        NotificationDisabler& operator=(NotificationDisabler&&) = delete;

        void Enable();

    private:
        Storage& m_owner;
        bool m_noNotificationUndo;
    };

    // The changes made while the first group of a storage is alive are undone together.
    class UndoGroup {
    public:
        explicit UndoGroup(Storage& storage);
        ~UndoGroup();
        UndoGroup(const UndoGroup&) = delete;
        UndoGroup& operator=(const UndoGroup&) = delete;
        UndoGroup(UndoGroup&&) = delete;
        UndoGroup& operator=(UndoGroup&&) = delete;

    private:
        Storage& m_storage;
    };

    // language support
    //
    // Storage OWNS the LanguageSupportPtr and hands it out, and that is the whole of
    // its involvement. It is a text buffer; the parse lifecycle that hangs off the
    // support object is not a text-buffer concern, so the idle pump and the
    // forced-parse wait live on COEDocument and reach the support object through
    // this accessor instead of through forwarding shims declared here.
    //
    // Ownership itself sits here only because Storage was the one part common to the
    // whole EditContext family - a reason for the member to live here, not for the
    // protocol to.
    //
    // Const because handing out a copy of the shared_ptr changes nothing, and both
    // COEDocument::IsParseDone and its wait helper are const.
    [[nodiscard]] LanguageSupportPtr GetLanguageSupport() const { return m_languageSupport; }

    // Records a change for undo, unless undo is off or a change is being undone or redone.
    void pushInUndoStack(std::unique_ptr<UndoBase> undo);

private:
    friend class UndoStack;
    friend class UndoNotification;

    // The quote state around a line before an edit: how the line read, from the state before it.
    struct QuoteBalance {
        QuoteState before;
        QuoteState after;
    };

    // A line read by SetText, and its index in the text.
    struct LoadedLine {
        std::string_view text;
        std::size_t index = 0;
    };

    // Records a change for undo; the item is not even built while undo is off or replaying.
    template <class Item, class... Args> void record(Args&&... args)
    {
        if (recordsUndo()) {
            m_undoStack.Push(std::make_unique<Item>(std::forward<Args>(args)...));
        }
    }

    void giveNewId(Tag& tag);
    [[nodiscard]] StorageStringA& lineAt(int line);
    [[nodiscard]] const StorageStringA& lineAt(int line) const;
    [[nodiscard]] std::wstring wideLine(int line) const;
    [[nodiscard]] std::string encode(std::wstring_view text) const;
    [[nodiscard]] static std::string encode(std::wstring_view text, int codepage);
    void storeLine(int line, std::wstring_view text);
    void throwIfLocked() const;
    void partialClear();

    // The line ends: those of the file format, or those of the loaded text when the format is the default.
    [[nodiscard]] EFileFormat effectiveFormat() const;
    [[nodiscard]] std::string_view lineEnd() const;
    void detectFormat(std::string_view text);
    // Stores the lines of the text from the first line, over the `reusable` first lines when refreshed;
    // returns how many lines the text has.
    std::size_t readLines(std::string_view text, TextLoad load, std::size_t reusable);
    void storeLoadedLine(const LoadedLine& loaded, TextLoad load, std::size_t reusable, bool truncate);

    [[nodiscard]] std::optional<QuoteBalance> quoteBalanceBefore(int line, std::wstring_view text) const;
    void notifyLineEdited(int line, std::wstring_view text, const std::optional<QuoteBalance>& balance);
    void dropBookmarksOf(const Tag& tag);
    [[nodiscard]] bool recordsUndo() const { return m_undoEnabled && !m_undoRedoProcess; }

    // LineSource, read by m_scanner and the searcher
    [[nodiscard]] int LineCount() const override { return GetLineCount(); }
    [[nodiscard]] std::wstring LineText(int line) const override { return wideLine(line); }

    // SearchTarget, used by the searcher
    [[nodiscard]] const DelimitersMap& Delimiters() const override { return GetDelimiters(); }
    void ReplaceInLine(int line, int from, int to, std::wstring_view text) override;
    void BookmarkLine(int line) override;
    std::unique_ptr<Scope> GroupEdits() override;
    std::unique_ptr<Scope> SuspendNotifications(bool undoable) override;

    bool m_locked = false;
    StringArrayA m_lines;

    int m_codepage = static_cast<int>(CP_UTF8);

    EFileFormat m_fileFormat = EFileFormat::Default;
    // The line ends found by the last SetText; none before it.
    EFileFormat m_loadedFormat = EFileFormat::Default;

    bool m_notificationsDisabled = false;
    mutable MultilineQuotesScanner m_scanner;

    Sequence m_actionSeq;
    Sequence m_lineSeq;
    bool m_undoEnabled = true;
    bool m_undoRedoProcess = false;
    UndoStack m_undoStack;
    const UndoGroup* m_undoGroup = nullptr;

    std::vector<EditContextBase*> m_contexts;

    const Settings* m_settings = nullptr; // shared settings

    // Never null: the shared searcher of every storage until SetSearcher gives another.
    Searcher* m_searcher;

    // The number of bookmarked lines of each group; the group Random holds the random bookmarks.
    std::array<int, BOOKMARK_GROUPS_SIZE> m_bookmarkCounts{};

    // a copy from settings
    DelimitersMap m_delimitersMap;

    // language support
    LanguageSupportPtr m_languageSupport;

    // bookmark cache
    mutable RandomBookmarkArray m_randomBookmarks;
};

} // namespace OpenEditor
