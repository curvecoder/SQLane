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

// The database diagram, added on 2026-12-08 (roadmap item 4): the tables of a schema, their columns and their
// keys, read from the data dictionary and drawn by Mermaid (erDiagram), which leaves the layout to the
// renderer.

#pragma once

#include "MetaDictionary/DictionarySession.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Diagram {

struct ColumnModel {
    std::string name;
    // As a DBA writes it: VARCHAR2(30), NUMBER(10,2), DATE.
    std::string type;
    bool nullable = true;
};

enum class KeyKind : std::uint8_t { Primary, Unique, Foreign };

struct KeyModel {
    std::string name;
    KeyKind kind = KeyKind::Primary;
    // In the order of the key.
    std::vector<std::string> columns;
    // The table a foreign key refers to; empty for the other keys.
    std::string parentOwner;
    std::string parentTable;
};

struct TableModel {
    std::string name;
    // Empty until the columns are read: only the tables drawn need them.
    std::vector<ColumnModel> columns;
    std::vector<KeyModel> keys;
};

// The tables of one schema, by name.
struct SchemaModel {
    std::string owner;
    std::vector<TableModel> tables;
};

// What the diagram draws: the tables kept, with their columns, and the names of the tables of the schema left
// out of it.
struct DiagramContent {
    SchemaModel model;
    std::vector<std::string> leftOut;
};

// The schema of the session (CURRENT_SCHEMA), which the schema diagram draws.
[[nodiscard]] std::string ReadCurrentSchema(OraMetaDict::DictionarySession& session);

// The tables of the schema with their primary, unique and foreign keys, without their columns. Nested,
// secondary and dropped tables are left out. A server error on a dictionary view propagates.
[[nodiscard]] SchemaModel ReadSchemaKeys(OraMetaDict::DictionarySession& session, const std::string& owner);

// Reads the columns of the table, in the order of the table.
void ReadColumns(OraMetaDict::DictionarySession& session, const std::string& owner, TableModel& table);

// The type of a column as ALL_TAB_COLUMNS describes it, written as in a CREATE TABLE.
[[nodiscard]] std::string FormatColumnType(const std::string& dataType, int length, int precision, int scale,
                                           bool hasPrecision, bool hasScale);

// The names of the selected tables and of the tables of the schema linked to them by a foreign key, either
// way, sorted. A selected name the schema does not hold is dropped.
[[nodiscard]] std::vector<std::string> SelectNeighbours(const SchemaModel& model,
                                                        const std::vector<std::string>& selected);

// The names of the tables kept when the schema has more than `limit`: the most linked by foreign keys first,
// then by name. The result is sorted by name.
[[nodiscard]] std::vector<std::string> SelectMostLinked(const SchemaModel& model, std::size_t limit);

// The diagram of the selected tables and of their neighbours, with their columns.
[[nodiscard]] DiagramContent ReadNeighboursDiagram(OraMetaDict::DictionarySession& session,
                                                   const std::string& owner,
                                                   const std::vector<std::string>& selected);

// The diagram of the whole schema, cut to the `limit` most linked tables.
[[nodiscard]] DiagramContent ReadSchemaDiagram(OraMetaDict::DictionarySession& session,
                                               const std::string& owner, std::size_t limit);

} // namespace Diagram
