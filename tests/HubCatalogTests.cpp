#include "ConnectData/ConnectionFolders.h"
#include "ConnectData/HubCatalog.h"
#include "ConnectData/ProfileReference.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using ConnectProfiles::BuildHubTree;
using ConnectProfiles::ConnectionsFile;
using ConnectProfiles::FilterSessionRows;
using ConnectProfiles::FolderColor;
using ConnectProfiles::FolderNode;
using ConnectProfiles::FolderPath;
using ConnectProfiles::FolderSettings;
using ConnectProfiles::HubConnection;
using ConnectProfiles::LabelOf;
using ConnectProfiles::ProfileReference;
using ConnectProfiles::ProfileSignature;
using ConnectProfiles::ReadHubConnection;
using ConnectProfiles::SessionRow;
using ConnectProfiles::SessionRows;
using ConnectProfiles::SessionWindow;
using ConnectProfiles::SettingsFolders;
using ConnectProfiles::SQLaneCommandLine;
using ConnectProfiles::SQLaneFrameTitle;
using ConnectProfiles::SQLaneTitleConnection;
using ConnectProfiles::StartedSession;

namespace {

// The attributes of a fake XML element; a functor holding them, so that reading cannot throw.
class FakeElement {
public:
    explicit FakeElement(std::map<std::string, std::wstring> attributes)
        : m_attributes(std::make_shared<const std::map<std::string, std::wstring>>(std::move(attributes)))
    {
    }

    std::optional<std::wstring> operator()(std::string_view name) const
    {
        const auto found = m_attributes->find(std::string(name));
        if (found == m_attributes->end()) {
            return std::nullopt;
        }
        return found->second;
    }

private:
    std::shared_ptr<const std::map<std::string, std::wstring>> m_attributes;
};

std::optional<std::wstring> LabelRead(std::map<std::string, std::wstring> attributes)
{
    const std::optional<HubConnection> connection = ReadHubConnection(FakeElement(std::move(attributes)));
    if (!connection.has_value()) {
        return std::nullopt;
    }
    return LabelOf(*connection);
}

HubConnection Connection(const wchar_t* user, const wchar_t* alias, const wchar_t* folder)
{
    return HubConnection{ProfileSignature{user, false, alias, L"", L"", L""}, FolderPath::Parse(folder), L"",
                         L""};
}

std::vector<std::wstring> LabelsIn(const FolderNode& node, const std::vector<HubConnection>& connections)
{
    std::vector<std::wstring> labels;
    labels.reserve(node.connections.size());
    std::transform(node.connections.begin(), node.connections.end(), std::back_inserter(labels),
                   [&connections](std::size_t index) { return LabelOf(connections.at(index)); });
    return labels;
}

// The label, folder, client and NLS_LANG read from `attributes`.
std::optional<std::vector<std::wstring>> PlacementRead(std::map<std::string, std::wstring> attributes)
{
    const std::optional<HubConnection> connection = ReadHubConnection(FakeElement(std::move(attributes)));
    if (!connection.has_value()) {
        return std::nullopt;
    }
    return std::vector<std::wstring>{LabelOf(*connection), connection->folder.ToString(), connection->client,
                                     connection->nlsLang};
}

constexpr const wchar_t* kExecutable = L"C:\\Program Files\\SQLane\\SQLane.exe";

std::wstring CommandLine(const wchar_t* reference)
{
    const std::optional<ProfileReference> parsed = ProfileReference::Parse(reference);
    if (!parsed.has_value()) {
        return L"(invalid reference)";
    }
    return SQLaneCommandLine(kExecutable, *parsed);
}

std::optional<std::wstring> FoundWith(const std::set<std::wstring>& existing)
{
    const SettingsFolders folders{L"C:\\Users\\me\\AppData\\Roaming\\SQLane",
                                  L"D:\\Apps\\SQLane\\SharedDataU"};
    return ConnectionsFile(folders,
                           [&existing](const std::wstring& path) { return existing.count(path) != 0; });
}

} // namespace

TEST_CASE("ReadHubConnection_WhenConnectionGoesThroughAlias_ReadsItsPlace")
{
    CHECK(PlacementRead({{"User", L"APP_OWNER"},
                         {"Alias", L"PROD"},
                         {"Direct", L"0"},
                         {"Folder", L"Production / Billing"},
                         {"Client", L"Oracle 19"},
                         {"NlsLang", L"FRENCH_FRANCE.UTF8"},
                         {"Password", L"secret"}}) ==
          std::optional<std::vector<std::wstring>>(
              {L"APP_OWNER@PROD", L"Production/Billing", L"Oracle 19", L"FRENCH_FRANCE.UTF8"}));
}

