#include "FakeDictionarySession.h"
#include "HealthCheck/HealthReportWriter.h"
#include "OCI8/ServerVersion.h"
#include "SpaceTools/SpaceUsage.h"
#include "SpaceTools/TablespaceScript.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using SpaceTools::ReadTablespaceSetup;
using SpaceTools::TablespaceContents;
using SpaceTools::TablespaceFile;
using SpaceTools::TablespaceLayout;
using SpaceTools::TablespaceSetup;
using SpaceTools::WriteTablespaceScript;

namespace {

constexpr const char* TablespaceRows = "t.bigfile";
constexpr const char* FileRows = "dba_data_files";
constexpr const char* DestinationRows = "db_create_file_dest";

HealthCheck::ReportContext Context()
{
    HealthCheck::ReportContext context;
    context.database = "FREE";
    context.container = "FREEPDB1";
    context.version = "23.6.0.24.10";
    context.account = "SYSTEM";
    context.generatedAt = "2026-12-08 10:30:00";
    context.product = "SQLane 1.4.0";
    return context;
}

TablespaceFile File(const std::string& name, std::uint64_t megabytes, bool autoextend)
{
    TablespaceFile file;
    file.name = name;
    file.megabytes = megabytes;
    file.autoextend = autoextend;
    file.nextMegabytes = autoextend ? 10 : 0;
    file.maxMegabytes = autoextend ? 32768 : 0;
    return file;
}

TablespaceLayout Tablespace(const std::string& name, TablespaceContents contents, bool bigfile,
                            std::vector<TablespaceFile> files)
{
    TablespaceLayout tablespace;
    tablespace.name = name;
    tablespace.contents = contents;
    tablespace.bigfile = bigfile;
    tablespace.files = std::move(files);
    return tablespace;
}

std::string Script(const TablespaceSetup& setup)
{
    std::ostringstream out;
    WriteTablespaceScript(out, Context(), setup);
    return out.str();
}

std::string Script(const TablespaceLayout& tablespace)
{
    TablespaceSetup setup;
    setup.tablespaces.push_back(tablespace);
    return Script(setup);
}

bool Contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

struct StatementLines {
    int all = 0;
    int commented = 0;
};

StatementLines CountStatementLines(const std::string& script)
{
    StatementLines count;
    std::istringstream lines(script);
    for (std::string line; std::getline(lines, line);) {
        if (Contains(line, "ALTER ") || Contains(line, "CREATE ")) {
            ++count.all;
            count.commented += line.rfind("-- ", 0) == 0 ? 1 : 0;
        }
    }
    return count;
}

} // namespace

// Reading.

TEST_CASE("ReadTablespaceSetup_WhenTheDictionaryListsFiles_GroupsThemUnderTheirTablespace")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(TablespaceRows, {{FakeValue("TEMP"), FakeValue("TEMPORARY"), FakeValue("NO")},
                                     {FakeValue("USERS"), FakeValue("PERMANENT"), FakeValue("YES")}});
    session.AddRows(FileRows, {{FakeValue("TEMP"), FakeValue("/u01/temp01.dbf"), FakeValue("20"),
                                FakeValue("NO"), FakeValue("0"), FakeValue("0")},
                               {FakeValue("USERS"), FakeValue("/u01/users01.dbf"), FakeValue("5"),
                                FakeValue("YES"), FakeValue("32768"), FakeValue("2")}});
    session.AddRows(DestinationRows, {{FakeValue(std::nullopt)}});

    const TablespaceSetup setup = ReadTablespaceSetup(session);

    REQUIRE(setup.tablespaces.size() == 2);
    CHECK(setup.tablespaces.at(0).contents == TablespaceContents::Temporary);
    CHECK_FALSE(setup.tablespaces.at(0).bigfile);
    REQUIRE(setup.tablespaces.at(1).files.size() == 1);
    CHECK(setup.tablespaces.at(1).bigfile);
    const TablespaceFile& file = setup.tablespaces.at(1).files.at(0);
    CHECK(file.name == "/u01/users01.dbf");
    CHECK(file.megabytes == 5);
    CHECK(file.autoextend);
    CHECK(file.maxMegabytes == 32768);
    CHECK(file.nextMegabytes == 2);
    CHECK(setup.managedFileDestination.empty());
}

TEST_CASE("ReadTablespaceSetup_WhenOracleManagesTheFiles_KeepsTheirDestination")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(TablespaceRows, {});
    session.AddRows(FileRows, {});
    session.AddRows(DestinationRows, {{FakeValue("+DATA")}});

    const TablespaceSetup setup = ReadTablespaceSetup(session);

    CHECK(setup.managedFileDestination == "+DATA");
}

// Writing.

TEST_CASE("WriteTablespaceScript_WhenASmallfileTablespaceHasFiles_ProposesTheNextFileBesideThem")
{
    const std::string script = Script(Tablespace("USERS", TablespaceContents::Permanent, false,
                                                 {File("/u01/oradata/users01.dbf", 5, true)}));

    CHECK(Contains(script, "-- ALTER TABLESPACE \"USERS\" ADD DATAFILE '/u01/oradata/users02.dbf' SIZE 100M "
                           "AUTOEXTEND ON NEXT 100M MAXSIZE UNLIMITED;"));
    CHECK(Contains(script, "-- ALTER DATABASE DATAFILE '/u01/oradata/users01.dbf' RESIZE 5M;"));
}

