#include "ConnectData/ConnectionFolders.h"
#include "ConnectData/LaunchEnvironment.h"

#include <doctest/doctest.h>

#include <initializer_list>
#include <string>
#include <vector>

using ConnectProfiles::OracleClient;
using LaunchEnvironment::ForClient;
using LaunchEnvironment::NameClient;
using LaunchEnvironment::ParseBlock;
using LaunchEnvironment::ToBlock;
using LaunchEnvironment::Variable;

namespace {

std::wstring Block(std::initializer_list<const wchar_t*> entries)
{
    std::wstring block;
    for (const wchar_t* entry : entries) {
        block += entry;
        block += L'\0';
    }
    block += L'\0';
    return block;
}

const std::wstring* Value(const std::vector<Variable>& variables, const wchar_t* name)
{
    for (const Variable& variable : variables) {
        if (variable.name == name) {
            return &variable.value;
        }
    }
    return nullptr;
}

} // namespace

TEST_CASE("ParseBlock_WhenBlockHoldsVariables_SplitsNamesAndValues")
{
    const std::vector<Variable> variables =
        ParseBlock(Block({L"=C:=C:\\work", L"Path=C:\\Windows", L"EMPTY="}));

    CHECK(variables ==
          std::vector<Variable>{{L"=C:", L"C:\\work"}, {L"Path", L"C:\\Windows"}, {L"EMPTY", L""}});
}

TEST_CASE("ParseBlock_WhenValueHoldsAnEqualSign_KeepsItInTheValue")
{
    const std::vector<Variable> variables = ParseBlock(Block({L"OPTIONS=a=b"}));

    CHECK(variables == std::vector<Variable>{{L"OPTIONS", L"a=b"}});
}

TEST_CASE("ParseBlock_WhenBlockIsEmpty_ReturnsNoVariable")
{
    CHECK(ParseBlock(Block({})).empty());
    CHECK(ParseBlock(L"").empty());
}

TEST_CASE("ForClient_WhenClientHasABinFolder_PutsItInFrontOfTheInheritedPath")
{
    const OracleClient client{L"Oracle 19", L"C:\\oracle\\19\\bin", L"", L"", L""};

    const std::vector<Variable> variables = ForClient({{L"Path", L"C:\\Windows"}}, client, L"");

    CHECK(variables == std::vector<Variable>{{L"Path", L"C:\\oracle\\19\\bin;C:\\Windows"}});
}

TEST_CASE("ForClient_WhenNoPathIsInherited_SetsPathToTheBinFolder")
{
    const OracleClient client{L"Oracle 19", L"C:\\oracle\\19\\bin", L"", L"", L""};

    const std::vector<Variable> variables = ForClient({}, client, L"");

    REQUIRE(Value(variables, L"PATH") != nullptr);
    CHECK(*Value(variables, L"PATH") == L"C:\\oracle\\19\\bin");
}

TEST_CASE("ForClient_WhenClientSetsOracleVariables_ReplacesTheInheritedOnesWhateverTheirCase")
{
    const OracleClient client{L"Oracle 19", L"", L"C:\\oracle\\19", L"D:\\tns", L"AMERICAN_AMERICA.AL32UTF8"};

    const std::vector<Variable> variables =
        ForClient({{L"oracle_home", L"C:\\oracle\\11"}, {L"TNS_ADMIN", L"C:\\old"}}, client, L"");

    REQUIRE(Value(variables, L"oracle_home") != nullptr);
    CHECK(*Value(variables, L"oracle_home") == L"C:\\oracle\\19");
    CHECK(*Value(variables, L"TNS_ADMIN") == L"D:\\tns");
    REQUIRE(Value(variables, L"NLS_LANG") != nullptr);
    CHECK(*Value(variables, L"NLS_LANG") == L"AMERICAN_AMERICA.AL32UTF8");
    CHECK(variables.size() == 3);
}

TEST_CASE("ForClient_WhenClientLeavesValuesEmpty_KeepsTheInheritedOnes")
{
    const OracleClient client{L"System", L"", L"", L"", L""};
    const std::vector<Variable> inherited{{L"TNS_ADMIN", L"C:\\tns"}, {L"Path", L"C:\\Windows"}};

    CHECK(ForClient(inherited, client, L"") == inherited);
}

TEST_CASE("ForClient_WhenConnectionGivesItsNlsLang_PrefersItToTheClients")
{
    const OracleClient client{L"Oracle 19", L"", L"", L"", L"AMERICAN_AMERICA.AL32UTF8"};

    const std::vector<Variable> variables = ForClient({}, client, L"FRENCH_FRANCE.WE8MSWIN1252");

    REQUIRE(Value(variables, L"NLS_LANG") != nullptr);
    CHECK(*Value(variables, L"NLS_LANG") == L"FRENCH_FRANCE.WE8MSWIN1252");
}

TEST_CASE("ToBlock_WhenVariablesAreUnsorted_SortsThemWithoutRegardToCase")
{
    const std::wstring block = ToBlock({{L"path", L"C:\\Windows"}, {L"NLS_LANG", L"x"}, {L"=C:", L"C:\\"}});

    CHECK(block == Block({L"=C:=C:\\", L"NLS_LANG=x", L"path=C:\\Windows"}));
}

TEST_CASE("ToBlock_WhenNoVariable_ReturnsTheEmptyBlock")
{
    CHECK(ToBlock({}) == std::wstring(2, L'\0'));
}

TEST_CASE("ToBlock_WhenParsedBack_GivesTheSameVariables")
{
    const std::vector<Variable> variables{{L"A", L"1"}, {L"b", L"x=y"}};

    CHECK(ParseBlock(ToBlock(variables)) == variables);
}

TEST_CASE("NameClient_WhenClientIsNamed_SetsTheClientVariable")
{
    const std::vector<Variable> variables = NameClient({{L"Path", L"C:\\Windows"}}, L"Oracle 19");

    CHECK(variables ==
          std::vector<Variable>{{L"Path", L"C:\\Windows"}, {L"SQLANE_ORACLE_CLIENT", L"Oracle 19"}});
}

TEST_CASE("NameClient_WhenTheVariableIsInherited_ReplacesItWhateverItsCase")
{
    const std::vector<Variable> variables =
        NameClient({{L"sqlane_oracle_client", L"Oracle 11"}}, L"Oracle 19");

    CHECK(variables == std::vector<Variable>{{L"sqlane_oracle_client", L"Oracle 19"}});
}

TEST_CASE("NameClient_WhenNoClientIsNamed_RemovesTheInheritedVariable")
{
    const std::vector<Variable> variables =
        NameClient({{L"SQLANE_ORACLE_CLIENT", L"Oracle 19"}, {L"Path", L"C:\\Windows"}}, L"");

    CHECK(variables == std::vector<Variable>{{L"Path", L"C:\\Windows"}});
}
