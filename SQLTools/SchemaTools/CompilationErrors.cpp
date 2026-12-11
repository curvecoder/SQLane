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

#include "SchemaTools/CompilationErrors.h"

#include "MetaDictionary/DictionarySession.h"
#include "OCI8/ServerVersion.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace SchemaTools {

namespace {

// The columns of the outcome query.
constexpr int TypeColumn = 0;
constexpr int StatusColumn = 1;
constexpr int LineColumn = 2;
constexpr int PositionColumn = 3;
constexpr int TextColumn = 4;

// ALL_ERRORS.ATTRIBUTE came with 10g; before it, the view held only errors.
std::string OutcomeQuery(OCI8::EServerVersion version)
{
    const std::string errorsOnly = version >= OCI8::esvServer10X ? "AND e.attribute = 'ERROR' " : "";
    return "SELECT o.object_type, o.status, e.line, e.position, e.text FROM all_objects o "
           "LEFT JOIN all_errors e ON e.owner = o.owner AND e.name = o.object_name AND e.type = "
           "o.object_type " +
           errorsOnly +
           "WHERE o.owner = NVL(:owner, SYS_CONTEXT('USERENV', 'CURRENT_SCHEMA')) AND o.object_name = :name "
           "AND o.object_type IN (:type, :body) "
           "ORDER BY o.object_type, e.sequence";
}

// ALTER PACKAGE and ALTER TYPE compile the body with the specification.
std::string BodyType(const std::string& type)
{
    return type == "PACKAGE" || type == "TYPE" ? type + " BODY" : type;
}

} // namespace

CompilationOutcome ReadCompilationOutcome(OraMetaDict::DictionarySession& session,
                                          const CompiledObject& object)
{
    OraMetaDict::DictionaryQuery query(session, OutcomeQuery(session.GetVersion()));
    query.Bind(":owner", object.owner);
    query.Bind(":name", object.name);
    query.Bind(":type", object.type);
    query.Bind(":body", BodyType(object.type));
    query.Execute();

    CompilationOutcome outcome{object, false, {}};
    bool found = false;
    bool allValid = true;
    while (query.Fetch()) {
        found = true;
        allValid = allValid && query.ToString(StatusColumn) == "VALID";
        if (query.IsNull(LineColumn)) {
            continue;
        }
        outcome.errors.push_back(CompilationError{query.ToString(TypeColumn), query.ToInt(LineColumn),
                                                  query.ToInt(PositionColumn), query.ToString(TextColumn)});
    }
    outcome.valid = found && allValid;
    return outcome;
}

std::string ErrorPlace(const CompilationError& error)
{
    if (error.line <= 0) {
        return {};
    }
    return "line " + std::to_string(error.line) + ", column " + std::to_string(error.position);
}

std::string SummarizeOutcomes(const std::vector<CompilationOutcome>& outcomes)
{
    const auto invalid = static_cast<std::size_t>(std::count_if(
        outcomes.begin(), outcomes.end(), [](const CompilationOutcome& outcome) { return !outcome.valid; }));
    if (invalid == 0) {
        return outcomes.size() == 1
                   ? "The compiled object is valid."
                   : "The " + std::to_string(outcomes.size()) + " compiled objects are valid.";
    }
    return std::to_string(invalid) + " of " + std::to_string(outcomes.size()) + " compiled objects " +
           (invalid == 1 ? "is" : "are") + " still invalid.";
}

} // namespace SchemaTools
