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
#include "ConnectData/HubCatalog.h"
#include "ConnectData/HubCatalogEdits.h"
#include "ConnectData/ProfileReference.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

using ConnectProfiles::ConnectionClient;
using ConnectProfiles::CreateFolder;
using ConnectProfiles::DeleteFolder;
using ConnectProfiles::FindConnection;
using ConnectProfiles::FolderColor;
using ConnectProfiles::FolderExists;
using ConnectProfiles::FolderLook;
using ConnectProfiles::FolderPath;
using ConnectProfiles::FolderSettings;
using ConnectProfiles::HubCatalog;
using ConnectProfiles::HubConnection;
using ConnectProfiles::KeyOf;
using ConnectProfiles::MoveConnection;
using ConnectProfiles::MoveFolder;
using ConnectProfiles::OracleClient;
using ConnectProfiles::ProfileSignature;
using ConnectProfiles::RemoveOracleClient;
using ConnectProfiles::RenameFolder;
using ConnectProfiles::SaveOracleClient;
using ConnectProfiles::SetConnectionClient;
using ConnectProfiles::SetFolderLook;
using ConnectProfiles::ShownFolders;

namespace {

// A connection through a TNS alias.
struct Placed {
    std::wstring user;
    std::wstring alias;
    std::wstring folder;
};

HubConnection Connection(const Placed& placed)
{
    ProfileSignature signature;
    signature.user = placed.user;
    signature.alias = placed.alias;
    return HubConnection{signature, FolderPath::Parse(placed.folder), L"", L""};
}

FolderSettings Declared(const std::wstring& path, const std::wstring& defaultClient = L"")
{
    return FolderSettings{FolderPath::Parse(path), std::nullopt, defaultClient};
}

OracleClient Client(const std::wstring& name)
{
    return OracleClient{name, L"C:\\Apps\\" + name, L"", L"", L""};
}

// The folder of each connection, in order.
std::vector<std::wstring> FoldersOfConnections(const HubCatalog& catalog)
{
    std::vector<std::wstring> folders;
    folders.reserve(catalog.connections.size());
    std::transform(catalog.connections.begin(), catalog.connections.end(), std::back_inserter(folders),
                   [](const HubConnection& connection) { return connection.folder.ToString(); });
    return folders;
}

// The declared folders, in order.
std::vector<std::wstring> DeclaredFolders(const HubCatalog& catalog)
{
    std::vector<std::wstring> folders;
    folders.reserve(catalog.folders.size());
    std::transform(catalog.folders.begin(), catalog.folders.end(), std::back_inserter(folders),
                   [](const FolderSettings& folder) { return folder.path.ToString(); });
    return folders;
}

HubCatalog Sample()
{
    HubCatalog catalog;
    catalog.connections = {Connection(Placed{L"APP", L"PROD", L"Production/Billing"}),
                           Connection(Placed{L"REPORTING", L"PROD", L"Production"}),
                           Connection(Placed{L"APP", L"RECETTE", L"Recette"}),
                           Connection(Placed{L"SCOTT", L"ORCL", L""})};
    catalog.folders = {Declared(L"Production"), Declared(L"Production/Payroll"), Declared(L"Recette")};
    catalog.clients = {Client(L"IC19"), Client(L"IC23")};
    return catalog;
}

} // namespace

TEST_CASE("FindConnection_WhenSameSignatureAppearsTwice_FindsTheSameOccurrence")
{
    HubCatalog catalog = Sample();
    catalog.connections.push_back(Connection(Placed{L"app", L"prod", L"Recette"}));
    const auto key = KeyOf(catalog, 4);
    catalog.connections.erase(catalog.connections.begin() + 1);

    const std::optional<std::size_t> found = FindConnection(catalog, key);

    REQUIRE(found.has_value());
    CHECK(found.value_or(0) == 3);
}

TEST_CASE("FindConnection_WhenConnectionWasRemoved_ReturnsNothing")
{
    HubCatalog catalog = Sample();
    const auto key = KeyOf(catalog, 2);
    catalog.connections.erase(catalog.connections.begin() + 2);

    CHECK_FALSE(FindConnection(catalog, key).has_value());
}

TEST_CASE("FolderExists_WhenFolderIsDeclaredOrHoldsAConnection_ReturnsTrue")
{
    const HubCatalog catalog = Sample();

    CHECK(FolderExists(catalog, FolderPath()));
    CHECK(FolderExists(catalog, FolderPath::Parse(L"Production/Payroll")));
    CHECK(FolderExists(catalog, FolderPath::Parse(L"Production/Billing")));
    CHECK_FALSE(FolderExists(catalog, FolderPath::Parse(L"Development")));
}

