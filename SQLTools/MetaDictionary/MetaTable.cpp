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

// 17.09.02 bug fix: cluster reengineering fails
// 17.09.02 bug fix: better SQLPlus compatibility
// 09.11.2003 bug fix, quote character in comments for table/view DDL
// 25.02.2007 improvement, partition support
// 2011.09.20 bug fix, IOT tables w/o overflow
// 2011.10.17 bug fix, IOT table has extra PK definition if "No storage for PK,UK" is checked
// 2017-12-31 improvement, DDL reverse engineering handles 12c indentity columns

#include "MetaDictionary/MetaTable.h"

#include "MetaDictionary/DdlText.h"
#include "MetaDictionary/MetaColumn.h"
#include "MetaDictionary/MetaConstraint.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaObjects.h"
#include "MetaDictionary/MetaSequence.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/TextOutput.h"

#include <algorithm>
#include <cstddef>
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace OraMetaDict {

namespace {

constexpr int columnIndent = 2;

// A remark after "--" ends with its line: each line break of the comment becomes a space, or the next line
// of the comment would be read as code.
std::string OnOneLine(std::string_view text)
{
    std::string line;
    line.reserve(text.size());
    for (std::size_t position = 0; position < text.size(); ++position) {
        const char character = text[position];
        if (character == '\r' && position + 1 < text.size() && text[position + 1] == '\n') {
            continue;
        }
        line += character == '\r' || character == '\n' ? ' ' : character;
    }
    return line;
}

void WriteRemark(TextOutput& out, const std::string& comment)
{
    out.Put("-- ");
    out.Put(OnOneLine(comment));
}

// The length of the name as the DDL writes it, quotes included: the alignment of what follows the names
// counts them.
std::size_t WrittenNameLength(const std::string& name)
{
    TextOutputInMEM probe(false, static_cast<int>(name.size()) + 2);
    probe.SafeWriteDBName(name);
    return static_cast<std::size_t>(probe.GetLength());
}

void PutSpaces(TextOutput& out, std::size_t count)
{
    out.Put(std::string(count, ' '));
}

// What follows the data type of a column: the identity clause, or the default value (the expression of a
// virtual column) and the nullability.
std::string ColumnClauses(const Table& table, const TabColumn& column, const WriteSettings& settings)
{
    if (column.m_bIdentity) {
        const Sequence& sequence =
            table.GetDictionary().LookupSequence(table.Owner(), column.m_strSequenceName);
        std::string clause = " GENERATED " + column.m_strIndentityGenerationType + " AS IDENTITY";
        const std::string options = sequence.GetIdentityOptions(settings);
        if (!options.empty()) {
            clause += " (" + options + ")";
        }
        return clause;
    }
    std::string clauses;
    if (column.m_bVirtual) {
        clauses = " AS (" + column.m_strDataDefault + ")";
    } else if (!column.m_strDataDefault.empty()) {
        clauses = " DEFAULT " + column.m_strDataDefault;
    }
    return clauses + (column.m_bNullable ? " NULL" : " NOT NULL");
}

// A column definition split in the parts that are aligned from one column to the next.
struct ColumnLine {
    const TabColumn* column{nullptr};
    std::string type;
    std::string clauses;
};

struct ColumnWidths {
    std::size_t name{0};
    std::size_t type{0};
    // The clauses and the comma that separates the columns.
    std::size_t clauses{0};
};

std::vector<ColumnLine> ColumnLines(const Table& table, const WriteSettings& settings)
{
    std::vector<ColumnLine> lines;
    lines.reserve(table.m_Columns.size());
    for (const auto& entry : table.m_Columns) {
        const TabColumn& column = *entry.second;
        std::string type;
        column.GetSpecString(type, settings);
        lines.push_back({&column, std::move(type), ColumnClauses(table, column, settings)});
    }
    return lines;
}

ColumnWidths Measure(const std::vector<ColumnLine>& lines)
{
    ColumnWidths widths;
    for (std::size_t position = 0; position < lines.size(); ++position) {
        const ColumnLine& line = lines[position];
        const std::size_t comma = position + 1 < lines.size() ? 1 : 0;
        widths.name = std::max(widths.name, WrittenNameLength(line.column->m_strColumnName));
        widths.type = std::max(widths.type, line.type.size());
        widths.clauses = std::max(widths.clauses, line.clauses.size() + comma);
    }
    return widths;
}

void WriteColumns(const Table& table, TextOutput& out, const WriteSettings& settings)
{
    const std::vector<ColumnLine> lines = ColumnLines(table, settings);
    const ColumnWidths widths = Measure(lines);
    // The two spaces after the name and after the type.
    const std::size_t remarkColumn = std::max(widths.name + widths.type + widths.clauses + 2,
                                              static_cast<std::size_t>(std::max(settings.m_CommentsPos, 0)));

    for (std::size_t position = 0; position < lines.size(); ++position) {
        const ColumnLine& line = lines[position];
        out.PutIndent();
        const int start = out.GetPosition();
        out.SafeWriteDBName(line.column->m_strColumnName);
        PutSpaces(out, widths.name + 1 - WrittenNameLength(line.column->m_strColumnName));
        out.Put(line.type);
        PutSpaces(out, widths.type - line.type.size());
        out.Put(line.clauses);

        // The primary key of an index-organized table follows the columns.
        if (position + 1 < lines.size() || table.m_TableType == TableType::Iot) {
            out.Put(",");
        }
        if (settings.m_CommentsAfterColumn && !line.column->m_strComments.empty()) {
            const auto written = static_cast<std::size_t>(out.GetPosition() - start);
            PutSpaces(out, remarkColumn > written ? remarkColumn - written : 0);
            WriteRemark(out, line.column->m_strComments);
        }
        out.NewLine();
    }
}

void WriteTempClause(const Table& table, TextOutput& out)
{
    switch (table.m_TemporaryTableDuration) {
    case TemporaryTableDuration::Transaction:
        out.PutLine("ON COMMIT DELETE ROWS");
        return;
    case TemporaryTableDuration::Session:
        out.PutLine("ON COMMIT PRESERVE ROWS");
        return;
    case TemporaryTableDuration::Unknown:
        break;
    }
    throw std::runtime_error("Temporary table error:\ninvalid duration!");
}

void WriteIotClause(const Table& table, TextOutput& out, const WriteSettings& settings)
{
    const Constraint* primaryKey = table.FindPrimaryKey();
    if (primaryKey == nullptr) {
        throw std::runtime_error("IOT error:\nPK not found!");
    }
    const Index& index = table.GetDictionary().LookupIndex(primaryKey->Owner(), primaryKey->Name());

    out.PutIndent();
    out.Put("ORGANIZATION INDEX");
    const bool overflow = table.m_IOTOverflow_includeColumn > 0;
    if (overflow) {
        const auto column = table.m_Columns.find(table.m_IOTOverflow_includeColumn - 1);
        if (column == table.m_Columns.end()) {
            throw std::runtime_error("IOT error:\ninvalide include column!");
        }
        out.Put(" INCLUDING ");
        out.SafeWriteDBName(column->second->m_strColumnName);
    }
    out.NewLine();

    index.WriteIOTClause(out, settings, overflow);
}

void WriteClusterClause(const Table& table, TextOutput& out)
{
    out.PutIndent();
    out.Put("CLUSTER ");
    out.SafeWriteDBName(table.m_strClusterName);
    out.Put(" (");
    out.NewLine();
    out.WriteColumns(table.m_clusterColumns, columnIndent);
    out.PutLine(")");
}

// "PARTITION BY ..." or "SUBPARTITION BY ...": a list partitioning has a single key column.
void WritePartitioningKey(TextOutput& out, std::string_view keyword, PartitioningType type,
                          const Table::PartKeyColumnContainer& columns)
{
    switch (type) {
    case PartitioningType::Range:
    case PartitioningType::Hash:
        out.PutLine(std::string(keyword) + (type == PartitioningType::Range ? " BY RANGE (" : " BY HASH ("));
        out.WriteColumns(columns, columnIndent, true);
        out.PutLine(")");
        break;
    case PartitioningType::List:
        out.PutIndent();
        out.Put(std::string(keyword) + " BY LIST (");
        out.SafeWriteDBName(columns.empty() ? std::string() : columns.front());
        out.Put(")");
        out.NewLine();
        break;
    case PartitioningType::None:
        break;
    }
}

std::size_t LongestWrittenName(const Table::PartitionContainer& partitions)
{
    return std::accumulate(partitions.begin(), partitions.end(), std::size_t{0},
                           [](std::size_t longest, const Table::PartitionPtr& partition) {
                               return std::max(longest, WrittenNameLength(partition->m_strName));
                           });
}

// Writes the name and, but for a hash partitioning, the values aligned after the longest name.
void WritePartitionName(TextOutput& out, std::string_view keyword, const Partition& partition,
                        std::size_t longestName, PartitioningType type)
{
    out.PutIndent();
    out.Put(std::string(keyword) + " ");
    out.SafeWriteDBName(partition.m_strName);
    if (type == PartitioningType::Hash) {
        return;
    }
    PutSpaces(out, longestName + 1 - WrittenNameLength(partition.m_strName));
    out.Put(type == PartitioningType::Range ? "VALUES LESS THAN (" : "VALUES (");
    out.Put(partition.m_strHighValue);
    out.Put(")");
}

void PutSeparator(TextOutput& out, std::size_t position, std::size_t count)
{
    if (position + 1 < count) {
        out.Put(",");
    }
    out.NewLine();
}

void WriteSubpartitionTemplate(const Table& table, TextOutput& out)
{
    out.PutLine("SUBPARTITION TEMPLATE");
    out.PutLine("(");
    out.MoveIndent(columnIndent);

    const Table::PartitionContainer& templates = table.m_subpartTemplates;
    const std::size_t longestName = LongestWrittenName(templates);
    for (std::size_t position = 0; position < templates.size(); ++position) {
        const Partition& subpartition = *templates[position];
        WritePartitionName(out, "SUBPARTITION", subpartition, longestName, table.m_subpartitioningType);
        if (!subpartition.m_strTablespaceName.IsNull()) {
            out.Put(" TABLESPACE ");
            out.SafeWriteDBName(subpartition.m_strTablespaceName.GetValue());
        }
        PutSeparator(out, position, templates.size());
    }

    out.MoveIndent(-columnIndent);
    out.PutLine(")");
}

// A hash partition and a subpartition give their tablespace only, unless it is the default one of the
// owner.
bool PutsTablespace(const Table& table, const Partition& partition, const WriteSettings& settings)
{
    if (partition.m_strTablespaceName.IsNull()) {
        return false;
    }
    return settings.IsStorageAlways() || settings.m_AlwaysPutTablespace ||
           !isDefaultTablespace(table, partition.m_strTablespaceName.GetValue());
}

void WritePartitionTablespace(const Table& table, TextOutput& out, const Partition& partition,
                              const WriteSettings& settings)
{
    if (PutsTablespace(table, partition, settings)) {
        out.Put(" TABLESPACE ");
        out.SafeWriteDBName(partition.m_strTablespaceName.GetValue());
    }
}

// The storage of a range or list partition goes on the next lines, and only if it differs from the default
// storage, which takes the storage parameters given on the table.
void WritePartitionStorage(const Table& table, TextOutput& out, const Partition& partition,
                           const WriteSettings& settings)
{
    TextOutputInMEM storage(true, 2 * 1024);
    storage.SetLike(out);
    storage.MoveIndent(columnIndent);

    TableStorage defStorage = TableStorage::BuildDefault(table, partition.m_strTablespaceName.GetValue());
    defStorage.CopyNotNulls(table);
    partition.WriteStorage(storage, defStorage, settings);
    storage.TrimRight(" \n\r");

    if (storage.GetLength() > 0) {
        out.NewLine();
        out.Put(std::string(storage.GetData(), static_cast<std::size_t>(storage.GetLength())));
    }
}

bool HasTemplateTablespace(const Table& table, const Partition& model, const Partition& subpartition)
{
    // A template subpartition without a tablespace takes the one of the table.
    const Variable<std::string>& expected =
        model.m_strTablespaceName.IsNull() ? table.m_strTablespaceName : model.m_strTablespaceName;
    return !(expected != subpartition.m_strTablespaceName);
}

// Whether the subpartitions are those the template gives, which the DDL then leaves out; never when the
// settings ask for the tablespaces or the whole storage.
bool MatchesTemplate(const Table& table, const Table::PartitionContainer& subpartitions,
                     const WriteSettings& settings)
{
    if (settings.IsStorageAlways() || settings.m_AlwaysPutTablespace) {
        return false;
    }
    if (subpartitions.size() != table.m_subpartTemplates.size()) {
        return false;
    }
    for (std::size_t position = 0; position < subpartitions.size(); ++position) {
        const Partition& model = *table.m_subpartTemplates[position];
        const Partition& subpartition = *subpartitions[position];
        if (model.m_strHighValue != subpartition.m_strHighValue ||
            !HasTemplateTablespace(table, model, subpartition)) {
            return false;
        }
    }
    return true;
}

void WriteSubpartitions(const Table& table, TextOutput& out, const WriteSettings& settings,
                        const Table::PartitionContainer& subpartitions)
{
    if (MatchesTemplate(table, subpartitions, settings)) {
        return;
    }

    out.NewLine();
    out.MoveIndent(columnIndent);
    out.PutLine("(");
    out.MoveIndent(columnIndent);

    const std::size_t longestName = LongestWrittenName(subpartitions);
    for (std::size_t position = 0; position < subpartitions.size(); ++position) {
        const Partition& subpartition = *subpartitions[position];
        WritePartitionName(out, "SUBPARTITION", subpartition, longestName, table.m_subpartitioningType);
        WritePartitionTablespace(table, out, subpartition, settings);
        PutSeparator(out, position, subpartitions.size());
    }

    out.MoveIndent(-columnIndent);
    out.PutIndent();
    out.Put(")");
    out.MoveIndent(-columnIndent);
}

void WritePartitionList(const Table& table, TextOutput& out, const WriteSettings& settings)
{
    out.PutLine("(");
    out.MoveIndent(columnIndent);

    const std::size_t longestName = LongestWrittenName(table.m_Partitions);
    for (std::size_t position = 0; position < table.m_Partitions.size(); ++position) {
        const Partition& partition = *table.m_Partitions[position];
        WritePartitionName(out, "PARTITION", partition, longestName, table.m_PartitioningType);
        if (table.m_PartitioningType == PartitioningType::Hash) {
            WritePartitionTablespace(table, out, partition, settings);
        } else {
            WritePartitionStorage(table, out, partition, settings);
        }
        if (!partition.m_subpartitions.empty()) {
            WriteSubpartitions(table, out, settings, partition.m_subpartitions);
        }
        PutSeparator(out, position, table.m_Partitions.size());
    }

    out.MoveIndent(-columnIndent);
    out.PutLine(")");
}

void WritePartitions(const Table& table, TextOutput& out, const WriteSettings& settings)
{
    WritePartitioningKey(out, "PARTITION", table.m_PartitioningType, table.m_PartKeyColumns);
    if (!table.m_interval.empty()) {
        out.PutLine("INTERVAL (" + table.m_interval + ")");
    }
    WritePartitioningKey(out, "SUBPARTITION", table.m_subpartitioningType, table.m_subpartKeyColumns);
    if (!table.m_subpartTemplates.empty()) {
        WriteSubpartitionTemplate(table, out);
    }

    WritePartitionList(table, out, settings);

    if (!table.m_bRowMovement.IsNull() && table.m_bRowMovement.GetValue()) {
        out.PutLine("ENABLE ROW MOVEMENT");
    }
}

// The physical clauses after the columns. The SQL*Plus substitution variable (m_StorageSubstitutedClause)
// stands for the storage of the table only: the organization, the cluster and the partitions stay.
void WritePhysicalClauses(const Table& table, TextOutput& out, const WriteSettings& settings)
{
    if (table.m_TableType == TableType::Temporary) {
        WriteTempClause(table, out);
    } else if (!table.m_strClusterName.empty()) {
        WriteClusterClause(table, out);
    } else if (table.m_TableType == TableType::Iot) {
        WriteIotClause(table, out, settings);
    } else {
        if (settings.m_StorageSubstitutedClause) {
            write_substituted_clause(out, table.Name());
        } else {
            table.WriteStorage(out, TableStorage::BuildDefault(table, table.m_strTablespaceName.GetValue()),
                               settings);
        }
        if (table.m_PartitioningType != PartitioningType::None) {
            WritePartitions(table, out, settings);
        }
    }

    if (!table.m_bCache.IsNull() && table.m_bCache.GetValue()) {
        out.PutLine("CACHE");
    }
}

// Whether a constraint of the table is named after the index: its key is then created by the index.
bool BacksConstraint(Dictionary& dictionary, const std::string& indexKey)
{
    try {
        dictionary.LookupConstraint(indexKey);
        return true;
    } catch (const XNotFound&) {
        // The dictionary offers no other test of existence: an index without a constraint of its name is an
        // index of its own, which the table writes.
        return false;
    }
}

} // namespace

void TableBase::WriteIndexes(TextOutput& out, const WriteSettings& settings) const
{
    for (const std::string& key : m_setIndexes) {
        const Index& index = GetDictionary().LookupIndex(key);
        if (index.m_Type == IndexType::IotTop) {
            continue;
        }
        if (settings.m_NoStorageForConstraint || !BacksConstraint(GetDictionary(), key)) {
            index.Write(out, settings);
        }
    }
}

void TableBase::WriteConstraints(TextOutput& out, const WriteSettings& settings, char chType) const
{
    std::vector<const Constraint*> constraints;
    for (const std::string& name : m_setConstraints) {
        const Constraint& constraint = GetDictionary().LookupConstraint(Owner(), name);
        if (!constraint.m_strType.empty() && constraint.m_strType.front() == chType &&
            !constraint.IsNotNullCheck()) {
            constraints.push_back(&constraint);
        }
    }
    std::stable_sort(
        constraints.begin(), constraints.end(),
        [](const Constraint* left, const Constraint* right) { return isWrittenBefore(*left, *right); });

    for (const Constraint* constraint : constraints) {
        constraint->Write(out, settings);
    }
}

void TableBase::WriteTriggers(TextOutput& out, const WriteSettings& settings) const
{
    for (const std::string& key : m_setTriggers) {
        GetDictionary().LookupTrigger(key).Write(out, settings);
    }
}

void Table::WriteDefinition(TextOutput& out, const WriteSettings& settings) const
{
    if (settings.m_GeneratePrompts) {
        out.PutIndent();
        out.Put("PROMPT CREATE TABLE ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
        out.NewLine();
    }

    out.PutIndent();
    out.Put("CREATE");
    if (settings.m_SQLPlusCompatibility) {
        out.Put(" ");
    } else {
        out.NewLine();
        out.PutIndent();
    }
    if (m_TableType == TableType::Temporary) {
        out.Put("GLOBAL TEMPORARY ");
    }
    out.Put("TABLE ");
    out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
    out.Put(" (");
    if (!settings.m_SQLPlusCompatibility && settings.m_CommentsAfterColumn && !m_strComments.empty()) {
        out.Put(" ");
        WriteRemark(out, m_strComments);
    }
    out.NewLine();

    out.MoveIndent(columnIndent);
    WriteColumns(*this, out, settings);
    if (m_TableType == TableType::Iot) {
        WritePrimaryKeyForIOT(out, settings);
    }
    out.MoveIndent(-columnIndent);
    out.PutLine(")");

    out.MoveIndent(columnIndent);
    WritePhysicalClauses(*this, out, settings);
    out.MoveIndent(-columnIndent);

    out.PutLine("/");
    out.NewLine();
}

void Table::WriteComments(TextOutput& out, const WriteSettings& settings) const
{
    if (!m_strComments.empty()) {
        out.PutIndent();
        out.Put("COMMENT ON TABLE ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
        out.Put(" IS ");
        out.WriteSQLString(m_strComments);
        out.Put(settings.m_EndOfShortStatement);
        out.NewLine();
        out.NewLine();
    }

    bool columnComment = false;
    for (const auto& entry : m_Columns) {
        const TabColumn& column = *entry.second;
        if (column.m_strComments.empty()) {
            continue;
        }
        out.PutIndent();
        out.Put("COMMENT ON COLUMN ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
        out.Put(".");
        out.SafeWriteDBName(column.m_strColumnName);
        out.Put(" IS ");
        out.WriteSQLString(column.m_strComments);
        out.Put(settings.m_EndOfShortStatement);
        out.NewLine();
        columnComment = true;
    }
    if (columnComment) {
        out.NewLine();
    }
}

int Table::Write(TextOutput& out, const WriteSettings& settings) const
{
    if (settings.m_TableDefinition) {
        WriteDefinition(out, settings);
    }
    if (settings.m_Indexes) {
        WriteIndexes(out, settings);
    }
    if (settings.m_Constraints) {
        WriteConstraints(out, settings, 'C');
        // The primary key of an index-organized table is written with its columns.
        if (m_TableType != TableType::Iot) {
            WriteConstraints(out, settings, 'P');
        }
        WriteConstraints(out, settings, 'U');
        WriteConstraints(out, settings, 'R');
    }
    if (settings.m_Triggers) {
        WriteTriggers(out, settings);
    }
    if (settings.m_Comments) {
        WriteComments(out, settings);
    }
    return 0;
}

const Constraint* Table::FindPrimaryKey() const
{
    for (const std::string& name : m_setConstraints) {
        const Constraint& constraint = GetDictionary().LookupConstraint(Owner(), name);
        if (!constraint.m_strType.empty() && constraint.m_strType.front() == 'P') {
            return &constraint;
        }
    }
    return nullptr;
}

void Table::WritePrimaryKeyForIOT(TextOutput& out, const WriteSettings& settings) const
{
    if (const Constraint* primaryKey = FindPrimaryKey()) {
        primaryKey->WritePrimaryKeyForIOT(out, settings);
    }
}

} // namespace OraMetaDict
