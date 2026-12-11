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

#include "SchemaTools/InvalidObjects.h"

#include "HealthCheck/HealthReportWriter.h"
#include "HealthCheck/ScriptTitleWriter.h"
#include "HealthCheck/UserSchemaFilter.h"
#include "MetaDictionary/DictionarySession.h"
#include "Text/SqlNameQuoter.h"

#include <cstddef>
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

void WriteSchema(std::ostream& out, const SchemaObjects& schema)
{
    out << "-- " << schema.owner << ": " << Counted(schema.objects.size(), "object") << " (";
    for (std::size_t i = 0; i < schema.objects.size() && i < ListedObjects; ++i) {
        const auto& object = *schema.objects.at(i);
        out << (i == 0 ? "" : ", ") << object.type << " " << object.name;
    }
    if (schema.objects.size() > ListedObjects) {
        out << ", and " << schema.objects.size() - ListedObjects << " more";
    }
    out << ")\nBEGIN\n    DBMS_UTILITY.COMPILE_SCHEMA(schema => " << Text::QuoteSqlLiteral(schema.owner)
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

std::vector<InvalidObject> ReadInvalidObjects(OraMetaDict::DictionarySession& session)
{
    OraMetaDict::DictionaryQuery query(
        session, "SELECT o.owner, o.object_type, o.object_name FROM dba_objects o WHERE o.status = 'INVALID' "
                 "AND o.object_name NOT LIKE 'BIN$%' AND " +
                     HealthCheck::UserSchemaCondition(session.GetVersion(), "o.owner") +
                     "ORDER BY o.owner, o.object_type, o.object_name");
    query.Execute();
    std::vector<InvalidObject> objects;
    while (query.Fetch()) {
        objects.push_back(InvalidObject{query.ToString(0), query.ToString(1), query.ToString(2)});
    }
    return objects;
}

void WriteRecompileScript(std::ostream& out, const HealthCheck::ReportContext& context,
                          const std::vector<InvalidObject>& objects)
{
    HealthCheck::WriteScriptTitle(out, "Invalid objects", context);
    out << "-- DBMS_UTILITY.COMPILE_SCHEMA compiles the invalid objects of a schema in the order of their "
           "dependencies. It needs the owner of the schema or a DBA.\n"
        << "-- Nothing below has run. Read each block before running it.\n\n";
    if (objects.empty()) {
        out << "-- No object of the user schemas is invalid.\n";
        return;
    }
    const std::vector<SchemaObjects> schemas = BySchema(objects);
    out << "-- " << Counted(objects.size(), "invalid object") << " in " << Counted(schemas.size(), "schema")
        << ".\n";
    for (const SchemaObjects& schema : schemas) {
        WriteSchema(out, schema);
    }
    WriteRemainingQuery(out, schemas);
}

} // namespace SchemaTools
