/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2004 Aleksey
 * Kochetov

    This program is free software; you can redistribute it and/or modify
    it under the terms
 * of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the
 * License, or
    (at your option) any later version.

    This program is distributed in the hope that it
 * will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should
 * have received a copy of the GNU General Public License
    along with this program; if not, write to the
 * Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
*/

#include "Diagram/SchemaDiagram.h"

#include "MetaDictionary/DictionarySession.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace Diagram {

namespace {

// The types whose declaration states a length: CHAR_LENGTH for the character types, DATA_LENGTH for the
// others.
bool HasLength(const std::string& dataType)
{
    static const std::set<std::string> types{"CHAR", "VARCHAR2", "NCHAR", "NVARCHAR2", "RAW", "UROWID"};
    return types.count(dataType) != 0;
}

std::string NumberType(int precision, int scale, bool hasPrecision, bool hasScale)
{
    if (!hasPrecision) {
        if (!hasScale) {
            return "NUMBER";
        }
        return scale == 0 ? "INTEGER" : "NUMBER(*," + std::to_string(scale) + ")";
    }
    if (hasScale && scale != 0) {
        return "NUMBER(" + std::to_string(precision) + "," + std::to_string(scale) + ")";
    }
    return "NUMBER(" + std::to_string(precision) + ")";
}

KeyKind KindOf(const std::string& constraintType)
{
    if (constraintType == "P") {
        return KeyKind::Primary;
    }
    return constraintType == "U" ? KeyKind::Unique : KeyKind::Foreign;
}

TableModel* FindTable(SchemaModel& model, const std::string& name)
{
    const auto found = std::find_if(model.tables.begin(), model.tables.end(),
                                    [&name](const TableModel& table) { return table.name == name; });
    return found == model.tables.end() ? nullptr : &*found;
}

bool HasTable(const SchemaModel& model, const std::string& name)
{
    return std::any_of(model.tables.begin(), model.tables.end(),
                       [&name](const TableModel& table) { return table.name == name; });
}

// A foreign key whose parent is a table of the same schema.
bool LinksWithinSchema(const SchemaModel& model, const KeyModel& key)
{
    return key.kind == KeyKind::Foreign && key.parentOwner == model.owner;
}

void AddKeyColumn(TableModel& table, const OraMetaDict::DictionaryQuery& query)
{
    const std::string name = query.ToString(1);
    if (table.keys.empty() || table.keys.back().name != name) {
        KeyModel key;
        key.name = name;
        key.kind = KindOf(query.ToString(2));
        key.parentOwner = query.ToString(4);
        key.parentTable = query.ToString(5);
        // A foreign key whose parent the account cannot see cannot be drawn.
        if (key.kind == KeyKind::Foreign && key.parentTable.empty()) {
            return;
        }
        table.keys.push_back(key);
    }
    table.keys.back().columns.push_back(query.ToString(3));
}

// The tables named, with their columns, and the other tables of the schema, by name.
DiagramContent ReadKept(OraMetaDict::DictionarySession& session, const SchemaModel& model,
                        const std::vector<std::string>& names)
{
    DiagramContent content;
    content.model.owner = model.owner;
    for (const TableModel& table : model.tables) {
        if (std::binary_search(names.begin(), names.end(), table.name)) {
            content.model.tables.push_back(table);
            ReadColumns(session, model.owner, content.model.tables.back());
        } else {
            content.leftOut.push_back(table.name);
        }
    }
    return content;
}

} // namespace

std::string ReadCurrentSchema(OraMetaDict::DictionarySession& session)
{
    OraMetaDict::DictionaryQuery query(session, "SELECT SYS_CONTEXT('USERENV', 'CURRENT_SCHEMA') FROM dual");
    query.Execute();
    return query.Fetch() ? query.ToString(0) : std::string();
}

SchemaModel ReadSchemaKeys(OraMetaDict::DictionarySession& session, const std::string& owner)
{
    SchemaModel model;
    model.owner = owner;

    OraMetaDict::DictionaryQuery tables(
        session,
        "SELECT table_name FROM all_tables WHERE owner = :owner AND nested = 'NO' AND secondary = 'N' "
        "AND dropped = 'NO' AND (iot_type IS NULL OR iot_type = 'IOT') ORDER BY table_name");
    tables.Bind(":owner", owner);
    tables.Execute();
    while (tables.Fetch()) {
        TableModel table;
        table.name = tables.ToString(0);
        model.tables.push_back(table);
    }

    OraMetaDict::DictionaryQuery keys(
        session,
        "SELECT c.table_name, c.constraint_name, c.constraint_type, cc.column_name, c.r_owner, "
        "r.table_name FROM all_constraints c "
        "JOIN all_cons_columns cc ON cc.owner = c.owner AND cc.constraint_name = c.constraint_name "
        "AND cc.table_name = c.table_name "
        "LEFT JOIN all_constraints r ON r.owner = c.r_owner AND r.constraint_name = c.r_constraint_name "
        "WHERE c.owner = :owner AND c.constraint_type IN ('P', 'U', 'R') AND c.table_name NOT LIKE "
        "'BIN$%' ORDER BY c.table_name, c.constraint_name, cc.position");
    keys.Bind(":owner", owner);
    keys.Execute();
    while (keys.Fetch()) {
        // The constraints of a table the first query left out (a nested table, for one) are skipped.
        if (TableModel* table = FindTable(model, keys.ToString(0))) {
            AddKeyColumn(*table, keys);
        }
    }
    return model;
}

