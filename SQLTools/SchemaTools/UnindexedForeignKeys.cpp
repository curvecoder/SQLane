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

#include "SchemaTools/UnindexedForeignKeys.h"

#include "HealthCheck/UserSchemaFilter.h"
#include "MetaDictionary/DictionarySession.h"
#include "OCI8/ServerVersion.h"
#include "ReportScope/ReportScope.h"
#include "ReportScope/ScopePreview.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace SchemaTools {

namespace {

// Names of 128 bytes came with 12.2, which the server version does not tell apart from 12.1.
constexpr std::size_t ShortNameLength = 30;
constexpr std::size_t LongNameLength = 128;
constexpr const char* IndexSuffix = "_IX";

std::string ForeignKeyQuery(OCI8::EServerVersion version, const ReportScope::SqlCondition& scope)
{
    return "SELECT c.owner, c.constraint_name, c.table_name, p.owner, p.table_name, cc.column_name, "
           "TO_CHAR(t.num_rows) "
           "FROM dba_constraints c "
           "JOIN dba_cons_columns cc ON cc.owner = c.owner AND cc.constraint_name = c.constraint_name "
           "JOIN dba_constraints p ON p.owner = c.r_owner AND p.constraint_name = c.r_constraint_name "
           "LEFT JOIN dba_tables t ON t.owner = c.owner AND t.table_name = c.table_name "
           "WHERE c.constraint_type = 'R' AND c.status = 'ENABLED' AND c.table_name NOT LIKE 'BIN$%' AND " +
           HealthCheck::UserSchemaCondition(version, "c.owner") + ReportScope::ConditionClause("AND", scope) +
           "ORDER BY c.owner, c.table_name, c.constraint_name, cc.position";
}

// The columns of the indexes of the tables that have a foreign key, index by index in column order.
std::string IndexQuery(OCI8::EServerVersion version, const ReportScope::SqlCondition& scope)
{
    return "SELECT ic.table_owner, ic.table_name, ic.index_owner, ic.index_name, ic.column_name "
           "FROM dba_ind_columns ic WHERE (ic.table_owner, ic.table_name) IN "
           "(SELECT c.owner, c.table_name FROM dba_constraints c WHERE c.constraint_type = 'R' AND "
           "c.status = 'ENABLED' AND " +
           HealthCheck::UserSchemaCondition(version, "c.owner") + ReportScope::ConditionClause("AND", scope) +
           ") ORDER BY ic.table_owner, ic.table_name, ic.index_owner, ic.index_name, ic.column_position";
}

struct TableIndex {
    std::string owner;
    std::string table;
    std::string key; // index owner and name, which tell one index from the next row's
    std::vector<std::string> columns;
};

std::vector<TableIndex> ReadIndexes(OraMetaDict::DictionarySession& session, OCI8::EServerVersion version,
                                    const ReportScope::SqlCondition& scope)
{
    std::vector<TableIndex> indexes;
    OraMetaDict::DictionaryQuery query(session, IndexQuery(version, scope));
    ReportScope::BindCondition(query, scope);
    query.Execute();
    while (query.Fetch()) {
        const std::string key = query.ToString(2) + "." + query.ToString(3);
        if (indexes.empty() || indexes.back().key != key) {
            indexes.push_back(TableIndex{query.ToString(0), query.ToString(1), key, {}});
        }
        indexes.back().columns.push_back(query.ToString(4));
    }
    return indexes;
}

std::string IndexName(const std::string& constraintName, OCI8::EServerVersion version)
{
    const std::size_t longest = version >= OCI8::esvServer19X ? LongNameLength : ShortNameLength;
    const std::string suffix = IndexSuffix;
    return constraintName.substr(0, longest - suffix.size()) + suffix;
}

std::vector<UnindexedForeignKey> ReadForeignKeys(OraMetaDict::DictionarySession& session,
                                                 OCI8::EServerVersion version,
                                                 const ReportScope::SqlCondition& scope)
{
    std::vector<UnindexedForeignKey> keys;
    OraMetaDict::DictionaryQuery query(session, ForeignKeyQuery(version, scope));
    ReportScope::BindCondition(query, scope);
    query.Execute();
    while (query.Fetch()) {
        const std::string owner = query.ToString(0);
        const std::string constraintName = query.ToString(1);
        if (keys.empty() || keys.back().owner != owner || keys.back().constraintName != constraintName) {
            UnindexedForeignKey key;
            key.owner = owner;
            key.constraintName = constraintName;
            key.table = query.ToString(2);
            key.parentOwner = query.ToString(3);
            key.parentTable = query.ToString(4);
            key.childRows = query.IsNull(6) ? -1 : std::stoll(query.ToString(6));
            key.indexName = IndexName(constraintName, version);
            keys.push_back(std::move(key));
        }
        keys.back().columns.push_back(query.ToString(5));
    }
    return keys;
}

// Whether the first columns of the index, as many as the key has, are the columns of the key.
bool Covers(const TableIndex& index, const UnindexedForeignKey& key)
{
    if (index.owner != key.owner || index.table != key.table || index.columns.size() < key.columns.size()) {
        return false;
    }
    const auto leadingEnd = index.columns.begin() + static_cast<std::ptrdiff_t>(key.columns.size());
    return std::is_permutation(index.columns.begin(), leadingEnd, key.columns.begin(), key.columns.end());
}

} // namespace

std::vector<UnindexedForeignKey> ReadUnindexedForeignKeys(OraMetaDict::DictionarySession& session,
                                                          const ReportScope::Scope& scope)
{
    const OCI8::EServerVersion version = session.GetVersion();
    // The key and the indexes are those of the child table, which the scope names.
    const ReportScope::SqlCondition where =
        ReportScope::ScopeCondition(scope, ReportScope::ScopeColumns{"c.owner", "c.table_name", "", ""});
    std::vector<UnindexedForeignKey> keys = ReadForeignKeys(session, version, where);
    const std::vector<TableIndex> indexes = ReadIndexes(session, version, where);

    keys.erase(std::remove_if(keys.begin(), keys.end(),
                              [&indexes](const UnindexedForeignKey& key) {
                                  return std::any_of(
                                      indexes.begin(), indexes.end(),
                                      [&key](const TableIndex& index) { return Covers(index, key); });
                              }),
               keys.end());
    std::stable_sort(keys.begin(), keys.end(),
                     [](const UnindexedForeignKey& left, const UnindexedForeignKey& right) {
                         return left.childRows > right.childRows;
                     });
    return keys;
}

} // namespace SchemaTools
