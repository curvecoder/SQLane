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

#include <cstring>
#include "Common/OEString.h"
#include "Common/QuickArray.h"

namespace OpenEditor
{
    enum ELineStatus { elsNothing = 0, elsUpdated = 1, elsUpdatedSaved = 2, elsRevertedBevoreSaved = 3 };

    const int STRING_ID_SIZE         = 24;
    const int STRING_STATUS_SIZE     =  2;
    const int BOOKMARK_GROUPS_SIZE   =  2;
    const int RANDOM_BOOKMARK_SIZE   =  4;

    enum EBookmarkGroup { eBmkGroup1 = 0, /*eBmkGroup2, eBmkGroup3,*/ eRandomBmkGroup };

#pragma pack(push, 1)
    struct Tag
    {
        unsigned status   : STRING_STATUS_SIZE;
        unsigned id       : STRING_ID_SIZE;
        unsigned bookmark : RANDOM_BOOKMARK_SIZE;
        unsigned bmkmask  : BOOKMARK_GROUPS_SIZE;
    };

    template <class T>
    class StorageString : public Common::OEString<T>
    {
    public:
        // overflow of 24-bit id is theoretically possible 
        // - we can either expand it to 32-bit integer 
        // - or assign id only on request "GetLineId"
        Tag tag;

        StorageString ();
        StorageString (const StorageString& other);
        void operator = (const StorageString& other);

        ELineStatus get_status () const      { return (ELineStatus)tag.status; }
        void set_status (ELineStatus status) { tag.status = status; }
    };
#pragma pack(pop)

    typedef StorageString<char> StorageStringA;
    typedef Common::QuickArray<StorageStringA> StringArrayA;
    typedef StorageString<wchar_t> StorageStringW;
    typedef Common::QuickArray<StorageStringW> StringArrayW;

    // String inline methods //
    template <class T>
    inline
    StorageString<T>::StorageString ()
    {
        memset(&tag, 0, sizeof(tag));
    }

    template <class T>
    inline
    StorageString<T>::StorageString (const StorageString& other)
    : Common::OEString<T> (other)
    {
        *this = other;
    }

    template <class T>
    inline
    void StorageString<T>::operator = (const StorageString& other)
    {
        Common::OEString<T>::assign(other);
        tag = other.tag;
    }

}