TEST_CASE("ReadHubConnection_WhenConnectionIsDirect_LabelsItWithHostPortAndSid")
{
    CHECK(LabelRead({{"User", L"SQLT_TEST"},
                     {"Direct", L"1"},
                     {"Host", L"localhost"},
                     {"Port", L"1521"},
                     {"Sid", L"FREEPDB1"},
                     {"Alias", L"ignored"}}) ==
          std::optional<std::wstring>(L"SQLT_TEST@localhost:1521/FREEPDB1"));
}

TEST_CASE("ReadHubConnection_WhenPortIsMissing_TakesSQLaneDefault")
{
    CHECK(LabelRead({{"User", L"SCOTT"}, {"Direct", L"1"}, {"Host", L"db1"}, {"Sid", L"ORCL"}}) ==
          std::optional<std::wstring>(L"SCOTT@db1:1521/ORCL"));
}

TEST_CASE("ReadHubConnection_WhenUserOrTargetIsBlank_ReturnsNothing")
{
    CHECK_FALSE(LabelRead({{"User", L" "}, {"Alias", L"PROD"}}).has_value());
    CHECK_FALSE(LabelRead({{"Alias", L"PROD"}}).has_value());
    CHECK_FALSE(LabelRead({{"User", L"SCOTT"}, {"Alias", L""}}).has_value());
    CHECK_FALSE(LabelRead({{"User", L"SCOTT"}, {"Direct", L"1"}, {"Port", L"1521"}}).has_value());
}

TEST_CASE("ReadHubConnection_WhenFolderAndClientAreAbsent_PlacesItAtRootWithoutClient")
{
    CHECK(PlacementRead({{"User", L"SCOTT"}, {"Alias", L"ORCL"}}) ==
          std::optional<std::vector<std::wstring>>({L"SCOTT@ORCL", L"", L"", L""}));
}

TEST_CASE("BuildHubTree_WhenFolderHoldsSeveralConnections_SortsThemByLabelIgnoringCase")
{
    const std::vector<HubConnection> connections{
        Connection(L"reporting", L"PROD", L"Production"), Connection(L"SCOTT", L"ORCL", L""),
        Connection(L"APP_OWNER", L"PROD", L"Production"), Connection(L"Batch", L"PROD", L"Production"),
        Connection(L"ADMIN", L"ORCL", L"")};

    const FolderNode root = BuildHubTree({}, connections);

    CHECK(LabelsIn(root, connections) == std::vector<std::wstring>{L"ADMIN@ORCL", L"SCOTT@ORCL"});
    REQUIRE(root.folders.size() == 1);
    CHECK(LabelsIn(root.folders.at(0), connections) ==
          std::vector<std::wstring>{L"APP_OWNER@PROD", L"Batch@PROD", L"reporting@PROD"});
}

TEST_CASE("BuildHubTree_WhenConnectionsAreInSubfolders_SortsEachLevel")
{
    const std::vector<HubConnection> connections{
        Connection(L"Z", L"A", L"Production/Billing"), Connection(L"B", L"A", L"Production/Billing"),
        Connection(L"Y", L"A", L"Production/Payroll/Old"), Connection(L"C", L"A", L"Production/Payroll/Old")};
    const std::vector<FolderSettings> declared{
        FolderSettings{FolderPath::Parse(L"Recette"), std::nullopt, L""}};

    const FolderNode root = BuildHubTree(declared, connections);

    REQUIRE(root.folders.size() == 2);
    CHECK(root.folders.at(1).path == FolderPath::Parse(L"Recette"));
    const FolderNode& production = root.folders.at(0);
    REQUIRE(production.folders.size() == 2);
    CHECK(LabelsIn(production.folders.at(0), connections) == std::vector<std::wstring>{L"B@A", L"Z@A"});
    REQUIRE(production.folders.at(1).folders.size() == 1);
    CHECK(LabelsIn(production.folders.at(1).folders.at(0), connections) ==
          std::vector<std::wstring>{L"C@A", L"Y@A"});
}

namespace {

std::vector<HubConnection> SearchSample()
{
    return {Connection(L"reporting", L"PROD", L"Production"), Connection(L"SCOTT", L"ORCL", L""),
            Connection(L"APP_OWNER", L"PROD", L"Production/Billing"), Connection(L"BATCH", L"TEST", L"Test")};
}

} // namespace

TEST_CASE("BuildHubTree_WhenSearchMatchesPartOfALabel_KeepsOnlyThoseConnectionsAndTheFoldersAbove")
{
    const std::vector<HubConnection> connections = SearchSample();
    const std::vector<FolderSettings> declared{
        FolderSettings{FolderPath::Parse(L"Recette"), std::nullopt, L""}};

    const FolderNode root = BuildHubTree(declared, connections, L"Owner");

    CHECK(root.connections.empty());
    REQUIRE(root.folders.size() == 1);
    CHECK(root.folders.at(0).path == FolderPath::Parse(L"Production"));
    CHECK(root.folders.at(0).connections.empty());
    REQUIRE(root.folders.at(0).folders.size() == 1);
    CHECK(LabelsIn(root.folders.at(0).folders.at(0), connections) ==
          std::vector<std::wstring>{L"APP_OWNER@PROD"});
}

