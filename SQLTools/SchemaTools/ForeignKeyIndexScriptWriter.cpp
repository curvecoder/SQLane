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

#include "SchemaTools/ForeignKeyIndexScriptWriter.h"

#include "HealthCheck/HealthReportWriter.h"
#include "HealthCheck/ScriptTitleWriter.h"
#include "SchemaTools/UnindexedForeignKeys.h"
#include "Text/SqlNameQuoter.h"

#include <ostream>
#include <string>
#include <vector>

namespace SchemaTools {

namespace {

std::string Joined(const std::vector<std::string>& names, bool quoted)
{
    std::string text;
    for (const std::string& name : names) {
        if (!text.empty()) {
            text += ", ";
        }
        text += quoted ? Text::QuoteSqlName(name) : name;
    }
    return text;
}

void WriteKey(std::ostream& out, const UnindexedForeignKey& key)
{
    out << "-- " << key.owner << "." << key.table << " (";
    if (key.childRows < 0) {
        out << "no statistics";
    } else {
        out << key.childRows << (key.childRows == 1 ? " row" : " rows");
    }
    // A comment goes on its own line: SQL*Plus reads a comment after the semicolon as part of the statement.
    out << "): " << key.constraintName << " (" << Joined(key.columns, false) << ") references "
        << key.parentOwner << "." << key.parentTable << "\n"
        << "CREATE INDEX " << Text::QualifySqlName(key.owner, key.indexName) << " ON "
        << Text::QualifySqlName(key.owner, key.table) << " (" << Joined(key.columns, true) << ");\n";
}

} // namespace

void WriteForeignKeyIndexScript(std::ostream& out, const HealthCheck::ReportContext& context,
                                const std::vector<UnindexedForeignKey>& keys)
{
    HealthCheck::WriteScriptTitle(out, "Unindexed foreign keys", context);
    out << "-- Without an index on its columns, a foreign key makes each delete or key update in the parent "
           "table lock the whole child table and scan it.\n"
        << "-- Nothing below has run. Read each statement before running it. CREATE INDEX blocks the writes "
           "to "
           "the table while it builds; add ONLINE where the edition allows it.\n\n";
    if (keys.empty()) {
        out << "-- Every enabled foreign key has an index on its columns.\n";
        return;
    }
    out << "-- " << keys.size() << (keys.size() == 1 ? " foreign key" : " foreign keys")
        << " without an index, largest child table first.\n";
    for (const UnindexedForeignKey& key : keys) {
        WriteKey(out, key);
    }
}

} // namespace SchemaTools
