/*
    Copyright (C) 2002-2016 Aleksey Kochetov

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

/*
    09.04.2002 bug fix, debug exception on undo & redo
    13.05.2002 bug fix, undo operation completes with garbage on empty lines or following by them
    17.09.2002 performance tuning, insert/delete block operation
    23.09.2002 improvement/performance tuning, undo has been reimplemented
    24.09.2002 bug fix, go to previos bookmark does not work properly
    06.12.2002 bug fix, in find dialog count and mark change "modified" status
    06.01.2002 performance tuning, file reading became 5-10 faster as result of lines' array preallocation.
               Actually it's a fix for performance degradation since 097 build 27.
    13.10.2003 small improvement, if pos == 0 then the second line inherits bookmarks
    20.11.2003 bug fix, handling unregular eol, e.c. single '\n' for MSDOS files
    01.06.2004 bug fix, ReplaceLinePart can replace 0-length line part now
    05.07.2004 bug fix, exception "FixedString is too long (>=64K)" on undo after save
    2011.09.22 bug fix, deleting selection extended beyond EOF causes EXCEPTION_ACCESS_VIOLATION
    2016.06.12 improvement, Highlighting for changed lines
    2016.06.28 improvement, added SetFileFormat and Undo for this operation
*/

// The storage, its guards, its views and its settings. The text is read and written in OEStorageText.cpp,
// edited in OEStorageEdit.cpp, its bookmarks are kept in OEStorageBookmarks.cpp.

// The legacy headers included by OEStorage.h expect the precompiled header first.
#include "stdafx.h"

#include "OpenEditor/OEStorage.h"

#include "COMMON/ExceptionHandling.h"
#include "Common/MyUtf.h"
#include "Containers/QuickArray.h"
#include "OpenEditor/BlockMode.h"
#include "OpenEditor/EditContextBase.h"
#include "OpenEditor/OELanguageSupportFactory.h"
#include "OpenEditor/OESettings.h"
#include "OpenEditor/OEUndo.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Searcher.h"
#include "OpenEditor/Square.h"
#include "OpenEditor/StorageString.h"
#include "OpenEditor/WordBounds.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace OpenEditor {

namespace {

// The lines are reserved by 2K and grow by 16K: reading a file preallocates them (fix of 06.01.2002).
constexpr std::size_t INITIAL_LINES = std::size_t{2} * 1024U;
constexpr std::size_t LINES_GROWTH = std::size_t{16} * 1024U;

// A storage guard (UndoGroup, NotificationDisabler) handed to the searcher.
template <class Guard> class GuardScope : public SearchTarget::Scope {
public:
    template <class... Args> explicit GuardScope(Args&&... args) : m_guard(std::forward<Args>(args)...) {}

private:
    Guard m_guard;
};

// The searcher of every storage that was given none: the default of the original, shared by all of them.
Searcher& SharedSearcher()
{
    static Searcher searcher;
    return searcher;
}

} // namespace

Storage::UndoGroup::UndoGroup(Storage& storage) : m_storage(storage)
{
    if (m_storage.m_undoGroup == nullptr) {
        m_storage.m_undoGroup = this;
    }
}

Storage::UndoGroup::~UndoGroup()
{
    if (m_storage.m_undoGroup == this) {
        m_storage.m_undoGroup = nullptr;
        m_storage.m_undoStack.NextUndoGroup();
    }
}

Storage::NotificationDisabler::NotificationDisabler(Storage& owner, bool noNotificationUndo)
    : m_owner(owner), m_noNotificationUndo(noNotificationUndo)
{
    assert(!m_owner.m_notificationsDisabled && "a NotificationDisabler inside another is not supported");
    m_owner.m_notificationsDisabled = true;
    if (!m_noNotificationUndo) {
        m_owner.pushInUndoStack(std::make_unique<UndoNotification>(true));
    }
}

// Enable is called again here after an explicit call, as the original did: the views are redrawn twice and,
// when undoable, a second UndoNotification is recorded, which undoes to the same state as the first.
Storage::NotificationDisabler::~NotificationDisabler()
{
    Enable();
}

void Storage::NotificationDisabler::Enable()
{
    m_owner.m_notificationsDisabled = false;
    m_owner.Notify_ChangedLines(0, m_owner.GetLineCount());
    if (!m_noNotificationUndo) {
        m_owner.pushInUndoStack(std::make_unique<UndoNotification>(false));
    }
}

Storage::Storage()
    : m_lines(INITIAL_LINES, Containers::GrowthStep{LINES_GROWTH}), m_scanner(*this),
      m_searcher(&SharedSearcher())
{
    m_scanner.Invalidate(0);
    m_lines.append();
    m_searcher->Attach(this);
}

Storage::~Storage()
{
    if (m_settings != nullptr) {
        m_settings->RemoveSubscriber(this);
    }
    m_searcher->Detach(this);
}