TEST_CASE("BuildHubTree_WhenSearchMatchesAFolderName_KeepsEveryConnectionOfThatFolder")
{
    const std::vector<HubConnection> connections = SearchSample();

    const FolderNode root = BuildHubTree({}, connections, L"billing");

    REQUIRE(root.folders.size() == 1);
    REQUIRE(root.folders.at(0).folders.size() == 1);
    CHECK(LabelsIn(root.folders.at(0).folders.at(0), connections) ==
          std::vector<std::wstring>{L"APP_OWNER@PROD"});
}

TEST_CASE("BuildHubTree_WhenSearchIsBlank_ShowsEveryFolderAndConnection")
{
    const std::vector<HubConnection> connections = SearchSample();
    const std::vector<FolderSettings> declared{
        FolderSettings{FolderPath::Parse(L"Recette"), std::nullopt, L""}};

    const FolderNode root = BuildHubTree(declared, connections, L"  ");

    CHECK(LabelsIn(root, connections) == std::vector<std::wstring>{L"SCOTT@ORCL"});
    CHECK(root.folders.size() == 3);
}

TEST_CASE("SQLaneCommandLine_WhenPathsHaveSpaces_QuotesEachArgument")
{
    CHECK(CommandLine(L"APP OWNER@PROD") ==
          L"\"C:\\Program Files\\SQLane\\SQLane.exe\" \"/profile=APP OWNER@PROD\"");
}

TEST_CASE("SQLaneCommandLine_WhenReferenceHoldsQuoteOrTrailingBackslash_EscapesThemForArgv")
{
    CHECK(CommandLine(L"a\"b@c\\") == L"\"C:\\Program Files\\SQLane\\SQLane.exe\" \"/profile=a\\\"b@c\\\\\"");
}

TEST_CASE("ConnectionsFile_WhenUserFolderHoldsSettings_ReturnsItsConnectionsFile")
{
    CHECK(FoundWith({L"C:\\Users\\me\\AppData\\Roaming\\SQLane\\settings.xml",
                     L"D:\\Apps\\SQLane\\SharedDataU\\settings.xml"}) ==
          std::optional<std::wstring>(L"C:\\Users\\me\\AppData\\Roaming\\SQLane\\connections.xml"));
}

TEST_CASE("ConnectionsFile_WhenOnlyProgramFolderHoldsSettings_ReturnsThatOne")
{
    CHECK(FoundWith({L"D:\\Apps\\SQLane\\SharedDataU\\settings.xml"}) ==
          std::optional<std::wstring>(L"D:\\Apps\\SQLane\\SharedDataU\\connections.xml"));
}

TEST_CASE("ConnectionsFile_WhenNeitherFolderHoldsSettings_ReturnsNothing")
{
    CHECK_FALSE(FoundWith({L"C:\\Users\\me\\AppData\\Roaming\\SQLane\\connections.xml"}).has_value());
}

TEST_CASE("ReadHubConnection_WhenUseServiceIsSet_ReadsIt")
{
    const std::optional<HubConnection> connection = ReadHubConnection(FakeElement(
        {{"User", L"APP"}, {"Direct", L"1"}, {"Host", L"db"}, {"Sid", L"ORCL"}, {"UseService", L"1"}}));

    CHECK(connection.has_value());
    CHECK(connection.value_or(HubConnection{}).useService);
}

TEST_CASE("SQLaneTitleConnection_WhenConnected_ReturnsTheConnection")
{
    CHECK(SQLaneTitleConnection(L"SCOTT@ORCL - SQLane 2.1.0 x64") ==
          std::optional<std::wstring>(L"SCOTT@ORCL"));
    CHECK(SQLaneTitleConnection(L"SQLT_LOW@FREEPDB1:LOCALHOST - SQLane 2.1.0 x64 - {work}") ==
          std::optional<std::wstring>(L"SQLT_LOW@FREEPDB1:LOCALHOST"));
}

TEST_CASE("SQLaneTitleConnection_WhenShortTitleNamesAConnection_ReturnsIt")
{
    CHECK(SQLaneTitleConnection(L"SCOTT@PROD - script.sql") == std::optional<std::wstring>(L"SCOTT@PROD"));
    CHECK(SQLaneTitleConnection(L"SCOTT@PROD") == std::optional<std::wstring>(L"SCOTT@PROD"));
    CHECK(SQLaneTitleConnection(L"SCOTT@PROD - {work} - Script 1") ==
          std::optional<std::wstring>(L"SCOTT@PROD"));
}

