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

// 17.09.2002 bug fix: cluster reengineering fails
// 25.02.2007 improvement, partition support

#pragma once

#include "MetaDictionary/MetaColumn.h"
#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"

#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace OraMetaDict {

class Constraint;
class Dictionary;
class TextOutput;

/// What a table holds in common with the other objects that have indexes, constraints and triggers: its
/// cluster, its comment and the keys of those objects in the dictionary.
class TableBase : public DbObject, public TableStorage {
public:
    explicit TableBase(Dictionary& dictionary) : DbObject(dictionary) {}

    /// Writes the indexes of the table, except the index that holds the rows of an index-organized table
    /// and, unless the settings ask for it (m_NoStorageForConstraint), the indexes of its constraints.
    void WriteIndexes(TextOutput& out, const WriteSettings& settings) const;
    /// Writes the constraints of the type ('C', 'P', 'U' or 'R'), the generated ones first, then by name;
    /// the NOT NULL checks are left to the column definitions.
    void WriteConstraints(TextOutput& out, const WriteSettings& settings, char chType) const;
    void WriteTriggers(TextOutput& out, const WriteSettings& settings) const;

    std::string m_strClusterName;
    std::string m_strComments;
    Variable<bool> m_bCache;

    /// Keys of the constraints, by name within the owner of the table.
    std::set<std::string> m_setConstraints;
    /// Keys of the indexes and the triggers, as "OWNER.NAME".
    std::set<std::string> m_setIndexes;
    std::set<std::string> m_setTriggers;

    /// The columns of the cluster key, by rank.
    std::map<int, std::string> m_clusterColumns;
};

/// The kind of a table. IotOverflow is the overflow segment of an index-organized table, which Oracle
/// creates with it.
enum class TableType : std::uint8_t { Normal, Temporary, Iot, IotOverflow };

/// Whether a global temporary table keeps its rows until the end of the transaction or of the session.
enum class TemporaryTableDuration : std::uint8_t { Unknown, Transaction, Session };

/// A table: heap, global temporary, index-organized, clustered or partitioned.
class Table : public TableBase {
public:
    using ColumnPtr = std::shared_ptr<TabColumn>;
    using ColumnContainer = std::map<int, ColumnPtr>;
    using PartKeyColumnContainer = std::vector<std::string>;
    using PartitionPtr = std::shared_ptr<Partition>;
    using PartitionContainer = std::vector<PartitionPtr>;

    explicit Table(Dictionary& dictionary) : TableBase(dictionary) {}

    /// Writes the CREATE TABLE statement. Throws std::runtime_error for a temporary table without a known
    /// duration, an index-organized table without a primary key or with an overflow column it does not
    /// have.
    void WriteDefinition(TextOutput& out, const WriteSettings& settings) const;
    /// Writes the COMMENT ON statements of the table and its columns.
    void WriteComments(TextOutput& out, const WriteSettings& settings) const;
    /// Writes the primary key clause that an index-organized table puts among its columns, if it has one.
    void WritePrimaryKeyForIOT(TextOutput& out, const WriteSettings& settings) const;
    /// The primary key of the table, or nullptr.
    [[nodiscard]] const Constraint* FindPrimaryKey() const;

    [[nodiscard]] bool IsGrantable() const override { return true; }
    [[nodiscard]] const char* GetTypeStr() const override { return "TABLE"; }
    [[nodiscard]] bool IsGenerated() const override { return m_TableType == TableType::IotOverflow; }
    /// Writes what the settings ask for: definition, indexes, constraints, triggers, then comments.
    int Write(TextOutput& out, const WriteSettings& settings) const override;

    TableType m_TableType{TableType::Normal};
    TemporaryTableDuration m_TemporaryTableDuration{TemporaryTableDuration::Unknown};

    ColumnContainer m_Columns;

    /// Rank, from 1, of the first column that goes to the overflow segment of an index-organized table;
    /// 0 for none.
    int m_IOTOverflow_includeColumn{0};

    PartitioningType m_PartitioningType{PartitioningType::None};
    PartKeyColumnContainer m_PartKeyColumns;
    PartitionContainer m_Partitions;
    PartitioningType m_subpartitioningType{PartitioningType::None};
    PartKeyColumnContainer m_subpartKeyColumns;
    PartitionContainer m_subpartTemplates;

    Variable<bool> m_bRowMovement;
    /// The INTERVAL of a range partitioning.
    std::string m_interval;
};

} // namespace OraMetaDict
