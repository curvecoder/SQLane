/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2004 Aleksey Kochetov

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

#include "MetaDictionary/PartitionReader.h"

#include "MetaDictionary/DictionarySession.h"
#include "MetaDictionary/Loader.h"
#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaStorage.h"

#include <optional>
#include <string>

namespace OraMetaDict {

namespace {

void SetWhenGiven(Variable<int>& value, std::optional<int> number)
{
    if (number.has_value()) {
        value.Set(*number);
    }
}

// FREELISTS and FREELIST GROUPS at 0 mean that the partitions take the default of their tablespace.
void SetWhenNotZero(Variable<int>& value, std::optional<int> number)
{
    if (number.has_value() && *number != 0) {
        value.Set(*number);
    }
}

void SetInBlocks(Variable<int>& value, std::optional<int> blocks, int blockSize)
{
    if (blocks.has_value()) {
        value.Set(*blocks * blockSize);
    }
}

} // namespace

void ReadStorage(const DictionaryQuery& cur, const StorageColumns& columns, TableStorage& storage)
{
    Loader::Read(cur, columns.tablespace, storage.m_strTablespaceName);
    Loader::Read(cur, columns.initialExtent, storage.m_nInitialExtent);
    Loader::Read(cur, columns.nextExtent, storage.m_nNextExtent);
    Loader::Read(cur, columns.minExtents, storage.m_nMinExtents);
    Loader::Read(cur, columns.maxExtents, storage.m_nMaxExtents);
    Loader::Read(cur, columns.pctIncrease, storage.m_nPctIncrease);
    Loader::Read(cur, columns.freeLists, storage.m_nFreeLists);
    Loader::Read(cur, columns.freeListGroups, storage.m_nFreeListGroups);
    Loader::Read(cur, columns.pctFree, storage.m_nPctFree);
    if (columns.pctUsed >= 0) {
        Loader::Read(cur, columns.pctUsed, storage.m_nPctUsed);
    }
    Loader::Read(cur, columns.iniTrans, storage.m_nIniTrans);
    Loader::Read(cur, columns.maxTrans, storage.m_nMaxTrans);
    Loader::Read(cur, columns.bufferPool, storage.m_strBufferPool);
}

void ReadPartitionDefaults(const DictionaryQuery& cur, const PartitionDefaultColumns& columns,
                           TableStorage& storage)
{
    if (!cur.IsNull(columns.blockSize)) {
        const int blockSize = cur.ToInt(columns.blockSize);
        SetInBlocks(storage.m_nInitialExtent, Loader::ReadPartitionDefault(cur, columns.initialExtent),
                    blockSize);
        SetInBlocks(storage.m_nNextExtent, Loader::ReadPartitionDefault(cur, columns.nextExtent), blockSize);
    }
    SetWhenGiven(storage.m_nMinExtents, Loader::ReadPartitionDefault(cur, columns.minExtents));
    SetWhenGiven(storage.m_nMaxExtents, Loader::ReadPartitionDefault(cur, columns.maxExtents));
    SetWhenGiven(storage.m_nPctIncrease, Loader::ReadPartitionDefault(cur, columns.pctIncrease));
    SetWhenNotZero(storage.m_nFreeLists, Loader::ReadPartitionDefault(cur, columns.freeLists));
    SetWhenNotZero(storage.m_nFreeListGroups, Loader::ReadPartitionDefault(cur, columns.freeListGroups));

    // 'NONE', 'YES', 'NO', 'UNKNOWN'
    const std::string logging = cur.ToString(columns.logging);
    if (!cur.IsNull(columns.logging) && logging != "NONE" && logging != "UNKNOWN") {
        storage.m_bLogging.Set(Loader::IsYes(logging));
    }
    //  DEFAULT, KEEP, RECYCLE
    const std::string bufferPool = cur.ToString(columns.bufferPool);
    if (!cur.IsNull(columns.bufferPool) && bufferPool != "DEFAULT") {
        storage.m_strBufferPool.Set(bufferPool);
    }
}

PartitioningType ToPartitioningType(const std::string& text)
{
    if (text == "RANGE") {
        return PartitioningType::Range;
    }
    if (text == "HASH") {
        return PartitioningType::Hash;
    }
    if (text == "LIST") {
        return PartitioningType::List;
    }
    return PartitioningType::None;
}

void ReadPartitionLogging(const DictionaryQuery& cur, int col, Variable<bool>& logging)
{
    const std::string text = cur.ToString(col);
    if (!text.empty() && text != "NONE") {
        logging.Set(Loader::IsYes(text));
    }
}

} // namespace OraMetaDict
