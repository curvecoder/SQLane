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

/*
    15.12.2002 bug fix, undo/redo of lower/upper don't save position/selection
    05.03.2003 bug fix, lower/upper/... operaration causes an exception on blank space
    2011.11.28 bug fix, insert and delete of selection do not handle tabified lines properly in the column
   mode 2016.06.14 improvement, Alternative Columnar selection mode 2018.12.06 bug fix, when a line is having
   only spaces, 'Trim Trailing Space / Ctrl + K, R" is not trimming any space. same issue for "Trim Leading
   Spaces / Ctrl+K, O"
*/

#include "stdafx.h"

#include "OpenEditor/BlockMode.h"
#include "OpenEditor/LineTransforms.h"
#include "OpenEditor/OEContext.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"
#include "OpenEditor/TabColumns.h"
#include "OpenEditor/WordBounds.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace OpenEditor {

void EditContext::StartScan(EBlockMode blkMode, const Square* pSqr)
{
    m_ScanBlockMode = blkMode;
    m_ScanSquare = Square{};

    if (pSqr != nullptr) {
        m_ScanSquare = *pSqr;
        m_ScanSquare.normalize();

        if (m_ScanBlockMode == EBlockMode::Column) {
            m_ScanSquare.normalize_columns();
        }

        const int lines = GetLineCount();
        if (m_ScanSquare.end.line >= lines) {
            m_ScanSquare.end.line = lines - 1;

            if (m_ScanBlockMode != EBlockMode::Column) {
                m_ScanSquare.end.column = std::numeric_limits<int>::max();
            }
        }
    }

    m_nScanCurrentLine = m_ScanSquare.start.line;
    calculateScanLine();
}

bool EditContext::Next()
{
    ++m_nScanCurrentLine;

    const bool eof = Eof();
    if (!eof) {
        calculateScanLine();
    }
    return !eof;
}

bool EditContext::Eof() const
{
    return m_nScanCurrentLine >= (m_ScanSquare.is_empty() ? GetLineCount() : m_ScanSquare.end.line + 1);
}

void EditContext::calculateScanLine()
{
    m_nScanStartInx = 0;
    // raw index, NOT GetLineLength() which returns a screen position
    m_nScanEndInx =
        (m_nScanCurrentLine < GetLineCount()) ? linkedStorage().GetLineLengthW(m_nScanCurrentLine) : 0;

    if (m_ScanSquare.is_empty()) {
        return;
    }

    switch (m_ScanBlockMode) {
    case EBlockMode::Stream:
        if (m_nScanCurrentLine == m_ScanSquare.start.line) {
            m_nScanStartInx = pos2inx(Position{m_ScanSquare.start.column, m_nScanCurrentLine});
        }
        if (m_nScanCurrentLine == m_ScanSquare.end.line) {
            m_nScanEndInx = pos2inx(Position{m_ScanSquare.end.column, m_nScanCurrentLine});
        }
        break;
    case EBlockMode::Column:
        m_nScanStartInx = pos2inx(Position{m_ScanSquare.start.column, m_nScanCurrentLine});
        m_nScanEndInx = pos2inx(Position{m_ScanSquare.end.column, m_nScanCurrentLine});
        break;
    case EBlockMode::Undefined:
        break;
    }
}

ScanPosition EditContext::GetScanPosition() const
{
    return ScanPosition{m_nScanCurrentLine, m_nScanStartInx, m_nScanEndInx};
}

void EditContext::GetScanLine(std::wstring& str) const
{
    const ScanPosition at = GetScanPosition();

    OEStringW lineBuff;
    GetLineW(at.line, lineBuff);
    const std::wstring_view line(lineBuff.data(), lineBuff.length());
    const int length = static_cast<int>(line.length());

    if (at.start >= length) {
        str.clear();
        return;
    }
    const int count = std::max(0, std::min(length, at.end) - at.start);
    str.assign(line.substr(static_cast<std::size_t>(at.start), static_cast<std::size_t>(count)));
}

void EditContext::PutLine(const std::wstring& str)
{
    const ScanPosition at = GetScanPosition();
    linkedStorage().ReplaceLinePart(at.line, IndexSpan{at.start, at.end}, str);
}

void EditContext::StopScan()
{
    m_ScanSquare = Square{};
    m_nScanCurrentLine = 0;
}

// D8 (md/CodeFolding.md): "Any edit inside hidden text expands the
// containing fold first. No silent modification of invisible lines."
//
// The scan walks RAW BUFFER lines from the start line of the block to its
// end line, so a selection whose two corners are both visible still spans
// every line a collapsed fold hides between them, and PutLine rewrites those
// hidden rows without the user ever seeing it. That is the same gap
// ColumnarInsert had (OEContextColumns.cpp), on the non-columnar side, and fixing
// it in ScanAndReplaceText covers every caller at once - the case tools,
// tabify/untabify, comment/uncomment, normalize, the three trims and the
// three justifies.
//
// Changed lines are COLLECTED here rather than revealed inside the loop,
// for two reasons. RevealLine runs ApplyFoldChange, which remaps the caret
// and repaints, so it must run with notifications live rather than inside
// the disabler window. And only lines whose text really changed should
// open a fold: revealing the whole scan range would expand regions the
// command merely passed over, which for a whole-document case conversion
// means every fold in the file.
std::vector<int> EditContext::rewriteScannedLines(LineRewrite rewrite)
{
    std::vector<int> changedLines;

    for (; !Eof(); Next()) {
        std::wstring orgStr;
        GetScanLine(orgStr);
        if (orgStr.empty()) {
            continue;
        }

        std::wstring newStr = orgStr;
        if (!rewrite(*this, newStr)) {
            break;
        }
        if (newStr != orgStr) {
            PutLine(newStr);
            changedLines.push_back(GetScanPosition().line);
        }
    }
    return changedLines;
}

