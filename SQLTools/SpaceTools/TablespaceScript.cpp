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

#include "SpaceTools/TablespaceScript.h"

#include "HealthCheck/HealthReportWriter.h"
#include "HealthCheck/ScriptTitleWriter.h"
#include "MetaDictionary/DictionarySession.h"
#include "ReportScope/ReportScope.h"
#include "ReportScope/ScopePreview.h"
#include "ReportScope/ScopeTarget.h"
#include "SpaceTools/SpaceUsage.h"
#include "Text/ByteSizeFormatter.h"
#include "Text/SqlNameQuoter.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

namespace SpaceTools {

namespace {

constexpr std::uint64_t Megabyte = 1024ULL * 1024ULL;

// The sizes proposed for a new file: small enough to be accepted anywhere, growing as needed.
constexpr const char* NewFileClause = "SIZE 100M AUTOEXTEND ON NEXT 100M MAXSIZE UNLIMITED";
constexpr const char* AutoextendDefault = "AUTOEXTEND ON NEXT 100M MAXSIZE UNLIMITED";

// Sizes are read in megabytes, as text: the cursor converts to an int only.
std::string MegabytesColumn(const std::string& bytes)
{
    return "TO_CHAR(CEIL(" + bytes + " / 1048576))";
}

std::string FileColumns(const std::string& view)
{
    return "SELECT f.tablespace_name, f.file_name, " + MegabytesColumn("NVL(f.bytes, 0)") +
           ", f.autoextensible, " + MegabytesColumn("f.maxbytes") + ", " +
           MegabytesColumn("f.increment_by * t.block_size") + " FROM " + view +
           " f JOIN dba_tablespaces t ON t.tablespace_name = f.tablespace_name ";
}

std::uint64_t Megabytes(const OraMetaDict::DictionaryQuery& query, int col)
{
    return std::stoull(query.ToString(col, "0"));
}

TablespaceContents Contents(const std::string& contents)
{
    if (contents == "TEMPORARY") {
        return TablespaceContents::Temporary;
    }
    return contents == "UNDO" ? TablespaceContents::Undo : TablespaceContents::Permanent;
}

// The files are read for every tablespace and kept for those read here.
void ReadTablespaces(OraMetaDict::DictionarySession& session, const ReportScope::Scope& scope,
                     TablespaceSetup& setup)
{
    const ReportScope::SqlCondition where = ReportScope::ScopeCondition(
        scope,
        ReportScope::DefineTarget(ReportScope::ScopeTarget::Tablespaces, session.GetVersion()).columns);
    OraMetaDict::DictionaryQuery query(session, "SELECT t.tablespace_name, t.contents, t.bigfile "
                                                "FROM dba_tablespaces t " +
                                                    ReportScope::ConditionClause("WHERE", where) +
                                                    "ORDER BY 1");
    ReportScope::BindCondition(query, where);
    query.Execute();
    while (query.Fetch()) {
        TablespaceLayout tablespace;
        tablespace.name = query.ToString(0);
        tablespace.contents = Contents(query.ToString(1));
        tablespace.bigfile = query.ToString(2) == "YES";
        setup.tablespaces.push_back(tablespace);
    }
}

void ReadFiles(OraMetaDict::DictionarySession& session, TablespaceSetup& setup)
{
    OraMetaDict::DictionaryQuery query(session, FileColumns("dba_data_files") + "UNION ALL " +
                                                    FileColumns("dba_temp_files") + "ORDER BY 1, 2");
    query.Execute();
    while (query.Fetch()) {
        const std::string owner = query.ToString(0);
        const auto found = std::find_if(setup.tablespaces.begin(), setup.tablespaces.end(),
                                        [&owner](const TablespaceLayout& t) { return t.name == owner; });
        if (found == setup.tablespaces.end()) {
            continue;
        }
        TablespaceFile file;
        file.name = query.ToString(1);
        file.megabytes = Megabytes(query, 2);
        file.autoextend = query.ToString(3) == "YES";
        file.maxMegabytes = Megabytes(query, 4);
        file.nextMegabytes = Megabytes(query, 5);
        found->files.push_back(file);
    }
}

const char* ContentsName(TablespaceContents contents)
{
    switch (contents) {
    case TablespaceContents::Undo:
        return "undo";
    case TablespaceContents::Temporary:
        return "temporary";
    case TablespaceContents::Permanent:
        break;
    }
    return "permanent";
}

std::string Lower(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

// The folder of a file, separator included: Windows and Unix paths both occur, and ASM names use '/'.
std::string FolderOf(const std::string& file)
{
    const std::size_t separator = file.find_last_of("/\\");
    return separator == std::string::npos ? std::string() : file.substr(0, separator + 1);
}

std::string TwoDigits(std::size_t number)
{
    return (number < 10 ? "0" : "") + std::to_string(number);
}

// The first name "<tablespace><nn>.dbf" not taken in the folder, counting on from the number of files.
std::string NextFileName(const std::string& folder, const TablespaceLayout& tablespace)
{
    const auto taken = [&tablespace](const std::string& name) {
        return std::any_of(tablespace.files.begin(), tablespace.files.end(),
                           [&name](const TablespaceFile& file) { return Lower(file.name) == Lower(name); });
    };
    for (std::size_t number = tablespace.files.size() + 1;; ++number) {
        const std::string name = folder + Lower(tablespace.name) + TwoDigits(number) + ".dbf";
        if (!taken(name)) {
            return name;
        }
    }
}

struct Writer {
    std::ostream* stream = nullptr;
    const TablespaceSetup* setup = nullptr;
    // Where new files go when the tablespace has none to stand beside.
    std::string defaultFolder;

    [[nodiscard]] bool Managed() const { return !setup->managedFileDestination.empty(); }

    // "DATAFILE '<name>' " or, with Oracle-managed files, "DATAFILE ".
    [[nodiscard]] std::string FileSpec(const char* kind, const std::string& name) const
    {
        return std::string(kind) + (Managed() ? " " : " " + Text::QuoteSqlLiteral(name) + " ");
    }

    static std::string Autoextend(const TablespaceFile& file)
    {
        if (!file.autoextend) {
            return AutoextendDefault;
        }
        return "AUTOEXTEND ON NEXT " + std::to_string(file.nextMegabytes) + "M MAXSIZE " +
               std::to_string(file.maxMegabytes) + "M";
    }

    void WriteFileLine(const TablespaceFile& file) const
    {
        *stream << "--   " << file.name << ": " << Text::FormatByteSize(file.megabytes * Megabyte);
        if (file.autoextend) {
            *stream << ", autoextend by " << Text::FormatByteSize(file.nextMegabytes * Megabyte) << " up to "
                    << Text::FormatByteSize(file.maxMegabytes * Megabyte) << "\n";
        } else {
            *stream << ", no autoextend\n";
        }
    }

    void WriteBigfile(const TablespaceLayout& tablespace, const std::string& quoted) const
    {
        if (tablespace.files.empty()) {
            return;
        }
        const TablespaceFile& file = tablespace.files.front();
        *stream << "-- A bigfile tablespace has a single file: it is resized as a whole.\n"
                << "-- ALTER TABLESPACE " << quoted << " RESIZE " << file.megabytes << "M;\n"
                << "-- ALTER TABLESPACE " << quoted << " " << Autoextend(file) << ";\n";
    }

    void WriteSmallfile(const TablespaceLayout& tablespace, const std::string& quoted) const
    {
        const bool temporary = tablespace.contents == TablespaceContents::Temporary;
        const char* kind = temporary ? "TEMPFILE" : "DATAFILE";
        const std::string folder =
            tablespace.files.empty() ? defaultFolder : FolderOf(tablespace.files.front().name);
        *stream << "-- ALTER TABLESPACE " << quoted << " ADD "
                << FileSpec(kind, NextFileName(folder, tablespace)) << NewFileClause << ";\n";
        for (const TablespaceFile& file : tablespace.files) {
            const std::string target =
                std::string("-- ALTER DATABASE ") + kind + " " + Text::QuoteSqlLiteral(file.name) + " ";
            *stream << target << "RESIZE " << file.megabytes << "M;\n" << target << Autoextend(file) << ";\n";
        }
    }

    void WriteTablespace(const TablespaceLayout& tablespace) const
    {
        *stream << "\n-- " << tablespace.name << ": " << ContentsName(tablespace.contents) << ", "
                << (tablespace.bigfile ? "bigfile" : "smallfile") << ", " << tablespace.files.size()
                << (tablespace.files.size() == 1 ? " file" : " files") << "\n";
        for (const TablespaceFile& file : tablespace.files) {
            WriteFileLine(file);
        }
        const std::string quoted = Text::QuoteSqlName(tablespace.name);
        if (tablespace.bigfile) {
            WriteBigfile(tablespace, quoted);
        } else {
            WriteSmallfile(tablespace, quoted);
        }
    }

    void WriteCreation(const char* create, const char* name, const char* kind) const
    {
        const std::string file = defaultFolder + Lower(name) + "01.dbf";
        *stream << "-- " << create << " " << Text::QuoteSqlName(name) << " " << FileSpec(kind, file)
                << (std::string(name) == "NEW_BIG" ? "SIZE 1G AUTOEXTEND ON NEXT 1G MAXSIZE UNLIMITED"
                                                   : NewFileClause)
                << ";\n";
    }

    void WriteCreations() const
    {
        *stream << "\n-- New tablespaces: rename them and choose their sizes.\n";
        WriteCreation("CREATE TABLESPACE", "NEW_DATA", "DATAFILE");
        WriteCreation("CREATE BIGFILE TABLESPACE", "NEW_BIG", "DATAFILE");
        WriteCreation("CREATE TEMPORARY TABLESPACE", "NEW_TEMP", "TEMPFILE");
        WriteCreation("CREATE UNDO TABLESPACE", "NEW_UNDO", "DATAFILE");
    }
};

std::string DefaultFolder(const TablespaceSetup& setup)
{
    const auto withFiles =
        std::find_if(setup.tablespaces.begin(), setup.tablespaces.end(),
                     [](const TablespaceLayout& tablespace) { return !tablespace.files.empty(); });
    return withFiles == setup.tablespaces.end() ? "<folder>/" : FolderOf(withFiles->files.front().name);
}

void WriteHeader(std::ostream& out, const HealthCheck::ReportContext& context, const TablespaceSetup& setup)
{
    HealthCheck::WriteScriptTitle(out, "Tablespaces", context);
    out << "-- Every statement below is a comment: edit its names and sizes, then uncomment it. Nothing has "
           "run.\n";
    if (!context.container.empty()) {
        out << "-- Container " << context.container << ": the statements act on its tablespaces only.\n";
    }
    if (setup.managedFileDestination.empty()) {
        out << "-- DB_CREATE_FILE_DEST is not set: each new file is named in full, beside the files of its "
               "tablespace.\n";
    } else {
        out << "-- Oracle-managed files in " << setup.managedFileDestination
            << " (DB_CREATE_FILE_DEST): Oracle names the new files.\n";
    }
}

} // namespace

TablespaceSetup ReadTablespaceSetup(OraMetaDict::DictionarySession& session, const ReportScope::Scope& scope)
{
    TablespaceSetup setup;
    ReadTablespaces(session, scope, setup);
    ReadFiles(session, setup);
    OraMetaDict::DictionaryQuery query(session,
                                       "SELECT value FROM v$parameter WHERE name = 'db_create_file_dest'");
    query.Execute();
    if (query.Fetch()) {
        setup.managedFileDestination = query.ToString(0);
    }
    return setup;
}

void WriteTablespaceScript(std::ostream& out, const HealthCheck::ReportContext& context,
                           const TablespaceSetup& setup)
{
    WriteHeader(out, context, setup);
    const Writer writer{&out, &setup, DefaultFolder(setup)};
    if (setup.tablespaces.empty()) {
        out << "\n-- No tablespace is visible to this account.\n";
    }
    for (const TablespaceLayout& tablespace : setup.tablespaces) {
        writer.WriteTablespace(tablespace);
    }
    writer.WriteCreations();
}

} // namespace SpaceTools