TEST_CASE("SQLaneTitleConnection_WhenShortTitleIsNotConnected_ReturnsNothing")
{
    CHECK_FALSE(SQLaneTitleConnection(L"SQLane - Script 1").has_value());
    CHECK_FALSE(SQLaneTitleConnection(L"SQLane").has_value());
    CHECK_FALSE(SQLaneTitleConnection(L"SQLane - {a@b} - Script 1").has_value());
}

TEST_CASE("SQLaneFrameTitle_WhenConnected_IsTheConnection")
{
    CHECK(SQLaneFrameTitle(L"SCOTT@PROD", L"", false) == L"SCOTT@PROD");
}

TEST_CASE("SQLaneFrameTitle_WhenNotConnected_IsTheProductName")
{
    CHECK(SQLaneFrameTitle(L"", L"", false) == L"SQLane");
}

TEST_CASE("SQLaneFrameTitle_WhenWorkspaceIsOpenOrAutomated_AddsThem")
{
    CHECK(SQLaneFrameTitle(L"SCOTT@PROD", L"work", false) == L"SCOTT@PROD - {work}");
    CHECK(SQLaneFrameTitle(L"", L"", true) == L"SQLane (Automated)");
}

TEST_CASE("SQLaneTitleConnection_WhenNotConnected_ReturnsNothing")
{
    CHECK_FALSE(SQLaneTitleConnection(L"SQLane 2.1.0 x64").has_value());
    CHECK_FALSE(SQLaneTitleConnection(L"SQLane 2.1.0 x64 - {work}").has_value());
    CHECK_FALSE(SQLaneTitleConnection(L"").has_value());
}

TEST_CASE("SessionRows_WhenSQLaneIsConnected_LabelsItByItsTitle")
{
    const std::optional<FolderColor> red = FolderColor::Parse(L"#C00000");

    const std::vector<SessionRow> rows = SessionRows({SessionWindow{7, L"SCOTT@TEST - SQLane 2.1.0 x64"}},
                                                     {StartedSession{7, L"scott@prod", red}});

    CHECK(rows == std::vector<SessionRow>{SessionRow{7, L"SCOTT@TEST", red}});
}

TEST_CASE("SessionRows_WhenStartedSQLaneIsNotConnectedOrNotShown_KeepsTheLabelOfTheHub")
{
    const std::vector<SessionRow> rows =
        SessionRows({SessionWindow{7, L"SQLane 2.1.0 x64"}}, {StartedSession{7, L"scott@prod", std::nullopt},
                                                              StartedSession{9, L"app@test", std::nullopt}});

    CHECK(rows == std::vector<SessionRow>{SessionRow{7, L"scott@prod", std::nullopt},
                                          SessionRow{9, L"app@test", std::nullopt}});
}

TEST_CASE("SessionRows_WhenSQLaneWasNotStartedByTheHub_ListsItAfterTheOthersByProcess")
{
    const std::vector<SessionRow> rows =
        SessionRows({SessionWindow{30, L"SQLane 2.1.0 x64"}, SessionWindow{12, L"APP@DEV - SQLane 2.1.0 x64"},
                     SessionWindow{40, L"SCOTT@PROD - SQLane 2.1.0 x64"}},
                    {StartedSession{40, L"scott@prod", std::nullopt}});

    CHECK(rows == std::vector<SessionRow>{SessionRow{40, L"SCOTT@PROD", std::nullopt},
                                          SessionRow{12, L"APP@DEV", std::nullopt},
                                          SessionRow{30, L"SQLane (not connected)", std::nullopt}});
}

namespace {

std::vector<SessionRow> SwitcherRows()
{
    return {SessionRow{1, L"SCOTT@PROD", std::nullopt}, SessionRow{2, L"APP@TEST", std::nullopt},
            SessionRow{3, L"SCOTT@TEST", std::nullopt}};
}

} // namespace

TEST_CASE("FilterSessionRows_WhenFilterIsBlank_KeepsEveryRow")
{
    const std::vector<SessionRow> rows = SwitcherRows();
    CHECK(FilterSessionRows(rows, L"  ") == rows);
}

TEST_CASE("FilterSessionRows_WhenFilterIsOneWord_KeepsTheLabelsHoldingItWithoutRegardToCase")
{
    const std::vector<SessionRow> rows = SwitcherRows();
    CHECK(FilterSessionRows(rows, L"test") == std::vector<SessionRow>{rows.at(1), rows.at(2)});
}

TEST_CASE("FilterSessionRows_WhenFilterHasSeveralWords_KeepsTheLabelsHoldingEachOfThem")
{
    const std::vector<SessionRow> rows = SwitcherRows();
    CHECK(FilterSessionRows(rows, L"test scott") == std::vector<SessionRow>{rows.at(2)});
    CHECK(FilterSessionRows(rows, L"prod app").empty());
}
