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

#include "Common/OEString.h"
#include "Containers/QuickArray.h"

#include <cstdint>

namespace OpenEditor {

// The change marker of a line in the gutter: changed since it was loaded, changed and saved, or brought back
// by an undo past the last save.
enum class ELineStatus : std::uint8_t { Nothing = 0, Updated = 1, UpdatedSaved = 2, RevertedBeforeSaved = 3 };

// Widths of the fields of Tag, in bits: together they fill one 32-bit word.
constexpr int STRING_ID_SIZE = 24;
constexpr int STRING_STATUS_SIZE = 2;
constexpr int BOOKMARK_GROUPS_SIZE = 2;
constexpr int RANDOM_BOOKMARK_SIZE = 4;

// Bookmark groups, one bit each in Tag::bmkmask: the toggled bookmarks, and the numbered ones
// (RandomBookmark).
enum class EBookmarkGroup : std::uint8_t { Group1 = 0, Random = 1 };

// The index of a group in the per-group counters, and its bit in Tag::bmkmask.
constexpr int BookmarkGroupIndex(EBookmarkGroup group) noexcept
{
    return static_cast<int>(group);
}

constexpr unsigned BookmarkGroupBit(EBookmarkGroup group) noexcept
{
    return 1U << static_cast<unsigned>(group);
}

// What the editor keeps beside the text of a line, packed in four bytes because there is one per line.
struct Tag {
    unsigned status : STRING_STATUS_SIZE;
    // A 24-bit id can overflow after 16 million new lines in one session; the id would then have to grow to
    // 32 bits or be assigned on request only (GetLineId).
    unsigned id : STRING_ID_SIZE;
    unsigned bookmark : RANDOM_BOOKMARK_SIZE;
    unsigned bmkmask : BOOKMARK_GROUPS_SIZE;
};

// A line of the editor's storage: its text and its tag. Copies share the text (Common::OEString).
template <class T> class StorageString : public Common::OEString<T> {
public:
    Tag tag{};

    [[nodiscard]] ELineStatus get_status() const noexcept { return static_cast<ELineStatus>(tag.status); }
    void set_status(ELineStatus status) noexcept
    {
        // Every status fits in the two bits of the field; the mask lets the compiler see it.
        tag.status = static_cast<unsigned>(status) & ((1U << STRING_STATUS_SIZE) - 1U);
    }
};

using StorageStringA = StorageString<char>;
using StringArrayA = Containers::QuickArray<StorageStringA>;
using StorageStringW = StorageString<wchar_t>;
using StringArrayW = Containers::QuickArray<StorageStringW>;

} // namespace OpenEditor
