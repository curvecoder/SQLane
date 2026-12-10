#include "ConnectData/ConnectionFolders.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using ConnectProfiles::Attributes;
using ConnectProfiles::BuildTree;
using ConnectProfiles::EffectiveClient;
using ConnectProfiles::FindOracleClient;
using ConnectProfiles::FolderColor;
using ConnectProfiles::FolderNode;
using ConnectProfiles::FolderOfNewConnection;
using ConnectProfiles::FolderPath;
using ConnectProfiles::FolderSettings;
using ConnectProfiles::HubPlacementOf;
using ConnectProfiles::InheritedColor;
using ConnectProfiles::InheritedDefaultClient;
using ConnectProfiles::IsShownIn;
using ConnectProfiles::OracleClient;
using ConnectProfiles::ReadFolder;
using ConnectProfiles::ReadOracleClient;
using ConnectProfiles::WriteFolder;
using ConnectProfiles::WriteOracleClient;

namespace {

using Values = std::map<std::string, std::wstring, std::less<>>;

FolderPath Path(const wchar_t* text)
{
    return FolderPath::Parse(text);
}

FolderSettings Declared(const wchar_t* path)
{
    return FolderSettings{Path(path), std::nullopt, L""};
}

// An XML element holding `values`, as ReadFolder and ReadOracleClient read it.
class FakeElement {
public:
    // Shared, so that copying the reader into a std::function cannot throw.
    explicit FakeElement(Values values) : m_values(std::make_shared<const Values>(std::move(values))) {}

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

ConnectProfiles::AttributeReader Element(Values values)
{
    return FakeElement(std::move(values));
}

// The element written with `attributes`.
ConnectProfiles::AttributeReader Written(const Attributes& attributes)
{
    return FakeElement(Values(attributes.begin(), attributes.end()));
}

} // namespace

TEST_CASE("Parse_WhenNamesHaveSpacesAndEmptyParts_KeepsTheTrimmedNames")
{
    const FolderPath path = Path(L" Production / Billing// Client A /");

    CHECK(path.Names() == std::vector<std::wstring>{L"Production", L"Billing", L"Client A"});
    CHECK(path.ToString() == L"Production/Billing/Client A");
}

TEST_CASE("Parse_WhenTextIsBlank_ReturnsTheRoot")
{
    CHECK(Path(L"  / ").IsRoot());
    CHECK(Path(L"").ToString().empty());
}

TEST_CASE("Parent_WhenPathHasTwoNames_ReturnsTheFirst")
{
    CHECK(Path(L"Production/Billing").Parent() == Path(L"Production"));
    CHECK(Path(L"Production").Parent().IsRoot());
    CHECK(FolderPath().Parent().IsRoot());
}

TEST_CASE("Ancestor_WhenDepthIsWithinThePath_KeepsTheFirstNames")
{
    const FolderPath path = Path(L"Production/Billing/Client A");

    CHECK(path.Ancestor(0).IsRoot());
    CHECK(path.Ancestor(2) == Path(L"Production/Billing"));
    CHECK(path.Ancestor(5) == path);
}

TEST_CASE("Child_WhenNameIsValid_AppendsTheTrimmedName")
{
    CHECK(Path(L"Production").Child(L" Billing ") == std::optional<FolderPath>(Path(L"Production/Billing")));
}

TEST_CASE("Child_WhenNameIsBlankOrHoldsASlash_ReturnsNothing")
{
    CHECK_FALSE(Path(L"Production").Child(L"  ").has_value());
    CHECK_FALSE(Path(L"Production").Child(L"Billing/Client A").has_value());
}

TEST_CASE("IsWithin_WhenFolderIsTheAncestorOrBelowIt_ReturnsTrue")
{
    CHECK(Path(L"Production/Billing").IsWithin(Path(L"Production")));
    CHECK(Path(L"Production").IsWithin(Path(L"Production")));
    CHECK(Path(L"Production").IsWithin(FolderPath()));
}

TEST_CASE("IsWithin_WhenFolderOnlySharesAPrefixOfAName_ReturnsFalse")
{
    CHECK_FALSE(Path(L"Production2").IsWithin(Path(L"Production")));
    CHECK_FALSE(Path(L"Production").IsWithin(Path(L"Production/Billing")));
}

TEST_CASE("Rebased_WhenFolderLiesWithinTheMovedOne_FollowsIt")
{
    const std::optional<FolderPath> moved =
        Path(L"Production/Billing/Client A")
            .Rebased(Path(L"Production/Billing"), Path(L"Archive/Billing 2025"));

    CHECK(moved == std::optional<FolderPath>(Path(L"Archive/Billing 2025/Client A")));
}

TEST_CASE("Rebased_WhenFolderLiesOutsideTheMovedOne_ReturnsNothing")
{
    CHECK_FALSE(Path(L"Test/Billing").Rebased(Path(L"Production"), Path(L"Archive")).has_value());
}

TEST_CASE("FolderColorParse_WhenTextIsHashAndSixHexDigits_ReturnsTheColor")
{
    CHECK(FolderColor::Parse(L"#E24b4A") == std::optional<FolderColor>(FolderColor{0xE2, 0x4B, 0x4A}));
    CHECK(FolderColor{0xE2, 0x4B, 0x4A}.ToString() == L"#E24B4A");
}

TEST_CASE("FolderColorParse_WhenTextIsMalformed_ReturnsNothing")
{
    CHECK_FALSE(FolderColor::Parse(L"E24B4A").has_value());
    CHECK_FALSE(FolderColor::Parse(L"#E24B4").has_value());
    CHECK_FALSE(FolderColor::Parse(L"#E24B4AA").has_value());
    CHECK_FALSE(FolderColor::Parse(L"#E24G4A").has_value());
    CHECK_FALSE(FolderColor::Parse(L"").has_value());
}

TEST_CASE("InheritedColor_WhenFolderHasNoColor_TakesTheNearestAncestors")
{
    const std::vector<FolderSettings> folders{
        {Path(L"Production"), FolderColor{0xE2, 0x4B, 0x4A}, L""},
        {Path(L"Production/Billing"), std::nullopt, L""},
        {Path(L"Production/Billing/Client A"), FolderColor{0x1D, 0x9E, 0x75}, L""},
    };

    CHECK(InheritedColor(folders, Path(L"Production/Billing/Client B")) == FolderColor{0xE2, 0x4B, 0x4A});
    CHECK(InheritedColor(folders, Path(L"Production/Billing/Client A/Day")) == FolderColor{0x1D, 0x9E, 0x75});
    CHECK_FALSE(InheritedColor(folders, Path(L"Test")).has_value());
}

TEST_CASE("EffectiveClient_WhenConnectionNamesNone_TakesTheClientOfItsFolder")
{
    const std::vector<FolderSettings> folders{{Path(L"Production"), std::nullopt, L"Oracle 19"}};

    CHECK(EffectiveClient(L"", folders, Path(L"Production/Billing")) == L"Oracle 19");
    CHECK(EffectiveClient(L"", folders, Path(L"Test")).empty());
}

TEST_CASE("EffectiveClient_WhenConnectionNamesOne_KeepsItsOwn")
{
    const std::vector<FolderSettings> folders{{Path(L"Production"), std::nullopt, L"Oracle 19"}};

    CHECK(EffectiveClient(L"Oracle 23", folders, Path(L"Production")) == L"Oracle 23");
}

TEST_CASE("InheritedDefaultClient_WhenFolderNamesNone_TakesTheNearestAncestors")
{
    const std::vector<FolderSettings> folders{
        {Path(L"Production"), std::nullopt, L"Oracle 19"},
        {Path(L"Production/Legacy"), std::nullopt, L"Oracle 11"},
    };

    CHECK(InheritedDefaultClient(folders, Path(L"Production/Billing")) == L"Oracle 19");
    CHECK(InheritedDefaultClient(folders, Path(L"Production/Legacy/Payroll")) == L"Oracle 11");
    CHECK(InheritedDefaultClient(folders, Path(L"Test")).empty());
}

TEST_CASE("BuildTree_WhenConnectionsNameUndeclaredFolders_CreatesThemAndTheirAncestors")
{
    const FolderNode root =
        BuildTree({}, {Path(L"Production/Billing"), FolderPath(), Path(L"Production/Billing")});

    CHECK(root.connections == std::vector<std::size_t>{1});
    REQUIRE(root.folders.size() == 1);
    const FolderNode& production = root.folders.front();
    CHECK(production.path == Path(L"Production"));
    CHECK(production.connections.empty());
    REQUIRE(production.folders.size() == 1);
    CHECK(production.folders.front().path == Path(L"Production/Billing"));
    CHECK(production.folders.front().connections == std::vector<std::size_t>{0, 2});
}

TEST_CASE("BuildTree_WhenFoldersAreDeclaredEmpty_KeepsThemSortedByName")
{
    const FolderNode root =
        BuildTree({Declared(L"Test"), Declared(L"Development"), Declared(L"Production/Payroll")},
                  {Path(L"Production/Billing")});

    REQUIRE(root.folders.size() == 3);
    CHECK(root.folders.at(0).path == Path(L"Development"));
    CHECK(root.folders.at(1).path == Path(L"Production"));
    CHECK(root.folders.at(2).path == Path(L"Test"));
    REQUIRE(root.folders.at(1).folders.size() == 2);
    CHECK(root.folders.at(1).folders.at(0).path == Path(L"Production/Billing"));
    CHECK(root.folders.at(1).folders.at(1).path == Path(L"Production/Payroll"));
}

TEST_CASE("ReadFolder_WhenElementHasPathColorAndClient_ReturnsTheSettings")
{
    const std::optional<FolderSettings> folder = ReadFolder(
        Element({{"Path", L"Production/Billing"}, {"Color", L"#E24B4A"}, {"DefaultClient", L"Oracle 19"}}));

    CHECK(folder == std::optional<FolderSettings>(FolderSettings{
                        Path(L"Production/Billing"), FolderColor{0xE2, 0x4B, 0x4A}, L"Oracle 19"}));
}

TEST_CASE("ReadFolder_WhenColorIsMalformed_ReadsTheFolderWithoutColor")
{
    const std::optional<FolderSettings> folder =
        ReadFolder(Element({{"Path", L"Production"}, {"Color", L"red"}}));

    CHECK(folder == std::optional<FolderSettings>(Declared(L"Production")));
}

TEST_CASE("ReadFolder_WhenPathIsMissingOrNamesTheRoot_ReturnsNothing")
{
    CHECK_FALSE(ReadFolder(Element({{"Color", L"#E24B4A"}})).has_value());
    CHECK_FALSE(ReadFolder(Element({{"Path", L" / "}})).has_value());
}

TEST_CASE("WriteFolder_WhenReadBack_GivesTheSameSettings")
{
    const FolderSettings folder{Path(L"Production/Billing"), FolderColor{0x12, 0xAB, 0x00}, L"Oracle 19"};

    CHECK(ReadFolder(Written(WriteFolder(folder))) == std::optional<FolderSettings>(folder));
}

TEST_CASE("WriteFolder_WhenColorAndClientAreUnset_WritesOnlyThePath")
{
    CHECK(WriteFolder(Declared(L"Production")) == Attributes{{"Path", L"Production"}});
}

TEST_CASE("ReadOracleClient_WhenElementIsComplete_ReturnsTheClient")
{
    const std::optional<OracleClient> client =
        ReadOracleClient(Element({{"Name", L"Oracle 19"},
                                  {"BinFolder", L"C:\\oracle\\19\\bin"},
                                  {"OracleHome", L"C:\\oracle\\19"},
                                  {"TnsAdmin", L"C:\\oracle\\network\\admin"},
                                  {"NlsLang", L"FRENCH_FRANCE.AL32UTF8"}}));

    CHECK(client == std::optional<OracleClient>(OracleClient{L"Oracle 19", L"C:\\oracle\\19\\bin",
                                                             L"C:\\oracle\\19", L"C:\\oracle\\network\\admin",
                                                             L"FRENCH_FRANCE.AL32UTF8"}));
}

TEST_CASE("ReadOracleClient_WhenNameIsMissingOrBlank_ReturnsNothing")
{
    CHECK_FALSE(ReadOracleClient(Element({{"BinFolder", L"C:\\oracle\\19\\bin"}})).has_value());
    CHECK_FALSE(ReadOracleClient(Element({{"Name", L"  "}})).has_value());
}

TEST_CASE("WriteOracleClient_WhenReadBack_GivesTheSameClient")
{
    const OracleClient client{L"Instant 21", L"C:\\instantclient_21", L"", L"D:\\tns", L""};

    CHECK(ReadOracleClient(Written(WriteOracleClient(client))) == std::optional<OracleClient>(client));
}

TEST_CASE("FindOracleClient_WhenNameMatchesExactly_ReturnsTheClient")
{
    const std::vector<OracleClient> clients{{L"Oracle 19", L"", L"", L"", L""},
                                            {L"Oracle 11", L"", L"", L"", L""}};

    CHECK(FindOracleClient(clients, L"Oracle 11") == &clients.at(1));
    CHECK(FindOracleClient(clients, L"oracle 11") == nullptr);
    CHECK(FindOracleClient(clients, L"") == nullptr);
}

TEST_CASE("HubPlacementOf_WhenElementHasSomePlacementAttributes_ReturnsThoseInOrder")
{
    const Attributes placement = HubPlacementOf(
        Element({{"User", L"APP"}, {"NlsLang", L"AMERICAN_AMERICA.UTF8"}, {"Folder", L"Prod/Billing"}}));

    CHECK(placement == Attributes{{"Folder", L"Prod/Billing"}, {"NlsLang", L"AMERICAN_AMERICA.UTF8"}});
}

TEST_CASE("HubPlacementOf_WhenElementHasNone_ReturnsNothing")
{
    CHECK(HubPlacementOf(Element({{"User", L"APP"}, {"Alias", L"PROD"}})).empty());
}

TEST_CASE("IsShownIn_WhenNoFolderIsChosen_ShowsEveryConnection")
{
    CHECK(IsShownIn(L"", std::nullopt));
    CHECK(IsShownIn(L"Prod/Billing", std::nullopt));
}

TEST_CASE("IsShownIn_WhenAFolderIsChosen_ShowsItsConnectionsAndThoseOfItsSubfolders")
{
    const std::optional<FolderPath> shown = FolderPath::Parse(L"Prod");

    CHECK(IsShownIn(L"Prod", shown));
    CHECK(IsShownIn(L" Prod / Billing ", shown));
    CHECK_FALSE(IsShownIn(L"Production", shown));
    CHECK_FALSE(IsShownIn(L"", shown));
}

TEST_CASE("FolderOfNewConnection_WhenAFolderIsChosen_ReturnsThatFolder")
{
    CHECK(FolderOfNewConnection(FolderPath::Parse(L"Prod / Billing"), L"Test") == L"Prod/Billing");
}

// With every connection shown, a connection saved from another keeps the folder of the one it came from.
TEST_CASE("FolderOfNewConnection_WhenNoFolderIsChosen_KeepsTheFolderItCameFrom")
{
    CHECK(FolderOfNewConnection(std::nullopt, L"Test") == L"Test");
    CHECK(FolderOfNewConnection(std::nullopt, L"").empty());
}
