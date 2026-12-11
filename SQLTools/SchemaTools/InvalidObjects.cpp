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

#include "SchemaTools/InvalidObjects.h"

#include "HealthCheck/HealthReportWriter.h"
#include "HealthCheck/ScriptTitleWriter.h"
#include "MetaDictionary/DictionarySession.h"
#include "OCI8/ServerVersion.h"
#include "ReportScope/ReportScope.h"
#include "ReportScope/ScopePreview.h"
#include "ReportScope/ScopeTarget.h"
#include "SchemaTools/CompilationErrors.h"
#include "Text/SqlNameQuoter.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace SchemaTools {

namespace {

// A comment line lists at most this many objects of a schema, then counts the rest.
constexpr std::size_t ListedObjects = 10;

std::string Counted(std::size_t count, const std::string& noun)
{
    return std::to_string(count) + " " + noun + (count == 1 ? "" : "s");
}

struct SchemaObjects {
    std::string owner;
    std::vector<const InvalidObject*> objects;
};

std::vector<SchemaObjects> BySchema(const std::vector<InvalidObject>& objects)
{
    std::vector<SchemaObjects> schemas;
    for (const InvalidObject& object : objects) {
        if (schemas.empty() || schemas.back().owner != object.owner) {
            schemas.push_back(SchemaObjects{object.owner, {}});
        }
        schemas.back().objects.push_back(&object);
    }
    return schemas;
}

// A message of DBA_ERRORS may span lines; a comment holds one.
std::string OneLine(std::string text)
{
    std::replace(text.begin(), text.end(), '\n', ' ');
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    return text;
}

void WriteFirstError(std::ostream& out, const InvalidObject& object)
{
    if (!object.firstError.has_value()) {
        return;
    }
    const std::string place = ErrorPlace(*object.firstError);
    out << "--   " << object.type << " " << object.name << (place.empty() ? "" : ", " + place) << ": "
        << OneLine(object.firstError->text);
    if (object.errorCount > 1) {
        out << " (and " << Counted(static_cast<std::size_t>(object.errorCount) - 1, "more error") << ")";
    }
    out << "\n";
}

// The statement that compiles one object: a body is compiled through its package or type, and a Java class is
// resolved rather than compiled.
std::string AlterStatement(const InvalidObject& object)
{
    const std::string name = Text::QualifySqlName(object.owner, object.name);
    if (object.type == "PACKAGE BODY") {
        return "ALTER PACKAGE " + name + " COMPILE BODY;";
    }
    if (object.type == "TYPE BODY") {
        return "ALTER TYPE " + name + " COMPILE BODY;";
    }
    if (object.type == "JAVA CLASS") {
        return "ALTER JAVA CLASS " + name + " RESOLVE;";
    }
    return "ALTER " + object.type + " " + name + " COMPILE;";
}

void WriteSchema(std::ostream& out, const SchemaObjects& schema, RecompileUnit unit)
{
    out << "-- " << schema.owner << ": " << Counted(schema.objects.size(), "object") << " (";
    for (std::size_t i = 0; i < schema.objects.size() && i < ListedObjects; ++i) {
        const auto& object = *schema.objects.at(i);
        out << (i == 0 ? "" : ", ") << object.type << " " << object.name;
    }
    if (schema.objects.size() > ListedObjects) {
        out << ", and " << schema.objects.size() - ListedObjects << " more";
    }
    out << ")\n";
    for (std::size_t i = 0; i < schema.objects.size() && i < ListedObjects; ++i) {
        WriteFirstError(out, *schema.objects.at(i));
    }
    if (unit == RecompileUnit::Object) {
        for (const InvalidObject* object : schema.objects) {
            out << AlterStatement(*object) << "\n";
        }
        return;
    }
    out << "BEGIN\n    DBMS_UTILITY.COMPILE_SCHEMA(schema => " << Text::QuoteSqlLiteral(schema.owner)
        << ", compile_all => FALSE);\nEND;\n/\n";
}

void WriteRemainingQuery(std::ostream& out, const std::vector<SchemaObjects>& schemas)
{
    out << "\n-- The objects still invalid afterwards; each has an error to fix, which its compilation "
           "shows.\n"
        << "SELECT owner, object_type, object_name FROM dba_objects WHERE status = 'INVALID' AND owner IN (";
    for (std::size_t i = 0; i < schemas.size(); ++i) {
        out << (i == 0 ? "" : ", ") << Text::QuoteSqlLiteral(schemas.at(i).owner);
    }
    out << ") ORDER BY owner, object_type, object_name;\n";
}

} // namespace