void Storage::Lock(bool locked)
{
    if (m_locked == locked) {
        return;
    }
    m_locked = locked;
    for (EditContextBase* context : m_contexts) {
        context->OnSettingsChanged();
    }
}

void Storage::Clear(bool destroy)
{
    if (!destroy) {
        throwIfLocked();
    }
    m_bookmarkCounts.fill(0);
    partialClear();

    const int removed = GetLineCount();
    m_lines.clear();
    Notify_ChangedLinesQuantity(0, -removed);
}

void Storage::partialClear()
{
    ++m_actionSeq;
    m_scanner.Invalidate(0);
    m_undoStack.Clear();
}

void Storage::throwIfLocked() const
{
    if (m_locked) {
        throw Common::AppException("The content is locked and cannot be modified!");
    }
}

void Storage::LinkContext(EditContextBase* context)
{
    if (context != nullptr && std::find(m_contexts.begin(), m_contexts.end(), context) == m_contexts.end()) {
        m_contexts.push_back(context);
    }
}

void Storage::UnlinkContext(EditContextBase* context)
{
    const auto linked = std::find(m_contexts.begin(), m_contexts.end(), context);
    if (context != nullptr && linked != m_contexts.end()) {
        m_contexts.erase(linked);
    }
}

const EditContextBase* Storage::GetFirstEditContext() const
{
    return m_contexts.empty() ? nullptr : m_contexts.front();
}

void Storage::Notify_ChangedLines(int startLine, int endLine)
{
    if (m_notificationsDisabled) {
        return;
    }
    for (EditContextBase* context : m_contexts) {
        context->OnChangedLines(startLine, endLine);
    }
    if (startLine != endLine) {
        m_scanner.Invalidate(startLine);
    }
}

void Storage::Notify_ChangedLinesQuantity(int line, int quantity)
{
    if (m_notificationsDisabled) {
        return;
    }
    for (EditContextBase* context : m_contexts) {
        context->OnChangedLinesQuantity(line, quantity);
    }
    m_scanner.Invalidate(line);
}

void Storage::Notify_ChangedLinesStatus(int startLine, int endLine)
{
    if (m_notificationsDisabled) {
        return;
    }
    for (EditContextBase* context : m_contexts) {
        context->OnChangedLinesStatus(startLine, endLine);
    }
}

void Storage::OnSettingsChanged()
{
    // Rebuild the language support ONLY when the kind of support these settings now ask
    // for differs from the kind installed. This line used to run unconditionally, and
    // because a new PlSqlSupport starts a parse in its constructor (beginGeneration),
    // EVERY settings change reparsed EVERY open document - a font change included, since
    // the notify chain GlobalSettings -> Settings -> Storage subscribers filters nothing.
    //
    // The else branch is load-bearing, not a nicety. PlSqlSupport caches the two parse
    // limits and the outline flag at construction, so dropping the rebuild WITHOUT
    // forwarding the notification would silently pin PlSqlFileMaxLines and
    // PlSqlFileMaxTokens to whatever they were when the document opened, and a user
    // changing them in the settings dialog would see no effect on documents already open.
    // That is the exact failure the editor-script harness warns about for its own
    // ordering rule (EditorScriptHandler.cpp, the `.settings` integer-key branch).
    const Settings& settings = GetSettings();

    if (!m_languageSupport || m_languageSupport->GetKind() != LanguageSupportFactory::GetLanguageSupportKind(
                                                                  settings.GetLanguage(), settings)) {
        m_languageSupport = LanguageSupportFactory::CreateLanguageSupport(settings.GetLanguage(), this);
    } else {
        m_languageSupport->OnSettingsChanged();
    }

    m_undoStack.SetCountLimit(static_cast<unsigned>(settings.GetUndoLimit()));
    m_undoStack.SetMemLimit(static_cast<unsigned>(settings.GetUndoMemLimit()));

    m_delimitersMap.Set(Common::wstr(settings.GetDelimiters()));

    for (EditContextBase* context : m_contexts) {
        context->OnSettingsChanged();
    }

    if (m_fileFormat == EFileFormat::Default) {
        m_fileFormat = settings.GetFileCreateAs();
    }
}

const Settings& Storage::GetSettings() const
{
    if (m_settings == nullptr) {
        throw std::logic_error("The storage has no settings: SetSettings was not called.");
    }
    return *m_settings;
}

void Storage::SetSettings(const Settings* settings)
{
    if (settings == nullptr) {
        throw std::invalid_argument("Storage::SetSettings: the settings are null.");
    }
    if (m_settings != nullptr) {
        m_settings->RemoveSubscriber(this);
    }
    settings->AddSubscriber(this);
    m_settings = settings;

    OnSettingsChanged();
}

void Storage::SetSearcher(Searcher* searcher)
{
    if (searcher == nullptr) {
        throw std::invalid_argument("Storage::SetSearcher: the searcher is null.");
    }
    m_searcher->Detach(this);
    searcher->Attach(this);
    m_searcher = searcher;
}