TEST_CASE("WriteTablespaceScript_WhenTheNextFileNameIsTaken_TakesTheFollowingNumber")
{
    const std::string script = Script(
        Tablespace("USERS", TablespaceContents::Permanent, false,
                   {File("/u01/oradata/users01.dbf", 5, true), File("/u01/oradata/users03.dbf", 5, true)}));

    CHECK(Contains(script, "ADD DATAFILE '/u01/oradata/users04.dbf'"));
}

TEST_CASE("WriteTablespaceScript_WhenTheFilesAreOnWindows_KeepsTheirFolder")
{
    const std::string script = Script(Tablespace("USERS", TablespaceContents::Permanent, false,
                                                 {File("D:\\ORADATA\\USERS01.DBF", 5, true)}));

    CHECK(Contains(script, "ADD DATAFILE 'D:\\ORADATA\\users02.dbf'"));
}

TEST_CASE("WriteTablespaceScript_WhenAFileHasNoAutoextend_ProposesIt")
{
    const std::string script = Script(Tablespace("USERS", TablespaceContents::Permanent, false,
                                                 {File("/u01/oradata/users01.dbf", 5, false)}));

    CHECK(Contains(script, "-- ALTER DATABASE DATAFILE '/u01/oradata/users01.dbf' AUTOEXTEND ON NEXT 100M "
                           "MAXSIZE UNLIMITED;"));
}

TEST_CASE("WriteTablespaceScript_WhenAFileHasAutoextend_RestatesItsSettings")
{
    const std::string script = Script(Tablespace("USERS", TablespaceContents::Permanent, false,
                                                 {File("/u01/oradata/users01.dbf", 5, true)}));

    CHECK(Contains(script, "-- ALTER DATABASE DATAFILE '/u01/oradata/users01.dbf' AUTOEXTEND ON NEXT 10M "
                           "MAXSIZE 32768M;"));
}

TEST_CASE("WriteTablespaceScript_WhenTheTablespaceIsBigfile_ResizesTheTablespaceWithoutAddingAFile")
{
    const std::string script = Script(
        Tablespace("BIG", TablespaceContents::Permanent, true, {File("/u01/oradata/big01.dbf", 2048, true)}));

    CHECK(Contains(script, "-- ALTER TABLESPACE \"BIG\" RESIZE 2048M;"));
    CHECK(Contains(script, "-- ALTER TABLESPACE \"BIG\" AUTOEXTEND ON NEXT 10M MAXSIZE 32768M;"));
    CHECK_FALSE(Contains(script, "\"BIG\" ADD DATAFILE"));
}

TEST_CASE("WriteTablespaceScript_WhenTheTablespaceIsTemporary_WritesTempfileStatements")
{
    const std::string script = Script(Tablespace("TEMP", TablespaceContents::Temporary, false,
                                                 {File("/u01/oradata/temp01.dbf", 20, false)}));

    CHECK(Contains(script, "-- ALTER TABLESPACE \"TEMP\" ADD TEMPFILE '/u01/oradata/temp02.dbf' SIZE 100M"));
    CHECK(Contains(script, "-- ALTER DATABASE TEMPFILE '/u01/oradata/temp01.dbf' RESIZE 20M;"));
}

TEST_CASE("WriteTablespaceScript_WhenOracleManagesTheFiles_AddsFilesWithoutName")
{
    TablespaceSetup setup;
    setup.managedFileDestination = "+DATA";
    setup.tablespaces.push_back(Tablespace("USERS", TablespaceContents::Permanent, false,
                                           {File("+DATA/FREE/users.123.456", 5, true)}));

    const std::string script = Script(setup);

    CHECK(Contains(script, "-- ALTER TABLESPACE \"USERS\" ADD DATAFILE SIZE 100M AUTOEXTEND ON"));
    CHECK(Contains(script, "-- CREATE TABLESPACE \"NEW_DATA\" DATAFILE SIZE 100M"));
    CHECK(Contains(script, "+DATA"));
}

TEST_CASE("WriteTablespaceScript_Always_EndsWithTheCreationOfEachKindBesideTheFirstFile")
{
    const std::string script = Script(Tablespace("USERS", TablespaceContents::Permanent, false,
                                                 {File("/u01/oradata/users01.dbf", 5, true)}));

    CHECK(Contains(script,
                   "-- CREATE TABLESPACE \"NEW_DATA\" DATAFILE '/u01/oradata/new_data01.dbf' SIZE 100M"));
    CHECK(Contains(script, "-- CREATE BIGFILE TABLESPACE \"NEW_BIG\" DATAFILE '/u01/oradata/new_big01.dbf'"));
    CHECK(Contains(script,
                   "-- CREATE TEMPORARY TABLESPACE \"NEW_TEMP\" TEMPFILE '/u01/oradata/new_temp01.dbf'"));
    CHECK(Contains(script, "-- CREATE UNDO TABLESPACE \"NEW_UNDO\" DATAFILE '/u01/oradata/new_undo01.dbf'"));
}

TEST_CASE("WriteTablespaceScript_Always_CommentsEveryStatement")
{
    const std::string script = Script(Tablespace("USERS", TablespaceContents::Permanent, false,
                                                 {File("/u01/oradata/users01.dbf", 5, false)}));

    const StatementLines count = CountStatementLines(script);

    CHECK(count.all >= 7);
    CHECK(count.commented == count.all);
}

TEST_CASE("WriteTablespaceScript_WhenConnectedToAContainer_NamesIt")
{
    const std::string script = Script(TablespaceSetup());

    CHECK(Contains(script, "FREEPDB1"));
    CHECK(Contains(script, "-- No tablespace"));
}