TEST_CASE("ShownFolders_WhenFoldersAreNested_ListsTheRootThenEachFolderInTreeOrder")
{
    const HubCatalog catalog = Sample();

    const std::vector<FolderPath> folders = ShownFolders(catalog);

    std::vector<std::wstring> names;
    std::transform(folders.begin(), folders.end(), std::back_inserter(names),
                   [](const FolderPath& folder) { return folder.ToString(); });
    CHECK(names == std::vector<std::wstring>{L"", L"Production", L"Production/Billing", L"Production/Payroll",
                                             L"Recette"});
}

namespace {
std::vector<std::wstring> Described(const std::vector<ConnectProfiles::MoveTarget>& targets)
{
    std::vector<std::wstring> described;
    std::transform(targets.begin(), targets.end(), std::back_inserter(described),
                   [](const ConnectProfiles::MoveTarget& target) {
                       return target.folder.ToString() + (target.current ? L" (current)" : L"");
                   });
    return described;
}
} // namespace

TEST_CASE("ConnectionMoveTargets_WhenConnectionIsInAFolder_ListsEveryFolderAndMarksItsOwn")
{
    const HubCatalog catalog = Sample();

    const auto targets =
        ConnectProfiles::ConnectionMoveTargets(catalog, FolderPath::Parse(L"Production/Billing"));

    CHECK(Described(targets) == std::vector<std::wstring>{L"", L"Production", L"Production/Billing (current)",
                                                          L"Production/Payroll", L"Recette"});
}

TEST_CASE("FolderMoveTargets_WhenFolderHasSubfolders_LeavesOutItsBranchAndMarksItsParent")
{
    const HubCatalog catalog = Sample();

    const auto targets = ConnectProfiles::FolderMoveTargets(catalog, FolderPath::Parse(L"Production"));

    CHECK(Described(targets) == std::vector<std::wstring>{L" (current)", L"Recette"});
}

TEST_CASE("CreateFolder_WhenNameIsNew_DeclaresTheFolder")
{
    HubCatalog catalog = Sample();

    CHECK_FALSE(CreateFolder(catalog, FolderPath::Parse(L"Recette"), L" Tests ").has_value());

    CHECK(FolderExists(catalog, FolderPath::Parse(L"Recette/Tests")));
}

TEST_CASE("CreateFolder_WhenNameIsTakenOrInvalid_RefusesAndKeepsTheCatalog")
{
    HubCatalog catalog = Sample();

    CHECK(CreateFolder(catalog, FolderPath::Parse(L"Production"), L"Billing").has_value());
    CHECK(CreateFolder(catalog, FolderPath(), L"A/B").has_value());
    CHECK(CreateFolder(catalog, FolderPath(), L"  ").has_value());
    CHECK(catalog.folders.size() == 3);
}

TEST_CASE("RenameFolder_WhenNameIsFree_RenamesItsSubfoldersAndConnections")
{
    HubCatalog catalog = Sample();

    CHECK_FALSE(RenameFolder(catalog, FolderPath::Parse(L"Production"), L"Prod").has_value());

    CHECK(FoldersOfConnections(catalog) ==
          std::vector<std::wstring>{L"Prod/Billing", L"Prod", L"Recette", L""});
    CHECK(DeclaredFolders(catalog) == std::vector<std::wstring>{L"Prod", L"Prod/Payroll", L"Recette"});
}

TEST_CASE("RenameFolder_WhenSiblingHasTheName_Refuses")
{
    HubCatalog catalog = Sample();

    CHECK(RenameFolder(catalog, FolderPath::Parse(L"Production"), L"Recette").has_value());
    CHECK(RenameFolder(catalog, FolderPath(), L"Root").has_value());
    CHECK(FoldersOfConnections(catalog).at(1) == L"Production");
}

TEST_CASE("MoveFolder_WhenTargetIsFree_MovesEverythingItHolds")
{
    HubCatalog catalog = Sample();

    CHECK_FALSE(MoveFolder(catalog, FolderPath::Parse(L"Production/Billing"), FolderPath::Parse(L"Recette"))
                    .has_value());

    CHECK(FoldersOfConnections(catalog).at(0) == L"Recette/Billing");
    CHECK(FolderExists(catalog, FolderPath::Parse(L"Production")));
}

