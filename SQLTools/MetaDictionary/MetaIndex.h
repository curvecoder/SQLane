/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2015 Aleksey Kochetov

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

// 03.08.2003 improvement, domain index support
// 25.02.2007 improvement, partition support

#pragma once

#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace OraMetaDict {

class Dictionary;
class TextOutput;

/// How a table or an index is partitioned, or its partitions subpartitioned.
enum class PartitioningType : std::uint8_t { None, Range, List, Hash };

/// A partition or a subpartition of an index.
class IndexPartition : public IndexStorage {
public:
    using PartitionPtr = std::shared_ptr<IndexPartition>;
    using PartitionContainer = std::vector<PartitionPtr>;

    IndexPartition() = default;
    IndexPartition(const IndexPartition&) = delete;
    IndexPartition& operator=(const IndexPartition&) = delete;
    IndexPartition(IndexPartition&&) = delete;
    IndexPartition& operator=(IndexPartition&&) = delete;
    ~IndexPartition() = default;

    PartitionContainer m_subpartitions;
    std::string m_strName;
    std::string m_strHighValue;
};

/// The kind of an index, from the INDEX_TYPE column of ALL_INDEXES. IotTop is the index that holds the rows
/// of an index-organized table.
enum class IndexType : std::uint8_t {
    Normal,
    Bitmap,
    Cluster,
    FunctionBased,
    FunctionBasedBitmap,
    IotTop,
    Domain
};

/// An index of a table or a cluster. The index of an index-organized table writes its storage, overflow and
/// partitions in the CREATE TABLE statement of the table (WriteIOTClause).
class Index : public DbObject, public IndexStorage {
public:
    using PartKeyColumnContainer = std::vector<std::string>;
    using PartitionPtr = std::shared_ptr<IndexPartition>;
    using PartitionContainer = std::vector<PartitionPtr>;
    using IOTOverflowStoragePtr = std::shared_ptr<TableStorage>;
    using IOTOverflowStorageContainer = std::vector<IOTOverflowStoragePtr>;

    explicit Index(Dictionary& dictionary) : DbObject(dictionary) {}

    [[nodiscard]] const char* GetTypeStr() const override { return "INDEX"; }
    [[nodiscard]] bool IsGenerated() const override { return m_bGenerated; }
    int Write(TextOutput& out, const WriteSettings& settings) const override;

    /// Writes REVERSE, the storage that differs from the default, COMPRESS and the partitions; without
    /// PARALLEL for the USING INDEX clause of a constraint, which does not accept it (skipParallel).
    void WriteIndexParams(TextOutput& out, const WriteSettings& settings, bool skipParallel = false) const;
    /// Writes COMPRESS, with the prefix length only if it is not the one Oracle takes by default.
    void WriteCompress(TextOutput& out, const WriteSettings& settings) const;
    /// Writes the storage (the substitution variable of the table if the settings ask for it), COMPRESS,
    /// PCTTHRESHOLD and OVERFLOW (if the table has an overflow segment) and the partitions of an
    /// index-organized table.
    void WriteIOTClause(TextOutput& out, const WriteSettings& settings, bool overflow) const;

    std::string m_strTableOwner;
    /// The table or, for a cluster index, the cluster.
    std::string m_strTableName;

    std::string m_strDomainOwner;
    std::string m_strDomain;
    std::string m_strDomainParams;

    IndexType m_Type{IndexType::Normal};
    bool m_bUniqueness{false};
    bool m_bTemporary{false};
    bool m_bGenerated{false};
    bool m_bReverse{false};
    bool m_bIndexCompression{false};

    /// The columns by position, or the expressions of a function-based index.
    std::map<int, std::string> m_Columns;
    /// The ranks of the columns that are expressions: they are written unquoted.
    std::map<int, bool> m_isExpression;

    TableStorage m_IOTOverflow_Storage;
    int m_IOTOverflow_PCTThreshold{0};

    PartitioningType m_PartitioningType{PartitioningType::None};
    PartKeyColumnContainer m_PartKeyColumns;
    PartitionContainer m_Partitions;
    PartitioningType m_subpartitioningType{PartitioningType::None};
    /// The INTERVAL of a range partitioning.
    std::string m_interval;

    /// The overflow segment of each partition of an index-organized table, in the order of m_Partitions.
    IOTOverflowStorageContainer m_IOTOverflowPartitions;
    TableStorage m_IOTOverflowPartitionDefaultStrorage;

    bool m_bLocal{false};
};

} // namespace OraMetaDict
