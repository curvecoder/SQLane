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

#include "ConnectData/ConnectionFolders.h"
#include "ConnectData/LauncherImport.h"

#include <doctest/doctest.h>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using ConnectProfiles::DescribeLauncherImport;
using ConnectProfiles::ImportLauncherPrograms;
using ConnectProfiles::IsUtf8Encoding;
using ConnectProfiles::LauncherFile;
using ConnectProfiles::LauncherImport;
using ConnectProfiles::OracleClient;
using ConnectProfiles::ReadLauncherProgram;

namespace {

using Values = std::map<std::string, std::wstring, std::less<>>;

// A <program> element holding `values`, as ReadLauncherProgram reads it.
class FakeProgram {
public:
    // Shared, so that copying the reader into a std::function cannot throw.
    explicit FakeProgram(Values values) : m_values(std::make_shared<const Values>(std::move(values))) {}

    std::optional<std::wstring> operator()(std::string_view name) const
    {
        const auto found = m_values->find(name);
        if (found == m_values->end()) {
            return std::nullopt;
        }
        return found->second;
    }

private:
    std::shared_ptr<const Values> m_values;
};

OracleClient Named(const wchar_t* name)
{
    return OracleClient{name, L"", L"", L"", L""};
}

} // namespace

TEST_CASE("ReadLauncherProgram_WhenAllSettingsAreGiven_ReadsThemAndLeavesTheExecutable")
{
    const FakeProgram program(Values{{"id", L"2"},
                                     {"name", L" Oracle Client 19c "},
                                     {"executable", L"C:\\Apps\\SQLane\\SQLane.exe"},
                                     {"oracle_bin_path", L"C:\\oracle\\client_1\\bin"},
                                     {"oracle_home", L"C:\\oracle\\client_1"},
                                     {"tns_admin", L"C:\\oracle\\admin"},
                                     {"nls_lang", L"FRENCH_FRANCE.AL32UTF8"}});

    CHECK(ReadLauncherProgram(program) == OracleClient{L"Oracle Client 19c", L"C:\\oracle\\client_1\\bin",
                                                       L"C:\\oracle\\client_1", L"C:\\oracle\\admin",
                                                       L"FRENCH_FRANCE.AL32UTF8"});
}

TEST_CASE("ReadLauncherProgram_WhenTheNameIsMissingOrBlank_ReadsNothing")
{
    CHECK_FALSE(ReadLauncherProgram(FakeProgram(Values{{"oracle_bin_path", L"C:\\ic"}})).has_value());
    CHECK_FALSE(ReadLauncherProgram(FakeProgram(Values{{"name", L"  "}})).has_value());
}

TEST_CASE("ImportLauncherPrograms_WhenANameIsAlreadyListed_KeepsTheListedClientAndAddsTheOthers")
{
    const std::vector<OracleClient> clients = {Named(L"IC19")};
    const std::vector<OracleClient> programs = {Named(L"IC23"), Named(L"IC19"), Named(L"IC23"),
                                                Named(L"ic19")};

    CHECK(ImportLauncherPrograms(clients, LauncherFile{programs}) ==
          LauncherImport{{Named(L"IC23"), Named(L"ic19")}, {L"IC19", L"IC23"}});
}

TEST_CASE("IsUtf8Encoding_WhenTheDeclarationNamesUtf8InAnyCase_ReturnsTrue")
{
    CHECK(IsUtf8Encoding("UTF-8"));
    CHECK(IsUtf8Encoding("utf-8"));
    CHECK_FALSE(IsUtf8Encoding("us-ascii"));
    CHECK_FALSE(IsUtf8Encoding(""));
}

TEST_CASE("DescribeLauncherImport_WhenClientsAreAddedAndSkipped_NamesBoth")
{
    const LauncherImport import{{Named(L"IC23"), Named(L"Client 19c")}, {L"IC19"}};

    CHECK(DescribeLauncherImport(import) ==
          L"Clients imported: IC23, Client 19c.\r\nAlready in the list, left as they were: IC19.");
}

TEST_CASE("DescribeLauncherImport_WhenNothingIsFound_SaysSo")
{
    CHECK(DescribeLauncherImport(LauncherImport{}) == L"The file holds no <program> entry with a name.");
    CHECK(DescribeLauncherImport(LauncherImport{{}, {L"IC19"}}) ==
          L"No client imported.\r\nAlready in the list, left as they were: IC19.");
}