TEST_CASE("MoveFolder_WhenTargetLiesWithinTheFolder_Refuses")
{
    HubCatalog catalog = Sample();

    CHECK(MoveFolder(catalog, FolderPath::Parse(L"Production"), FolderPath::Parse(L"Production/Payroll"))
              .has_value());
    CHECK(
        MoveFolder(catalog, FolderPath::Parse(L"Production"), FolderPath::Parse(L"Production")).has_value());
    CHECK(FoldersOfConnections(catalog).at(1) == L"Production");
}

TEST_CASE("MoveFolder_WhenParentHoldsAFolderOfTheSameName_Refuses")
{
    HubCatalog catalog = Sample();
    catalog.folders.push_back(Declared(L"Recette/Billing"));

    CHECK(MoveFolder(catalog, FolderPath::Parse(L"Production/Billing"), FolderPath::Parse(L"Recette"))
              .has_value());
    CHECK(FoldersOfConnections(catalog).at(0) == L"Production/Billing");
}

TEST_CASE("DeleteFolder_WhenItHoldsConnectionsAndSubfolders_MovesThemOneLevelUp")
{
    HubCatalog catalog = Sample();

    CHECK_FALSE(DeleteFolder(catalog, FolderPath::Parse(L"Production")).has_value());

    CHECK(FoldersOfConnections(catalog) == std::vector<std::wstring>{L"Billing", L"", L"Recette", L""});
    CHECK(DeclaredFolders(catalog) == std::vector<std::wstring>{L"Payroll", L"Recette"});
    CHECK(catalog.connections.size() == 4);
}

TEST_CASE("DeleteFolder_WhenASubfolderMeetsOneOfTheSameName_MergesThem")
{
    HubCatalog catalog = Sample();
    catalog.folders.push_back(Declared(L"Payroll"));

    CHECK_FALSE(DeleteFolder(catalog, FolderPath::Parse(L"Production")).has_value());

    CHECK(DeclaredFolders(catalog) == std::vector<std::wstring>{L"Recette", L"Payroll"});
}

TEST_CASE("DeleteFolder_WhenFolderIsTheRoot_Refuses")
{
    HubCatalog catalog = Sample();

    CHECK(DeleteFolder(catalog, FolderPath()).has_value());
}

TEST_CASE("RenameMoveDeleteFolder_WhenFolderIsGone_RefuseAndKeepTheCatalog")
{
    HubCatalog catalog = Sample();
    const FolderPath gone = FolderPath::Parse(L"Archive");

    CHECK(RenameFolder(catalog, gone, L"Old").has_value());
    CHECK(MoveFolder(catalog, gone, FolderPath::Parse(L"Recette")).has_value());
    CHECK(DeleteFolder(catalog, gone).has_value());
    CHECK(catalog.folders.size() == 3);
}

TEST_CASE("MoveConnection_WhenConnectionHasNoClient_TakesTheDefaultClientOfItsNewFolder")
{
    HubCatalog catalog = Sample();
    catalog.folders.at(2).defaultClient = L"IC19";
    catalog.connections.at(1).client = L"IC23";

    CHECK_FALSE(MoveConnection(catalog, 3, FolderPath::Parse(L"Recette")).has_value());
    CHECK_FALSE(MoveConnection(catalog, 1, FolderPath::Parse(L"Recette")).has_value());

    CHECK(FoldersOfConnections(catalog) ==
          std::vector<std::wstring>{L"Production/Billing", L"Recette", L"Recette", L"Recette"});
    CHECK(catalog.connections.at(3).client == L"IC19");
    CHECK(catalog.connections.at(1).client == L"IC23");
}

TEST_CASE("MoveConnection_WhenItLeavesAnUndeclaredFolderEmpty_KeepsThatFolder")
{
    HubCatalog catalog = Sample();

    CHECK_FALSE(MoveConnection(catalog, 0, FolderPath()).has_value());

    CHECK(FolderExists(catalog, FolderPath::Parse(L"Production/Billing")));
}

TEST_CASE("MoveConnection_WhenIndexIsOutOfRange_Refuses")
{
    HubCatalog catalog = Sample();

    CHECK(MoveConnection(catalog, 9, FolderPath()).has_value());
}

TEST_CASE("SetFolderLook_WhenFolderIsOnlyNamedByAConnection_DeclaresItWithItsLook")
{
    HubCatalog catalog = Sample();
    const FolderColor red{0xE2, 0x4B, 0x4A};

    CHECK_FALSE(SetFolderLook(catalog, FolderPath::Parse(L"Production/Billing"), FolderLook{red, L"IC23"})
                    .has_value());

    const FolderSettings expected{FolderPath::Parse(L"Production/Billing"), red, L"IC23"};
    CHECK(std::find(catalog.folders.begin(), catalog.folders.end(), expected) != catalog.folders.end());
}

