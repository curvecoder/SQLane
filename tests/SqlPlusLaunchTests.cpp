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

#include "SQLWorksheet/SqlPlusLaunch.h"

#include <doctest/doctest.h>

#include <optional>
#include <string>

namespace {

constexpr const char* DefaultExecutable = "$(SQLPLUS)";
constexpr const char* DefaultArguments = "$(USER)/$(PASSWORD)@$(CONNECT_STRING) $(SYS_PRIVS) @$(FILENAME)";

SqlPlusLaunch::Logon ScottOnOrcl()
{
    SqlPlusLaunch::Logon logon;
    logon.user = "scott";
    logon.connectString = "orcl";
    logon.fileName = R"(C:\work dir\run.sql)";
    logon.hasPassword = true;
    return logon;
}

} // namespace

TEST_CASE("Refusal_WhenNotConnected_AsksForAConnection")
{
    CHECK(SqlPlusLaunch::Refusal({false, false}) == std::optional<std::string>("Not connected to database."));
}

TEST_CASE("Refusal_WhenTheConnectionIsReadOnly_RefusesToStartSqlPlus")
{
    const std::optional<std::string> refusal = SqlPlusLaunch::Refusal({true, true});

    REQUIRE(refusal.has_value());
    CHECK(refusal.value_or(std::string()).find("read-only") != std::string::npos);
}

TEST_CASE("Refusal_WhenConnectedForWriting_LetsSqlPlusStart")
{
    CHECK_FALSE(SqlPlusLaunch::Refusal({true, false}).has_value());
}

TEST_CASE("BuildCommandLine_WhenTheDefaultTemplatesAreUsed_LeavesThePasswordToThePrompt")
{
    // Raw strings with backslashes are kept out of CHECK: MSVC re-reads the text the macro quotes and warns
    // (C4129) about the escape sequences it finds there.
    const std::string expected = R"(SQLPLUS scott@orcl  @"C:\work dir\run.sql")";

    CHECK(SqlPlusLaunch::BuildCommandLine(DefaultExecutable, DefaultArguments, ScottOnOrcl()) == expected);
}

TEST_CASE("BuildCommandLine_WhenConnectedWithASystemPrivilege_WritesIt")
{
    SqlPlusLaunch::Logon logon = ScottOnOrcl();
    logon.sysPrivs = " AS SYSDBA";

    const std::string expected = R"(SQLPLUS scott@orcl  AS SYSDBA @"C:\work dir\run.sql")";

    CHECK(SqlPlusLaunch::BuildCommandLine(DefaultExecutable, DefaultArguments, logon) == expected);
}

TEST_CASE("BuildCommandLine_WhenATemplatePlacesThePasswordElsewhere_WritesNothingForIt")
{
    const std::string executable = R"(C:\oracle\sqlplus.exe)";
    const std::string expected = R"(C:\oracle\sqlplus.exe -L scott  orcl)";

    CHECK(SqlPlusLaunch::BuildCommandLine(executable, "-L $(USER) $(PASSWORD) $(CONNECT_STRING)",
                                          ScottOnOrcl()) == expected);
}

TEST_CASE("BuildCommandLine_WhenTheLogonHasNoPassword_KeepsTheSlashOfAnExternalLogon")
{
    SqlPlusLaunch::Logon logon = ScottOnOrcl();
    logon.user.clear();
    logon.hasPassword = false;

    const std::string expected = R"(SQLPLUS /@orcl  @"C:\work dir\run.sql")";

    CHECK(SqlPlusLaunch::BuildCommandLine(DefaultExecutable, DefaultArguments, logon) == expected);
}

TEST_CASE("BuildCommandLine_WhenAPlaceholderIsUnknownOrRepeated_LeavesTheUnknownAndReplacesEveryCopy")
{
    CHECK(SqlPlusLaunch::BuildCommandLine("$(SQLPLUS)", "$(USER) $(USER) $(OTHER)", ScottOnOrcl()) ==
          "SQLPLUS scott scott $(OTHER)");
}
