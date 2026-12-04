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

#pragma once

#include "MetaDictionary/MetaColumn.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"

#include <map>
#include <memory>
#include <set>
#include <string>

namespace OraMetaDict {

class Dictionary;
class TextOutput;

/// An index cluster or a hash cluster: its key columns, size and storage, followed by its cluster indexes.
class Cluster : public DbObject, public TableStorage {
public:
    using ColumnPtr = std::shared_ptr<Column>;
    using ColContainer = std::map<int, ColumnPtr>;

    explicit Cluster(Dictionary& dictionary) : DbObject(dictionary) {}

    [[nodiscard]] bool IsGrantable() const override { return true; }
    [[nodiscard]] const char* GetTypeStr() const override { return "CLUSTER"; }
    /// Writes the CREATE CLUSTER statement, then the indexes of the cluster. Returns 0.
    int Write(TextOutput& out, const WriteSettings& settings) const override;

    bool m_bIsHash{false};
    std::string m_strSize;
    std::string m_strHashKeys;
    /// The HASH IS expression, empty for the hash function of Oracle.
    std::string m_strHashExpression;
    bool m_bCache{false};

    /// The key columns, by rank.
    ColContainer m_Columns;
    /// Keys of the indexes, as "OWNER.NAME".
    std::set<std::string> m_setIndexes;
};

} // namespace OraMetaDict