TEST_CASE("SetFolderLook_WhenDefaultClientIsUnknown_Refuses")
{
    HubCatalog catalog = Sample();

    CHECK(
        SetFolderLook(catalog, FolderPath::Parse(L"Recette"), FolderLook{std::nullopt, L"IC11"}).has_value());
    CHECK(SetFolderLook(catalog, FolderPath::Parse(L"Development"), FolderLook{}).has_value());
    CHECK(catalog.folders.at(2).defaultClient.empty());
}

TEST_CASE("SetConnectionClient_WhenClientIsKnown_SetsClientAndTrimmedNlsLang")
{
    HubCatalog catalog = Sample();

    CHECK_FALSE(
        SetConnectionClient(catalog, 2, ConnectionClient{L"IC19", L" FRENCH_FRANCE.AL32UTF8 "}).has_value());

    CHECK(catalog.connections.at(2).client == L"IC19");
    CHECK(catalog.connections.at(2).nlsLang == L"FRENCH_FRANCE.AL32UTF8");
}

TEST_CASE("SetConnectionClient_WhenClientIsUnknown_Refuses")
{
    HubCatalog catalog = Sample();

    CHECK(SetConnectionClient(catalog, 2, ConnectionClient{L"IC11", L""}).has_value());
    CHECK(catalog.connections.at(2).client.empty());
}

TEST_CASE("SaveOracleClient_WhenNewNameIsFree_AddsTheClient")
{
    HubCatalog catalog = Sample();

    CHECK_FALSE(SaveOracleClient(catalog, L"", Client(L" IC21 ")).has_value());

    REQUIRE(catalog.clients.size() == 3);
    CHECK(catalog.clients.at(2).name == L"IC21");
}

TEST_CASE("SaveOracleClient_WhenNameIsTaken_Refuses")
{
    HubCatalog catalog = Sample();

    CHECK(SaveOracleClient(catalog, L"", Client(L"IC19")).has_value());
    CHECK(SaveOracleClient(catalog, L"IC23", Client(L"IC19")).has_value());
    CHECK(catalog.clients.size() == 2);
}

TEST_CASE("SaveOracleClient_WhenNameIsBlankOrOriginalIsGone_Refuses")
{
    HubCatalog catalog = Sample();

    CHECK(SaveOracleClient(catalog, L"", Client(L" ")).has_value());
    CHECK(SaveOracleClient(catalog, L"IC11", Client(L"IC12")).has_value());
    CHECK(catalog.clients.size() == 2);
}

TEST_CASE("SaveOracleClient_WhenClientIsRenamed_CarriesTheNameToItsUsers")
{
    HubCatalog catalog = Sample();
    catalog.connections.at(0).client = L"IC19";
    catalog.folders.at(0).defaultClient = L"IC19";

    CHECK_FALSE(SaveOracleClient(catalog, L"IC19", Client(L"Instant Client 19")).has_value());

    CHECK(catalog.clients.at(0).name == L"Instant Client 19");
    CHECK(catalog.connections.at(0).client == L"Instant Client 19");
    CHECK(catalog.folders.at(0).defaultClient == L"Instant Client 19");
}

TEST_CASE("RemoveOracleClient_WhenUsed_RefusesAndNamesTheUsers")
{
    HubCatalog catalog = Sample();
    catalog.connections.at(2).client = L"IC23";
    catalog.folders.at(1).defaultClient = L"IC23";

    const auto refusal = RemoveOracleClient(catalog, L"IC23");

    REQUIRE(refusal.has_value());
    CHECK(refusal.value_or(L"").find(L"APP@RECETTE") != std::wstring::npos);
    CHECK(refusal.value_or(L"").find(L"Production/Payroll") != std::wstring::npos);
    CHECK(catalog.clients.size() == 2);
}

TEST_CASE("RemoveOracleClient_WhenUnused_RemovesIt")
{
    HubCatalog catalog = Sample();

    CHECK_FALSE(RemoveOracleClient(catalog, L"IC23").has_value());
    CHECK(RemoveOracleClient(catalog, L"IC23").has_value());

    REQUIRE(catalog.clients.size() == 1);
    CHECK(catalog.clients.at(0).name == L"IC19");
}