std::vector<InvalidObject> ReadInvalidObjects(OraMetaDict::DictionarySession& session,
                                              const ReportScope::Scope& scope)
{
    const OCI8::EServerVersion version = session.GetVersion();
    // DBA_ERRORS.ATTRIBUTE came with 10g; before it, the view held only errors.
    const std::string errorsOnly = version >= OCI8::esvServer10X ? "AND e.attribute = 'ERROR' " : "";
    // The condition of the scope dialog's preview, so that the preview shows the objects the script takes.
    const ReportScope::SqlCondition where = ReportScope::ScopeWhere(
        ReportScope::DefineTarget(ReportScope::ScopeTarget::InvalidObjects, version), scope);
    OraMetaDict::DictionaryQuery query(
        session,
        "SELECT o.owner, o.object_type, o.object_name, e.line, e.position, e.text FROM dba_objects o "
        "LEFT JOIN dba_errors e ON e.owner = o.owner AND e.name = o.object_name "
        "AND e.type = o.object_type " +
            errorsOnly + "WHERE " + where.text +
            " ORDER BY o.owner, o.object_type, o.object_name, e.sequence");
    ReportScope::BindCondition(query, where);
    query.Execute();
    std::vector<InvalidObject> objects;
    while (query.Fetch()) {
        const InvalidObject read{query.ToString(0), query.ToString(1), query.ToString(2), std::nullopt, 0};
        if (objects.empty() || objects.back().owner != read.owner || objects.back().type != read.type ||
            objects.back().name != read.name) {
            objects.push_back(read);
        }
        if (query.IsNull(3)) {
            continue;
        }
        InvalidObject& object = objects.back();
        if (!object.firstError.has_value()) {
            object.firstError =
                CompilationError{object.type, query.ToInt(3), query.ToInt(4), query.ToString(5)};
        }
        ++object.errorCount;
    }
    return objects;
}

RecompileUnit RecompileUnitFor(const ReportScope::Scope& scope)
{
    const bool someObjects =
        !scope.objects.empty() || !scope.excludedObjects.empty() || !scope.objectTypes.empty();
    return someObjects ? RecompileUnit::Object : RecompileUnit::Schema;
}

void WriteRecompileScript(std::ostream& out, const HealthCheck::ReportContext& context,
                          const std::vector<InvalidObject>& objects, RecompileUnit unit)
{
    HealthCheck::WriteScriptTitle(out, "Invalid objects", context);
    if (unit == RecompileUnit::Object) {
        out << "-- Each object of the scope is compiled alone, in the order of its name: one compiled before "
               "an "
               "object it depends on stays invalid, and a second run compiles it. It needs the owner of the "
               "object or a DBA.\n";
    } else {
        out << "-- DBMS_UTILITY.COMPILE_SCHEMA compiles the invalid objects of a schema in the order of "
               "their "
               "dependencies. It needs the owner of the schema or a DBA.\n";
    }
    out << "-- Nothing below has run. Read each block before running it.\n\n";
    if (objects.empty()) {
        out << (context.scope.empty() ? "-- No object of the user schemas is invalid.\n"
                                      : "-- No object within the scope is invalid.\n");
        return;
    }
    const std::vector<SchemaObjects> schemas = BySchema(objects);
    out << "-- " << Counted(objects.size(), "invalid object") << " in " << Counted(schemas.size(), "schema")
        << ".\n";
    for (const SchemaObjects& schema : schemas) {
        WriteSchema(out, schema, unit);
    }
    WriteRemainingQuery(out, schemas);
}

} // namespace SchemaTools
