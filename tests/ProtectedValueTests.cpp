#include "ConnectData/ProtectedValue.h"

#include <doctest/doctest.h>

#include <string>

using ConnectSecrets::ProtectedValue;
using ConnectSecrets::Protection;

TEST_CASE("Parse_WhenTheValueHasTheDpapiPrefix_ReturnsDpapiAndThePayload")
{
    const ProtectedValue value = ProtectedValue::Parse("sqlt2-dpapi:AQID");

    CHECK(value.protection == Protection::Dpapi);
    CHECK(value.payload == "AQID");
}

TEST_CASE("Parse_WhenTheValueHasTheMasterKeyPrefix_ReturnsMasterKeyAndThePayload")
{
    const ProtectedValue value = ProtectedValue::Parse("sqlt2-key:BAUG");

    CHECK(value.protection == Protection::MasterKey);
    CHECK(value.payload == "BAUG");
}

TEST_CASE("Parse_WhenTheValueHasNoKnownPrefix_ReturnsLegacyAndTheWholeValue")
{
    CHECK(ProtectedValue::Parse("q83vASNF").protection == Protection::Legacy);
    CHECK(ProtectedValue::Parse("q83vASNF").payload == "q83vASNF");
    CHECK(ProtectedValue::Parse("sqlt3-key:AQID").protection == Protection::Legacy);
    CHECK(ProtectedValue::Parse("sqlt3-key:AQID").payload == "sqlt3-key:AQID");
}

TEST_CASE("Parse_WhenTheValueIsEmpty_ReturnsLegacyWithAnEmptyPayload")
{
    const ProtectedValue value = ProtectedValue::Parse("");

    CHECK(value.protection == Protection::Legacy);
    CHECK(value.payload.empty());
}

TEST_CASE("Compose_WhenGivenANewProtection_PrefixesThePayloadSoThatParseReturnsIt")
{
    const std::string dpapi = ProtectedValue::Compose(Protection::Dpapi, "AQID");
    const std::string masterKey = ProtectedValue::Compose(Protection::MasterKey, "BAUG");

    CHECK(dpapi == "sqlt2-dpapi:AQID");
    CHECK(masterKey == "sqlt2-key:BAUG");
    CHECK(ProtectedValue::Parse(dpapi).protection == Protection::Dpapi);
    CHECK(ProtectedValue::Parse(masterKey).payload == "BAUG");
}

TEST_CASE("Compose_WhenGivenTheLegacyProtection_ReturnsThePayloadUnchanged")
{
    CHECK(ProtectedValue::Compose(Protection::Legacy, "q83vASNF") == "q83vASNF");
}
