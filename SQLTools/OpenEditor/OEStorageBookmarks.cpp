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

// The bookmarks of the storage, kept in the tags of its lines: the bookmarks of a group (Group1), and the
// random bookmarks 0 to 9 (group Random, the id in the tag). The lines are also found by their id here.

// The legacy headers included by OEStorage.h expect the precompiled header first.
#include "stdafx.h"

#include "OpenEditor/LineId.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/RandomBookmark.h"
#include "OpenEditor/StorageString.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace OpenEditor {

namespace {

std::size_t GroupIndexOf(EBookmarkGroup group)
{
    return static_cast<std::size_t>(BookmarkGroupIndex(group));
}

void CheckValid(RandomBookmark bookmark)
{
    if (!bookmark.Valid()) {
        throw std::runtime_error("Invalid id for random bookmark!");
    }
}

} // namespace

bool Storage::IsBookmarked(int line, EBookmarkGroup group) const
{
    return (lineAt(line).tag.bmkmask & BookmarkGroupBit(group)) != 0;
}

void Storage::SetBookmark(int line, EBookmarkGroup group, bool on)
{
    ++m_actionSeq;

    Tag& tag = lineAt(line).tag;
    const unsigned before = tag.bmkmask;
    const unsigned bit = BookmarkGroupBit(group);
    tag.bmkmask = (on ? before | bit : before & ~bit) & ((1U << BOOKMARK_GROUPS_SIZE) - 1U);

    if (before != tag.bmkmask) {
        int& count = m_bookmarkCounts.at(GroupIndexOf(group));
        count += on ? 1 : -1;
        assert(count >= 0);
        Notify_ChangedLines(line, line);
    }
}

void Storage::RemoveAllBookmark(EBookmarkGroup group)
{
    ++m_actionSeq;

    const unsigned bit = BookmarkGroupBit(group);
    NotificationDisabler disabler(*this, true);

    int first = -1;
    int last = -1;
    for (int line = 0; line < GetLineCount(); ++line) {
        Tag& tag = lineAt(line).tag;
        if ((tag.bmkmask & bit) == 0) {
            continue;
        }
        tag.bmkmask = tag.bmkmask & ~bit & ((1U << BOOKMARK_GROUPS_SIZE) - 1U);
        first = first == -1 ? line : first;
        last = line;
    }
    m_bookmarkCounts.at(GroupIndexOf(group)) = 0;

    disabler.Enable();
    // The original told the views about the lines -1 to -1 when no line was bookmarked.
    if (first != -1) {
        Notify_ChangedLines(first, last); // actually we need invalidate only line state :(
    }
}

int Storage::GetBookmarkNumber(EBookmarkGroup group) const
{
    return m_bookmarkCounts.at(GroupIndexOf(group));
}

// After `line`, then from the first line up to `line` excluded.
bool Storage::NextBookmark(int& line, EBookmarkGroup group) const
{
    for (int next = line + 1; next < GetLineCount(); ++next) {
        if (IsBookmarked(next, group)) {
            line = next;
            return true;
        }
    }
    for (int next = 0; next < (std::min)(line, GetLineCount()); ++next) {
        if (IsBookmarked(next, group)) {
            line = next;
            return true;
        }
    }
    return false;
}

// Before `line`, the first line included, then from the last line down to `line` excluded.
bool Storage::PreviousBookmark(int& line, EBookmarkGroup group) const
{
    for (int previous = (std::min)(line, GetLineCount()) - 1; previous >= 0; --previous) {
        if (IsBookmarked(previous, group)) {
            line = previous;
            return true;
        }
    }
    for (int previous = GetLineCount() - 1; previous > line; --previous) {
        if (IsBookmarked(previous, group)) {
            line = previous;
            return true;
        }
    }
    return false;
}

void Storage::GetBookmarkedLines(std::vector<int>& lines, EBookmarkGroup group) const
{
    lines.clear();
    for (int line = 0; line < GetLineCount(); ++line) {
        if (IsBookmarked(line, group)) {
            lines.push_back(line);
        }
    }
}

bool Storage::IsRandomBookmarked(int line, RandomBookmark& bookmarkId) const
{
    if (!IsBookmarked(line, EBookmarkGroup::Random)) {
        return false;
    }
    bookmarkId = RandomBookmark(static_cast<unsigned char>(lineAt(line).tag.bookmark));
    return true;
}

void Storage::SetRandomBookmark(RandomBookmark bookmark, int line, bool on)
{
    CheckValid(bookmark);
    SetBookmark(line, EBookmarkGroup::Random, on);
    lineAt(line).tag.bookmark = bookmark.GetId() & ((1U << RANDOM_BOOKMARK_SIZE) - 1U);
}

bool Storage::GetRandomBookmark(RandomBookmark bookmark, int& line) const
{
    CheckValid(bookmark);

    const int found = GetRandomBookmarks().GetLine(bookmark);
    if (found == RandomBookmarkArray::NO_LINE) {
        return false;
    }
    line = found;
    return true;
}

// The cache is rebuilt after any change of the text or of its bookmarks (the action id moved).
const RandomBookmarkArray& Storage::GetRandomBookmarks() const
{
    if (m_randomBookmarks.GetActionId() != m_actionSeq) {
        m_randomBookmarks.Reset();
        for (int line = 0; line < GetLineCount(); ++line) {
            RandomBookmark bookmark;
            if (IsRandomBookmarked(line, bookmark)) {
                m_randomBookmarks.SetLine(bookmark, line);
            }
        }
        m_randomBookmarks.SetActionNumber(m_actionSeq);
    }
    return m_randomBookmarks;
}

bool Storage::FindById(LineId id, int& line) const
{
    for (int found = 0; found < GetLineCount(); ++found) {
        if (lineAt(found).tag.id == id.GetId()) {
            line = found;
            return true;
        }
    }
    return false;
}

} // namespace OpenEditor
