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

#include "Diagram/DiagramReportWriter.h"

#include "Diagram/SchemaDiagram.h"
#include "HealthCheck/HealthReportWriter.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <ostream>
#include <set>
#include <string>
#include <vector>

namespace Diagram {

namespace {

// Past this many names, the list of the tables left out stops: the reader wanted the diagram, not the list.
constexpr std::size_t ListedLeftOut = 100;

bool IsWordCharacter(char character)
{
    const auto code = static_cast<unsigned char>(character);
    const bool ascii = code < 0x80U;
    return !ascii || (std::isalnum(code) != 0) ||
           std::string("_-()[].,").find(character) != std::string::npos;
}

bool StartsWord(char character)
{
    const auto code = static_cast<unsigned char>(character);
    return code >= 0x80U || (std::isalpha(code) != 0) || character == '_';
}

bool IsKeyMark(const std::string& word)
{
    std::string upper = word;
    std::transform(upper.begin(), upper.end(), upper.begin(), [](char character) {
        return static_cast<char>(std::toupper(static_cast<unsigned char>(character)));
    });
    return upper == "PK" || upper == "FK" || upper == "UK";
}

bool HasKeyOn(const TableModel& table, KeyKind kind, const std::string& column)
{
    return std::any_of(table.keys.begin(), table.keys.end(), [kind, &column](const KeyModel& key) {
        return key.kind == kind &&
               std::find(key.columns.begin(), key.columns.end(), column) != key.columns.end();
    });
}

std::string KeyMarks(const TableModel& table, const std::string& column)
{
    std::string marks;
    const auto add = [&marks](const char* mark) { marks += (marks.empty() ? "" : ", ") + std::string(mark); };
    if (HasKeyOn(table, KeyKind::Primary, column)) {
        add("PK");
    }
    if (HasKeyOn(table, KeyKind::Foreign, column)) {
        add("FK");
    }
    if (HasKeyOn(table, KeyKind::Unique, column)) {
        add("UK");
    }
    return marks;
}

bool IsMandatory(const TableModel& table, const std::string& column)
{
    return std::any_of(table.columns.begin(), table.columns.end(), [&column](const ColumnModel& model) {
        return model.name == column && !model.nullable;
    });
}

std::string EntityName(const std::string& owner, const std::string& table, const SchemaModel& model)
{
    return owner == model.owner ? table : owner + "." + table;
}

void WriteEntity(std::ostream& out, const TableModel& table)
{
    out << "    \"" << MermaidName(table.name) << "\"";
    if (table.columns.empty()) {
        out << "\n";
        return;
    }
    out << " {\n";
    for (const ColumnModel& column : table.columns) {
        out << "        " << MermaidWord(column.type) << " " << MermaidWord(column.name);
        const std::string marks = KeyMarks(table, column.name);
        if (!marks.empty()) {
            out << " " << marks;
        }
        if (!column.nullable && !HasKeyOn(table, KeyKind::Primary, column.name)) {
            out << " \"NOT NULL\"";
        }
        out << "\n";
    }
    out << "    }\n";
}

// The parent end is "exactly one" when every column of the key is mandatory; the child end is "zero or one"
// when a primary or unique key of the child holds the same columns. The line is solid when the key is part of
// the primary key of the child (an identifying relationship), dashed otherwise.
void WriteLink(std::ostream& out, const SchemaModel& model, const TableModel& table, const KeyModel& key)
{
    const std::set<std::string> columns(key.columns.begin(), key.columns.end());
    const bool mandatory =
        std::all_of(key.columns.begin(), key.columns.end(),
                    [&table](const std::string& column) { return IsMandatory(table, column); });
    const bool identifying =
        std::all_of(key.columns.begin(), key.columns.end(), [&table](const std::string& column) {
            return HasKeyOn(table, KeyKind::Primary, column);
        });
    const bool oneToOne =
        std::any_of(table.keys.begin(), table.keys.end(), [&columns](const KeyModel& other) {
            return other.kind != KeyKind::Foreign &&
                   std::set<std::string>(other.columns.begin(), other.columns.end()) == columns;
        });
    out << "    \"" << MermaidName(EntityName(key.parentOwner, key.parentTable, model)) << "\" "
        << (mandatory ? "||" : "|o") << (identifying ? "--" : "..") << (oneToOne ? "o|" : "o{") << " \""
        << MermaidName(table.name) << "\" : \"" << MermaidName(key.name) << "\"\n";
}

// True when a link goes to a table drawn without its columns: another schema, or a table left out.
bool LinksOutside(const DiagramContent& content)
{
    return std::any_of(
        content.model.tables.begin(), content.model.tables.end(), [&content](const TableModel& table) {
            return std::any_of(table.keys.begin(), table.keys.end(), [&content](const KeyModel& key) {
                const auto& tables = content.model.tables;
                return key.kind == KeyKind::Foreign &&
                       (key.parentOwner != content.model.owner ||
                        std::none_of(tables.begin(), tables.end(), [&key](const TableModel& drawn) {
                            return drawn.name == key.parentTable;
                        }));
            });
        });
}

void WriteLeftOut(std::ostream& out, const std::vector<std::string>& leftOut)
{
    if (leftOut.empty()) {
        return;
    }
    out << "\n"
        << leftOut.size() << (leftOut.size() == 1 ? " table of the schema is" : " tables of the schema are")
        << " left out of the diagram, the least linked: ";
    const std::size_t listed = std::min(leftOut.size(), ListedLeftOut);
    for (std::size_t index = 0; index < listed; ++index) {
        out << (index == 0 ? "" : ", ") << leftOut.at(index);
    }
    if (listed < leftOut.size()) {
        out << ", and " << leftOut.size() - listed << " more";
    }
    out << ".\n";
}

} // namespace

std::string MermaidWord(const std::string& text)
{
    std::string word = text;
    std::replace_if(
        word.begin(), word.end(), [](char character) { return !IsWordCharacter(character); }, '_');
    if (word.empty() || !StartsWord(word.front())) {
        word.insert(word.begin(), '_');
    }
    if (IsKeyMark(word)) {
        word += '_';
    }
    return word;
}

std::string MermaidName(const std::string& text)
{
    std::string name = text;
    std::replace_if(
        name.begin(), name.end(),
        [](char character) {
            const auto code = static_cast<unsigned char>(character);
            return code < 0x20U || character == '"' || character == '%' || character == '\\';
        },
        '_');
    return name;
}

void WriteDiagramReport(std::ostream& out, const HealthCheck::ReportContext& context,
                        const std::string& subject, const DiagramContent& content)
{
    out << "# Diagram: " << subject << "\n\nGenerated on " << context.generatedAt << " by " << context.product
        << ", database " << context.database << " (" << context.version;
    if (!context.container.empty()) {
        out << ", container " << context.container;
    }
    out << "), account " << context.account << ".\n\n";
    if (content.model.tables.empty()) {
        out << "The schema " << content.model.owner << " has no table.\n";
        return;
    }

    out << "```mermaid\nerDiagram\n";
    for (const TableModel& table : content.model.tables) {
        WriteEntity(out, table);
    }
    for (const TableModel& table : content.model.tables) {
        for (const KeyModel& key : table.keys) {
            if (key.kind == KeyKind::Foreign) {
                WriteLink(out, content.model, table, key);
            }
        }
    }
    out << "```\n";
    if (LinksOutside(content)) {
        out << "\nA table of another schema, or not drawn here, appears by name only, without its columns.\n";
    }
    WriteLeftOut(out, content.leftOut);
}

} // namespace Diagram
