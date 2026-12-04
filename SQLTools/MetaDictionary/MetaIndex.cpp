/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2015,2017 Aleksey Kochetov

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
// 14.06.2005 B#1191426 - Invalid COMPRESS index generation (tMk).
// 25.02.2007 improvement, partition support
// 2011.09.20 bug fix, IOT tables w/o overflow
// 2011.09.20 bug fix, default storage parameters for a partitioned index
// 18.12.2016 DDL reverse engineering incrorrectly handles function-base indexes with quoted columns

#include "MetaDictionary/MetaIndex.h"

#include "MetaDictionary/DdlText.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/TextOutput.h"

#include <algorithm>
#include <cstddef>
#include <map>
#include <numeric>
#include <string>

namespace OraMetaDict {

namespace {

constexpr int columnIndent = 2;

// The default storage of the index: that of its tablespace, with the INITRANS of an index.
TableStorage IndexDefaultStorage(const Index& index)
{
    TableStorage defStorage = TableStorage::BuildDefault(index, index.m_strTablespaceName.GetValue());
    defStorage.m_nIniTrans.SetDefault(2);
    return defStorage;
}

const char* KindKeyword(const Index& index)
{
    if (index.m_Type == IndexType::Bitmap || index.m_Type == IndexType::FunctionBasedBitmap) {
        return "BITMAP ";
    }
    if (index.m_Type != IndexType::Cluster && index.m_bUniqueness) {
        return "UNIQUE ";
    }
    return "";
}

// Whether each column, by rank, is quoted when needed: an expression is written as it is.
std::map<int, bool> QuotedColumns(const Index& index)
{
    std::map<int, bool> quoted;
    const int count = static_cast<int>(index.m_Columns.size());
    for (int rank = 0; rank < count; ++rank) {
        quoted[rank] = index.m_isExpression.count(rank) == 0;
    }
    return quoted;
}

void WriteOnClause(const Index& index, TextOutput& out, const WriteSettings& settings)
{
    out.PutIndent();
    out.Put("ON ");
    if (index.m_Type == IndexType::Cluster) {
        out.Put("CLUSTER ");
        out.PutOwnerAndName(index.m_strTableOwner, index.m_strTableName, settings.m_ShemaName);
        out.NewLine();
        return;
    }
    out.PutOwnerAndName(index.m_strTableOwner, index.m_strTableName, settings.m_ShemaName);
    out.Put(" (");
    out.NewLine();
    out.WriteColumns(index.m_Columns, columnIndent, QuotedColumns(index));
    out.PutLine(")");
}

void WriteDomainClause(const Index& index, TextOutput& out, const WriteSettings& settings)
{
    out.PutIndent();
    out.Put("INDEXTYPE IS ");
    out.PutOwnerAndName(index.m_strDomainOwner, index.m_strDomain,
                        settings.m_ShemaName || index.Owner() != index.m_strDomainOwner);
    out.NewLine();

    if (!index.m_strDomainParams.empty()) {
        out.MoveIndent(2);
        out.PutLine("PARAMETERS('" + index.m_strDomainParams + "')");
        out.MoveIndent(-2);
    }
}

// Oracle compresses every key column of a non-unique index by default, all but the last of a unique one.
bool HasDefaultPrefixLength(const Index& index)
{
    const int columns = static_cast<int>(index.m_Columns.size());
    return index.m_nCompressionPrefixLength == (index.m_bUniqueness ? columns - 1 : columns);
}

// Length of the longest partition name as written, quotes included, to align the VALUES clauses after the
// names.
std::size_t LongestName(const IndexPartition::PartitionContainer& partitions)
{
    return std::accumulate(partitions.begin(), partitions.end(), std::size_t{0},
                           [](std::size_t longest, const IndexPartition::PartitionPtr& partition) {
                               return std::max(longest, WrittenDBNameLength(partition->m_strName));
                           });
}

void WriteValues(TextOutput& out, const IndexPartition& partition, std::size_t longestName,
                 PartitioningType type)
{
    out.Put(std::string(longestName + 1 - WrittenDBNameLength(partition.m_strName), ' '));
    out.Put(type == PartitioningType::Range ? "VALUES LESS THAN (" : "VALUES (");
    out.Put(partition.m_strHighValue);
    out.Put(")");
}

void WritePartitioningHeader(const Index& index, TextOutput& out)
{
    if (index.m_bLocal && index.m_Type != IndexType::IotTop) {
        out.PutLine("LOCAL (");
        return;
    }
    out.PutIndent();
    if (index.m_Type != IndexType::IotTop) {
        out.Put("GLOBAL ");
    }
    switch (index.m_PartitioningType) {
    case PartitioningType::Range:
    case PartitioningType::Hash:
        out.Put(index.m_PartitioningType == PartitioningType::Range ? "PARTITION BY RANGE ("
                                                                    : "PARTITION BY HASH (");
        out.NewLine();
        out.WriteColumns(index.m_PartKeyColumns, columnIndent, true);
        out.PutLine(")");
        break;
    case PartitioningType::List:
        out.Put("PARTITION BY LIST (");
        out.SafeWriteDBName(index.m_PartKeyColumns.empty() ? std::string() : index.m_PartKeyColumns.front());
        out.Put(")");
        out.NewLine();
        break;
    case PartitioningType::None:
        break;
    }
    out.PutLine("(");
}

bool PutsSubpartitionTablespace(const Index& index, const IndexPartition& subpartition,
                                const WriteSettings& settings)
{
    if (subpartition.m_strTablespaceName.IsNull()) {
        return false;
    }
    return settings.IsStorageAlways() || settings.m_AlwaysPutTablespace ||
           !isDefaultTablespace(index, subpartition.m_strTablespaceName.GetValue());
}

// The subpartitions, without their storage: only their tablespace.
void WriteSubpartitions(const Index& index, TextOutput& out, const WriteSettings& settings,
                        const IndexPartition::PartitionContainer& subpartitions)
{
    out.MoveIndent(2);
    out.PutLine("(");
    out.MoveIndent(2);

    const std::size_t longestName = LongestName(subpartitions);
    const bool withValues = !index.m_bLocal && index.m_subpartitioningType != PartitioningType::Hash;
    for (std::size_t position = 0; position < subpartitions.size(); ++position) {
        const IndexPartition& subpartition = *subpartitions[position];
        out.PutIndent();
        out.Put("SUBPARTITION ");
        out.SafeWriteDBName(subpartition.m_strName);
        if (withValues) {
            WriteValues(out, subpartition, longestName, index.m_subpartitioningType);
        }
        if (PutsSubpartitionTablespace(index, subpartition, settings)) {
            out.Put(" TABLESPACE ");
            out.SafeWriteDBName(subpartition.m_strTablespaceName.GetValue());
        }
        if (position + 1 < subpartitions.size()) {
            out.Put(",");
        }
        out.NewLine();
    }

    out.MoveIndent(-2);
    out.PutIndent();
    out.Put(")");
    out.MoveIndent(-2);
}

// The overflow segment of a partition of an index-organized table, written only if it has a parameter.
void WriteOverflowPartition(const Index& index, TextOutput& out, const WriteSettings& settings,
                            std::size_t position)
{
    TextOutputInMEM overflow(true, 2 * 1024);
    overflow.SetLike(out);

    const TableStorage& storage = *index.m_IOTOverflowPartitions.at(position);
    TableStorage defStorage = TableStorage::BuildDefault(index, storage.m_strTablespaceName.GetValue());
    defStorage.CopyNotNulls(index.m_IOTOverflowPartitionDefaultStrorage);

    overflow.MoveIndent(2);
    storage.WriteStorage(overflow, defStorage, settings);
    overflow.MoveIndent(-2);

    if (overflow.GetLength() > 0) {
        out.PutLine("OVERFLOW");
        out.Put(overflow.GetData(), overflow.GetLength());
    }
}

// The storage, overflow and subpartitions of a partition, built apart: they go on the lines after the name
// of the partition only if there is any.
void WritePartitionBody(const Index& index, TextOutput& out, const WriteSettings& settings,
                        std::size_t position)
{
    TextOutputInMEM body(true, 2 * 1024);
    body.SetLike(out);

    const IndexPartition& partition = *index.m_Partitions.at(position);
    TableStorage defStorage = TableStorage::BuildDefault(index, partition.m_strTablespaceName.GetValue());
    defStorage.CopyNotNulls(index); // the defaults set on the index level

    body.MoveIndent(2);
    partition.WriteStorage(body, defStorage, settings);
    body.MoveIndent(-2);

    if (index.m_Type == IndexType::IotTop && !index.m_IOTOverflowPartitions.empty()) {
        WriteOverflowPartition(index, body, settings, position);
    }
    if (!partition.m_subpartitions.empty()) {
        WriteSubpartitions(index, body, settings, partition.m_subpartitions);
    }

    body.TrimRight(" \n\r");
    if (body.GetLength() > 0) {
        out.NewLine();
        out.Put(body.GetData(), body.GetLength());
    }
}

void WriteIndexPartitions(const Index& index, TextOutput& out, const WriteSettings& settings)
{
    WritePartitioningHeader(index, out);
    out.MoveIndent(2);

    const Index::PartitionContainer& partitions = index.m_Partitions;
    const std::size_t longestName = LongestName(partitions);
    // A local index takes the bounds of the table partitions; a hash partition has none.
    const bool withValues = (!index.m_bLocal || index.m_Type == IndexType::IotTop) &&
                            index.m_PartitioningType != PartitioningType::Hash;
    for (std::size_t position = 0; position < partitions.size(); ++position) {
        const IndexPartition& partition = *partitions[position];
        out.PutIndent();
        out.Put("PARTITION ");
        out.SafeWriteDBName(partition.m_strName);
        if (withValues) {
            WriteValues(out, partition, longestName, index.m_PartitioningType);
        }
        WritePartitionBody(index, out, settings, position);
        if (position + 1 < partitions.size()) {
            out.Put(",");
        }
        out.NewLine();
    }

    out.MoveIndent(-2);
    out.PutLine(")");
}

// PCTTHRESHOLD right-aligned on three characters, as the original writer did with "%3d".
void WriteThreshold(const Index& index, TextOutput& out, const WriteSettings& settings)
{
    constexpr int defaultThreshold = 50;
    constexpr std::size_t width = 3;
    if (!settings.IsStorageAlways() && index.m_IOTOverflow_PCTThreshold == defaultThreshold) {
        return;
    }
    std::string value = std::to_string(index.m_IOTOverflow_PCTThreshold);
    if (value.size() < width) {
        value.insert(0, width - value.size(), ' ');
    }
    out.PutLine("PCTTHRESHOLD " + value);
}

} // namespace

int Index::Write(TextOutput& out, const WriteSettings& settings) const
{
    const bool putOwner = settings.m_ShemaName || Owner() != m_strTableOwner;
    if (settings.m_GeneratePrompts) {
        out.PutIndent();
        out.Put("PROMPT CREATE INDEX ");
        out.PutOwnerAndName(Owner(), Name(), putOwner);
        out.NewLine();
    }

    out.PutIndent();
    out.Put("CREATE ");
    out.Put(KindKeyword(*this));
    out.Put("INDEX ");
    out.PutOwnerAndName(Owner(), Name(), putOwner);
    out.NewLine();

    out.MoveIndent(2);
    WriteOnClause(*this, out, settings);
    if (m_Type == IndexType::Domain) {
        WriteDomainClause(*this, out, settings);
    } else {
        WriteIndexParams(out, settings);
    }
    out.MoveIndent(-2);

    out.PutLine("/");
    out.NewLine();
    return 0;
}

void Index::WriteIndexParams(TextOutput& out, const WriteSettings& settings, bool skipParallel) const
{
    if (m_bReverse) {
        out.PutLine("REVERSE");
    }

    if (!m_bTemporary) {
        const TableStorage defStorage = IndexDefaultStorage(*this);
        if (skipParallel) {
            TableStorage storage = static_cast<const TableStorage&>(*this);
            storage.m_nDegree.SetNull();
            storage.m_nInstances.SetNull();
            storage.WriteStorage(out, defStorage, settings);
        } else {
            WriteStorage(out, defStorage, settings);
        }

        WriteCompress(out, settings);

        if (m_PartitioningType != PartitioningType::None) {
            WriteIndexPartitions(*this, out, settings);
        }
    }

    if (settings.m_StorageSubstitutedClause) {
        write_substituted_clause(out, Name());
    }
}

void Index::WriteCompress(TextOutput& out, const WriteSettings& settings) const
{
    if (!m_bIndexCompression) {
        return;
    }
    out.PutIndent();
    out.Put("COMPRESS");
    if (settings.IsStorageAlways() || !HasDefaultPrefixLength(*this)) {
        out.Put(" " + std::to_string(m_nCompressionPrefixLength));
    }
    out.NewLine();
}

void Index::WriteIOTClause(TextOutput& out, const WriteSettings& settings, bool overflow) const
{
    const bool partitioned = m_PartitioningType != PartitioningType::None;

    out.MoveIndent(2);
    if (settings.m_StorageSubstitutedClause) {
        // The segment of this index holds the rows of the table: the variable is named after the table.
        write_substituted_clause(out, m_strTableName);
    } else {
        WriteStorage(out, IndexDefaultStorage(*this), settings);
    }
    WriteCompress(out, settings);
    out.MoveIndent(-2);

    if (overflow) {
        WriteThreshold(*this, out, settings);
        out.PutLine("OVERFLOW ");

        // A partitioned table gives the overflow storage of each partition with the partitions.
        const TableStorage& overflowStorage =
            partitioned ? m_IOTOverflowPartitionDefaultStrorage : m_IOTOverflow_Storage;
        const TableStorage defStorage = BuildDefault(*this, overflowStorage.m_strTablespaceName.GetValue());
        out.MoveIndent(2);
        overflowStorage.WriteStorage(out, defStorage, settings);
        out.MoveIndent(-2);
    }

    if (partitioned) {
        WriteIndexPartitions(*this, out, settings);
    }
}

} // namespace OraMetaDict
