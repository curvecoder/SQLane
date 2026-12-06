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

#pragma once

// The storage and partitioning columns that the table and index loaders read the same way.

#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaStorage.h"

#include <algorithm>
#include <string>
#include <vector>

namespace OraMetaDict {

class DictionaryQuery;

/// The storage columns of a dictionary query; -1 for a column the query does not have.
struct StorageColumns {
    int tablespace{-1};
    int initialExtent{-1};
    int nextExtent{-1};
    int minExtents{-1};
    int maxExtents{-1};
    int pctIncrease{-1};
    int freeLists{-1};
    int freeListGroups{-1};
    int pctFree{-1};
    int pctUsed{-1};
    int iniTrans{-1};
    int maxTrans{-1};
    int bufferPool{-1};
};

/// Reads the storage of a table, an index, a partition or an overflow segment.
void ReadStorage(const DictionaryQuery& cur, const StorageColumns& columns, TableStorage& storage);

/// The DEF_* columns of all_part_tables or all_part_indexes, and the block size of the default tablespace.
struct PartitionDefaultColumns {
    int initialExtent{-1};
    int nextExtent{-1};
    int minExtents{-1};
    int maxExtents{-1};
    int pctIncrease{-1};
    int freeLists{-1};
    int freeListGroups{-1};
    int logging{-1};
    int bufferPool{-1};
    int blockSize{-1};
};

/// Reads the defaults that the partitions of a table or an index take: each column is a number, or DEFAULT
/// when the partitions take the default of their tablespace; the extents are counted in blocks.
void ReadPartitionDefaults(const DictionaryQuery& cur, const PartitionDefaultColumns& columns,
                           TableStorage& storage);

/// RANGE, HASH or LIST; anything else (NONE, NULL) is no partitioning.
[[nodiscard]] PartitioningType ToPartitioningType(const std::string& text);

/// The logging of a partition: NULL and NONE leave it to the table or the index.
void ReadPartitionLogging(const DictionaryQuery& cur, int col, Variable<bool>& logging);

/// The partition named so, or null: the parent of a subpartition.
template <class PartitionPtr>
[[nodiscard]] PartitionPtr FindPartition(const std::vector<PartitionPtr>& partitions, const std::string& name)
{
    const auto found = std::find_if(partitions.begin(), partitions.end(), [&](const PartitionPtr& partition) {
        return partition->m_strName == name;
    });
    return found != partitions.end() ? *found : nullptr;
}

} // namespace OraMetaDict
