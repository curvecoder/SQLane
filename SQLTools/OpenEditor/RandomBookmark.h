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

#pragma once

#include "OpenEditor/SequenceId.h"

#include <array>
#include <cassert>
#include <vector>

namespace OpenEditor {

// One of the ten numbered bookmarks. Unlike a plain bookmark, a number marks at most one line, and jumping to
// it needs no search. Storage keeps the number in four bits of the line's tag.
class RandomBookmark {
public:
    static constexpr unsigned char FIRST = 0;
    static constexpr unsigned char LAST = 9;

    RandomBookmark() = default;
    explicit RandomBookmark(unsigned char id) : m_id(id) { assert(Valid()); }

    [[nodiscard]] unsigned char GetId() const { return m_id; }
    // False once incremented past LAST, which is how a loop over every number ends.
    [[nodiscard]] bool Valid() const { return m_id <= LAST; }

    RandomBookmark& operator++()
    {
        ++m_id;
        return *this;
    }

private:
    unsigned char m_id = FIRST;
};

// A numbered bookmark in use and the line it marks.
struct MarkedLine {
    unsigned char id;
    int line;
};

// The line of each numbered bookmark, gathered from the line tags. Storage rebuilds it when the stamp it was
// built at is no longer its own, so that reading the ten numbers does not scan the text each time.
class RandomBookmarkArray {
public:
    static constexpr int NO_LINE = -1;

    RandomBookmarkArray() { Reset(); }
    ~RandomBookmarkArray() = default;
    RandomBookmarkArray(const RandomBookmarkArray&) = delete;
    RandomBookmarkArray& operator=(const RandomBookmarkArray&) = delete;
    RandomBookmarkArray(RandomBookmarkArray&&) = delete;
    RandomBookmarkArray& operator=(RandomBookmarkArray&&) = delete;

    [[nodiscard]] int GetLine(RandomBookmark bookmark) const
    {
        return bookmark.Valid() ? m_lines.at(bookmark.GetId()) : NO_LINE;
    }

    void SetLine(RandomBookmark bookmark, int line)
    {
        if (bookmark.Valid()) {
            m_lines.at(bookmark.GetId()) = line;
        }
    }

    // The numbers in use, in increasing order: what a workspace or the recent file list saves so that every
    // bookmark comes back when the file is opened again.
    [[nodiscard]] std::vector<MarkedLine> GetMarkedLines() const
    {
        std::vector<MarkedLine> marked;
        for (RandomBookmark bookmark; bookmark.Valid(); ++bookmark) {
            const int line = GetLine(bookmark);
            if (line != NO_LINE) {
                marked.push_back(MarkedLine{bookmark.GetId(), line});
            }
        }
        return marked;
    }

    [[nodiscard]] const SequenceId& GetActionId() const { return m_actionId; }
    void SetActionNumber(const SequenceId& stamp) { m_actionId = stamp; }

    // Forgets the lines, not the stamp: the caller sets it once the array is filled again.
    void Reset() { m_lines.fill(NO_LINE); }

private:
    SequenceId m_actionId;
    std::array<int, RandomBookmark::LAST + 1> m_lines{};
};

} // namespace OpenEditor