// Revealing never renumbers the buffer - folding only hides lines, the
// buffer stays whole (D1) - so the raw line numbers rewriteScannedLines
// collects are still valid after the scan. RevealLine is the virtual hook of
// OEContext.h: a no-op returning false for any EditContext that is not a
// folding view, when folding is off, and for a line that is already visible.
// So this costs one FindEnclosingCollapsed per changed line and one
// ApplyFoldChange per region actually OPENED, not per line - the same
// bound RevealColumnarEditRows documents in OEView_2.cpp.
//
// Running after disabler.Enable() still satisfies D8's "first" in the only
// sense the user can observe: nothing between the writes and the reveal
// pumps messages, and Invalidate only marks the window dirty, so no paint
// of the hidden-edit state can reach the screen.
//
// Deliberately NOT gated on a setting, unlike ColumnarInsert's
// ColInsertRevealLine. That gate exists to roll back a behaviour that had
// already shipped as a view-level pre-flight; there is no prior behaviour
// to roll back to here, and the five RevealColumnarEditRows call sites are
// unconditional as well.
void EditContext::ScanAndReplaceText(LineRewrite rewrite, bool curentWord)
{
    Square blkPos;

    // 05.03.2003 bug fix, lower/upper/... operaration causes an exception on blank space
    if (!curentWord || !WordFromPoint(GetPosition(), blkPos)) {
        GetSelection(blkPos);
    }

    blkPos.normalize();

    if (blkPos.is_empty()) {
        return;
    }

    // start undo transaction
    const UndoGroup undoGroup(*this);
    PushInUndoStack(m_curPos);
    Square sel;
    GetSelection(sel);
    PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), sel);

    Storage::NotificationDisabler disabler(linkedStorage());

    StartScan(GetBlockMode(), &blkPos);
    const std::vector<int> changedLines = rewriteScannedLines(rewrite);

    disabler.Enable();

    StopScan();

    // The changed lines are revealed after the scan, notifications on again (see above).
    for (const int line : changedLines) {
        RevealLine(line);
    }

    GetSelection(sel);
    PushInUndoStack(GetBlockMode(), IsAltColumnarMode(), sel);
    PushInUndoStack(m_curPos);
}

bool EditContext::LowerText(const EditContext& /*context*/, std::wstring& str)
{
    str = ToLowerCase(str);
    return true;
}

bool EditContext::UpperText(const EditContext& /*context*/, std::wstring& str)
{
    str = ToUpperCase(str);
    return true;
}

bool EditContext::CapitalizeText(const EditContext& /*context*/, std::wstring& str)
{
    str = Capitalize(str);
    return true;
}

bool EditContext::InvertCaseText(const EditContext& /*context*/, std::wstring& str)
{
    str = InvertCase(str);
    return true;
}

int EditContext::scanStartColumn() const
{
    return inx2pos(Position{m_nScanStartInx, m_nScanCurrentLine});
}

bool EditContext::TabifyText(const EditContext& context, std::wstring& str)
{
    UntabifyText(context, str);
    str = TabColumns(context.GetTabSpacing()).Tabify(str, context.scanStartColumn(), TabScope::Whole);
    return true;
}

bool EditContext::TabifyLeadingSpaces(const EditContext& context, std::wstring& str)
{
    UntabifyLeadingSpaces(context, str);
    str = TabColumns(context.GetTabSpacing()).Tabify(str, context.scanStartColumn(), TabScope::Leading);
    return true;
}

bool EditContext::UntabifyText(const EditContext& context, std::wstring& str)
{
    str = TabColumns(context.GetTabSpacing()).Untabify(str, context.scanStartColumn(), TabScope::Whole);
    return true;
}

bool EditContext::UntabifyLeadingSpaces(const EditContext& context, std::wstring& str)
{
    str = TabColumns(context.GetTabSpacing()).Untabify(str, context.scanStartColumn(), TabScope::Leading);
    return true;
}

bool EditContext::ColumnLeftJustify(const EditContext& context, std::wstring& str)
{
    UntabifyText(context, str);
    str = JustifyLeft(str);
    return true;
}

// The block width, because a line can be shorter than the block.
std::size_t EditContext::scanBlockWidth() const
{
    return static_cast<std::size_t>(std::abs(m_ScanSquare.end.column - m_ScanSquare.start.column));
}

bool EditContext::ColumnCenterJustify(const EditContext& context, std::wstring& str)
{
    // Untabify done before this call
    str = JustifyCenter(str, context.scanBlockWidth());
    return true;
}

bool EditContext::ColumnRightJustify(const EditContext& context, std::wstring& str)
{
    // Untabify done before this call
    str = JustifyRight(str, context.scanBlockWidth());
    return true;
}

bool EditContext::TrimLeadingSpaces(const EditContext& /*context*/, std::wstring& str)
{
    str = TrimLeadingBlanks(str);
    return true;
}

bool EditContext::TrimExcessiveSpaces(const EditContext& /*context*/, std::wstring& str)
{
    str = CollapseSpaces(str);
    return true;
}

bool EditContext::TrimTrailingSpaces(const EditContext& /*context*/, std::wstring& str)
{
    str = TrimTrailingBlanks(str);
    return true;
}

} // namespace OpenEditor