bool Storage::Find(FindCtx& ctx)
{
    ctx.m_storage = this;
    return m_searcher->Find(ctx);
}

bool Storage::Replace(FindCtx& ctx)
{
    ctx.m_storage = this;
    return m_searcher->Replace(ctx);
}

int Storage::SearchBatch(const wchar_t* text, ESearchBatch mode, Square& last, std::vector<int>* changedLines)
{
    const BatchResult result = m_searcher->DoBatch(*this, text, mode);

    if (result.replaced) {
        last.start.line = result.line;
        last.end.line = result.line;
        last.start.column = result.start;
        last.end.column = result.end;
    }
    if (changedLines != nullptr) {
        changedLines->insert(changedLines->end(), result.changedLines.begin(), result.changedLines.end());
    }
    return result.count;
}

void Storage::ReplaceInLine(int line, int from, int to, std::wstring_view text)
{
    const UndoGroup undoGroup(*this);
    ReplaceLinePart(line, IndexSpan{from, to}, text);
}

void Storage::BookmarkLine(int line)
{
    SetBookmark(line, EBookmarkGroup::Group1, true);
}

std::unique_ptr<SearchTarget::Scope> Storage::GroupEdits()
{
    return std::make_unique<GuardScope<UndoGroup>>(*this);
}

std::unique_ptr<SearchTarget::Scope> Storage::SuspendNotifications(bool undoable)
{
    return std::make_unique<GuardScope<NotificationDisabler>>(*this, !undoable);
}

void Storage::pushInUndoStack(std::unique_ptr<UndoBase> undo)
{
    // The original asserted here: an item pushed while undo is off or replaying is a caller's mistake. It is
    // dropped, as the release build of the original did.
    if (recordsUndo()) {
        m_undoStack.Push(std::move(undo));
    }
}

void Storage::PushInUndoStack(Position pos)
{
    pushInUndoStack(std::make_unique<UndoCursorPosition>(pos));
}

void Storage::PushInUndoStack(EBlockMode mode, bool altColumnarMode, Square sel)
{
    pushInUndoStack(std::make_unique<UndoSelection>(mode, altColumnarMode, sel));
}

void Storage::SetSavedUndoPos()
{
    // A storage never edited (one empty line, nothing to undo) keeps its line statuses.
    if (m_actionSeq.ToUInt() == Sequence::START_VAL && m_lines.size() == 1 && m_undoStack.IsEmpty()) {
        return;
    }
    ++m_actionSeq;
    m_undoStack.SetSavedPos();

    for (std::size_t line = 0; line < m_lines.size(); ++line) {
        StorageStringA& text = m_lines[line];
        if (text.get_status() == ELineStatus::Updated) {
            text.set_status(ELineStatus::UpdatedSaved);
        } else if (text.get_status() == ELineStatus::RevertedBeforeSaved) {
            text.set_status(ELineStatus::Nothing);
        }
    }
    Notify_ChangedLinesStatus(0, GetLineCount());
}

void Storage::SetCodepage(int codepage, bool undo)
{
    throwIfLocked();

    if (m_codepage == codepage) {
        return;
    }
    if (undo) {
        ++m_actionSeq;
        pushInUndoStack(std::make_unique<UndoSetCodepage>(SettingChange<int>{m_codepage, codepage}));
    }
    m_codepage = codepage;
    Notify_ChangedLines(0, GetLineCount() - 1);
}

void Storage::SetFileFormat(EFileFormat format, bool undo)
{
    if (m_fileFormat == format) {
        return;
    }
    if (undo) {
        pushInUndoStack(
            std::make_unique<UndoSetFileFormat>(SettingChange<EFileFormat>{m_fileFormat, format}));
    }
    m_fileFormat = format;
}

Storage::MemoryUsage Storage::GetMemoryUsage() const
{
    std::size_t used = 0;
    std::size_t reserved = 0;
    for (std::size_t line = 0; line < m_lines.size(); ++line) {
        const StorageStringA& text = m_lines[line];
        used += text.length();
        reserved += (text.capacity() != 0 ? text.capacity() : text.length()) + sizeof(StorageStringA);
    }
    return MemoryUsage{static_cast<unsigned>(used), static_cast<unsigned>(reserved),
                       m_undoStack.GetMemUsage()};
}

// The id keeps the 24 bits of the tag: the sequence wraps there, as the original's bit-field did.
void Storage::giveNewId(Tag& tag)
{
    tag.id = m_lineSeq.GetNextVal() & ((1U << STRING_ID_SIZE) - 1U);
}

StorageStringA& Storage::lineAt(int line)
{
    return m_lines.at(static_cast<std::size_t>(line));
}

const StorageStringA& Storage::lineAt(int line) const
{
    return m_lines.at(static_cast<std::size_t>(line));
}

} // namespace OpenEditor