void ReadColumns(OraMetaDict::DictionarySession& session, const std::string& owner, TableModel& table)
{
    OraMetaDict::DictionaryQuery query(
        session,
        "SELECT column_name, data_type, data_length, data_precision, data_scale, char_length, nullable "
        "FROM all_tab_columns WHERE owner = :owner AND table_name = :name ORDER BY column_id");
    query.Bind(":owner", owner);
    query.Bind(":name", table.name);
    query.Execute();
    table.columns.clear();
    while (query.Fetch()) {
        ColumnModel column;
        column.name = query.ToString(0);
        const int charLength = query.ToInt(5);
        column.type = FormatColumnType(query.ToString(1), charLength > 0 ? charLength : query.ToInt(2),
                                       query.ToInt(3), query.ToInt(4), !query.IsNull(3), !query.IsNull(4));
        column.nullable = query.ToString(6) != "N";
        table.columns.push_back(column);
    }
}

std::string FormatColumnType(const std::string& dataType, int length, int precision, int scale,
                             bool hasPrecision, bool hasScale)
{
    if (dataType == "NUMBER") {
        return NumberType(precision, scale, hasPrecision, hasScale);
    }
    if (dataType == "FLOAT") {
        return hasPrecision ? "FLOAT(" + std::to_string(precision) + ")" : dataType;
    }
    if (HasLength(dataType)) {
        return dataType + "(" + std::to_string(length) + ")";
    }
    return dataType;
}

std::vector<std::string> SelectNeighbours(const SchemaModel& model, const std::vector<std::string>& selected)
{
    const std::set<std::string> wanted(selected.begin(), selected.end());
    std::set<std::string> chosen;
    for (const TableModel& table : model.tables) {
        if (wanted.count(table.name) != 0) {
            chosen.insert(table.name);
        }
        for (const KeyModel& key : table.keys) {
            if (!LinksWithinSchema(model, key) || !HasTable(model, key.parentTable)) {
                continue;
            }
            if (wanted.count(table.name) != 0) {
                chosen.insert(key.parentTable);
            }
            if (wanted.count(key.parentTable) != 0) {
                chosen.insert(table.name);
            }
        }
    }
    return {chosen.begin(), chosen.end()};
}

std::vector<std::string> SelectMostLinked(const SchemaModel& model, std::size_t limit)
{
    std::map<std::string, int> links;
    for (const TableModel& table : model.tables) {
        links[table.name];
        for (const KeyModel& key : table.keys) {
            if (key.kind != KeyKind::Foreign) {
                continue;
            }
            ++links[table.name];
            // A key referring to its own table is one link, already counted.
            if (LinksWithinSchema(model, key) && key.parentTable != table.name &&
                HasTable(model, key.parentTable)) {
                ++links[key.parentTable];
            }
        }
    }
    std::vector<std::string> names;
    names.reserve(links.size());
    std::transform(links.begin(), links.end(), std::back_inserter(names),
                   [](const auto& entry) { return entry.first; });
    // Stable on names already sorted: tables with as many links stay in the order of their names.
    std::stable_sort(names.begin(), names.end(), [&links](const std::string& left, const std::string& right) {
        return links.at(left) > links.at(right);
    });
    if (names.size() > limit) {
        names.resize(limit);
    }
    std::sort(names.begin(), names.end());
    return names;
}

DiagramContent ReadNeighboursDiagram(OraMetaDict::DictionarySession& session, const std::string& owner,
                                     const std::vector<std::string>& selected)
{
    const SchemaModel model = ReadSchemaKeys(session, owner);
    DiagramContent content = ReadKept(session, model, SelectNeighbours(model, selected));
    // The other tables of the schema were never meant to be drawn.
    content.leftOut.clear();
    return content;
}

DiagramContent ReadSchemaDiagram(OraMetaDict::DictionarySession& session, const std::string& owner,
                                 std::size_t limit)
{
    const SchemaModel model = ReadSchemaKeys(session, owner);
    return ReadKept(session, model, SelectMostLinked(model, limit));
}

} // namespace Diagram
