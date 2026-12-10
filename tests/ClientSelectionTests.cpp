#include "ConnectData/ClientSelection.h"

#include <doctest/doctest.h>

#include <optional>
#include <string>

using ClientSelection::Decide;
using ClientSelection::Decision;
using ClientSelection::Step;

TEST_CASE("Decide_WhenConnectionHasNoClient_KeepsTheEnvironment")
{
    CHECK(Decide(L"", false, std::nullopt, L"") == Decision{Step::KeepEnvironment, L""});
}

TEST_CASE("Decide_WhenConnectionHasNoClientAndOciIsLoadedWithOne_KeepsThatClient")
{
    CHECK(Decide(L"", false, std::wstring(L"Oracle 19"), L"") ==
          Decision{Step::KeepEnvironment, L"Oracle 19"});
}

TEST_CASE("Decide_WhenClientIsNotDeclared_KeepsTheEnvironment")
{
    CHECK(Decide(L"Gone", false, std::nullopt, L"") == Decision{Step::KeepEnvironment, L""});
}

TEST_CASE("Decide_WhenOciIsNotLoaded_AppliesTheClientOfTheConnection")
{
    CHECK(Decide(L"Oracle 19", true, std::nullopt, L"") == Decision{Step::ApplyClient, L"Oracle 19"});
}

TEST_CASE("Decide_WhenTheHubAlreadyGaveTheClient_KeepsTheEnvironment")
{
    CHECK(Decide(L"Oracle 19", true, std::nullopt, L"Oracle 19") ==
          Decision{Step::KeepEnvironment, L"Oracle 19"});
}

TEST_CASE("Decide_WhenTheHubGaveAnotherClientAndOciIsNotLoaded_AppliesTheClientOfTheConnection")
{
    CHECK(Decide(L"Oracle 21", true, std::nullopt, L"Oracle 19") ==
          Decision{Step::ApplyClient, L"Oracle 21"});
}

TEST_CASE("Decide_WhenOciIsLoadedWithTheSameClient_KeepsTheEnvironment")
{
    CHECK(Decide(L"Oracle 19", true, std::wstring(L"Oracle 19"), L"") ==
          Decision{Step::KeepEnvironment, L"Oracle 19"});
}

TEST_CASE("Decide_WhenOciIsLoadedWithAnotherClient_OpensTheConnectionElsewhere")
{
    CHECK(Decide(L"Oracle 21", true, std::wstring(L"Oracle 19"), L"") ==
          Decision{Step::OpenElsewhere, L"Oracle 19"});
}

TEST_CASE("Decide_WhenOciIsLoadedFromThePathAndTheConnectionHasAClient_OpensTheConnectionElsewhere")
{
    CHECK(Decide(L"Oracle 19", true, std::wstring(), L"") == Decision{Step::OpenElsewhere, L""});
}
