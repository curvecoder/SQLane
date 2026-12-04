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

// 30.06.2004 improvement/bug fix, text search/replace interface has been changed
// 2016.06.14 improvement, Alternative Columnar selection mode

#include "stdafx.h"

#include "OpenEditor/OEContext.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Searcher.h"
#include "OpenEditor/Square.h"

#include <stdexcept>
#include <string_view>
#include <vector>

namespace OpenEditor {

EditContext::~EditContext()
{
    // Storage::UnlinkContext only erases a pointer from a vector: it does not throw.
    if (m_pStorage != nullptr) {
        m_pStorage->UnlinkContext(this);
    }
}

Storage& EditContext::linkedStorage() const
{
    if (m_pStorage == nullptr) {
        throw std::runtime_error("Editor has not been initialized properly!");
    }
    return *m_pStorage;
}

void EditContext::Init()
{
    m_orgHrzPos = 0;
    m_curPos = Position{};
    m_blkPos = Square{};
    m_bDirtyPosition = false;
    m_bCurrentLineHighlighted = true;
    m_AltColumnarMode = false;
}

void EditContext::SetStorage(Storage* pStorage)
{
    if (m_pStorage != nullptr) {
        m_pStorage->UnlinkContext(this);
    }

    // Without a storage, linkedStorage throws: the view is then linked to none.
    m_pStorage = pStorage;
    linkedStorage().LinkContext(this);

    Init();
}

void EditContext::OnSettingsChanged()
{
    InvalidateWindow();
    adjustCursorPosition();
}

int EditContext::GetLineLength(int line) const
{
    if (line >= GetLineCount()) {
        return 0;
    }
    OEStringW str;
    GetLineW(line, str);
    const std::wstring_view text(str.data(), str.length());
    return inx2pos(text, static_cast<int>(text.length()));
}

bool EditContext::Find(const EditContext*& pEditContext, FindCtx& ctx) const
{
    Storage& storage = linkedStorage();
    ctx.m_storage = &storage;

    ctx.m_start = pos2inx(Position{ctx.m_start, ctx.m_line}, GetCursorBeyondEOL());
    ctx.m_end = pos2inx(Position{ctx.m_end, ctx.m_line}, GetCursorBeyondEOL());

    if (!storage.Find(ctx)) {
        return false;
    }

    if (ctx.m_storage == &storage) {
        pEditContext = this;
    } else {
        // With "search all", the match can be in another text: its columns are those of its own view.
        const auto* other = dynamic_cast<const Storage*>(ctx.m_storage);
        pEditContext =
            other != nullptr ? dynamic_cast<const EditContext*>(other->GetFirstEditContext()) : nullptr;
        if (pEditContext == nullptr) {
            throw std::logic_error("The text where the match was found has no view.");
        }
    }

    ctx.m_start = pEditContext->inx2pos(Position{ctx.m_start, ctx.m_line});
    ctx.m_end = pEditContext->inx2pos(Position{ctx.m_end, ctx.m_line});
    return true;
}

bool EditContext::Replace(FindCtx& ctx)
{
    Storage& storage = linkedStorage();

    ctx.m_start = pos2inx(Position{ctx.m_start, ctx.m_line}, GetCursorBeyondEOL());
    ctx.m_end = pos2inx(Position{ctx.m_end, ctx.m_line}, GetCursorBeyondEOL());

    if (!storage.Replace(ctx)) {
        return false;
    }

    ctx.m_start = inx2pos(Position{ctx.m_start, ctx.m_line});
    ctx.m_end = inx2pos(Position{ctx.m_end, ctx.m_line});

    const Square blk{Position{ctx.m_start, ctx.m_line}, Position{ctx.m_end, ctx.m_line}};
    SetSelection(blk);
    MoveTo(blk.end);
    return true;
}

int EditContext::SearchBatch(const wchar_t* text, ESearchBatch mode)
{
    // D8: Replace All rewrites its occurrences through Storage::Replace, so every
    // hit that sits on a hidden row modifies text a fold is hiding and the user
    // never sees it. Ask DoBatch which BUFFER lines it actually changed and open
    // the folds that hid them.
    //
    // Not the returned Square: it holds only the LAST replacement (BatchResult,
    // Searcher.h) and would leave all earlier hidden edits unrevealed.
    //
    // Revealing here rather than inside DoBatch is forced by layering - RevealLine
    // is an EditContext virtual (OEContext.h) while Searcher only holds a
    // SearchTarget, and Storage::GetFirstEditContext() returns the base class that
    // has no such member. It is also the correct moment: DoBatch keeps a NotificationDisabler
    // and an UndoGroup open across the whole batch, and RevealLine must run
    // outside that window or ApplyFoldChange is deferred and the reveal lands
    // after the caret has already moved.
    std::vector<int> changedLines;

    Square blk;
    const int retVal = linkedStorage().SearchBatch(text, mode, blk, &changedLines);

    if (mode == ESearchBatch::Replace && retVal > 0) {
        // Before SetSelection/MoveTo, so the caret is never parked on a row the
        // reveal has not made visible yet - the ordering MoveToAndCenter states at
        // OEView_1.cpp:3241-3243.
        //
        // The collected line numbers cannot go stale: Searcher::Replace rejects a
        // replacement containing CR or LF outright (Searcher.cpp), so a
        // batch replace never changes the line count and every index recorded on an
        // earlier pass still addresses the same BUFFER line by the time this runs.
        // Buffer lines, not rows - the buffer stays whole behind its folds (D1).
        for (const int line : changedLines) {
            RevealLine(line);
        }

        blk.start.column = inx2pos(blk.start);
        blk.end.column = inx2pos(blk.end);
        SetSelection(blk);
        MoveTo(blk.end);
    }

    return retVal;
}

} // namespace OpenEditor
