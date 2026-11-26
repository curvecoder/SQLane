// DPAPI and CNG exist on Windows only: under Linux this file compiles to nothing, like the ciphers it tests.
#ifdef _WIN32

#include "ConnectData/Base64Text.h"
#include "ConnectData/DpapiCipher.h"
#include "ConnectData/MasterKeyCipher.h"
#include "ConnectData/ProtectedValue.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

using ConnectSecrets::DecodeBase64;
using ConnectSecrets::DpapiCipher;
using ConnectSecrets::EncodeBase64;
using ConnectSecrets::MasterKeyCipher;
using ConnectSecrets::ProtectedValue;
using ConnectSecrets::Protection;

namespace {

// Far below MasterKeyCipher::ITERATIONS, so that the tests that derive several keys stay fast; the count
// changes the cost of a guess, not the behaviour checked here.
constexpr unsigned long TEST_ITERATIONS = 1000;

const std::vector<unsigned char>& Salt()
{
    static const std::vector<unsigned char> salt(MasterKeyCipher::SALT_SIZE, 0x5A);
    return salt;
}

// The stored value with one bit of its payload flipped, still valid base64.
std::string Altered(const std::string& stored, std::size_t byteIndex)
{
    const ProtectedValue value = ProtectedValue::Parse(stored);
    std::vector<unsigned char> bytes = DecodeBase64(value.payload).value_or(std::vector<unsigned char>{});
    REQUIRE(byteIndex < bytes.size());
    bytes.at(byteIndex) ^= 0x01U;
    return ProtectedValue::Compose(value.protection, EncodeBase64(bytes));
}

} // namespace

TEST_CASE("DpapiCipher_Seal_WhenOpenedAgain_ReturnsThePlainText")
{
    const DpapiCipher cipher;

    const std::string stored = cipher.Seal("tiger");

    CHECK(ProtectedValue::Parse(stored).protection == Protection::Dpapi);
    CHECK(stored.find("tiger") == std::string::npos);
    CHECK(cipher.Open(stored) == std::optional<std::string>("tiger"));
}

TEST_CASE("DpapiCipher_Seal_WhenThePlainTextIsEmpty_OpensToAnEmptyText")
{
    const DpapiCipher cipher;

    CHECK(cipher.Open(cipher.Seal("")) == std::optional<std::string>(""));
}

TEST_CASE("DpapiCipher_Seal_WhenCalledTwiceOnTheSameText_ReturnsTwoDifferentValues")
{
    const DpapiCipher cipher;

    CHECK(cipher.Seal("tiger") != cipher.Seal("tiger"));
}

TEST_CASE("DpapiCipher_Open_WhenAByteOfThePayloadIsAltered_ReturnsNothing")
{
    const DpapiCipher cipher;
    const std::string stored = cipher.Seal("tiger");

    CHECK_FALSE(cipher.Open(Altered(stored, 60)).has_value());
}

TEST_CASE("DpapiCipher_Open_WhenTheValueIsOfAnotherProtection_ReturnsNothing")
{
    const DpapiCipher cipher;
    const MasterKeyCipher masterKey(L"secret", Salt(), TEST_ITERATIONS);

    CHECK_FALSE(cipher.Open(masterKey.Seal("tiger")).has_value());
    CHECK_FALSE(cipher.Open("q83vASNF").has_value());
    CHECK_FALSE(cipher.Open("sqlt2-dpapi:not base64").has_value());
}

TEST_CASE("MasterKeyCipher_Seal_WhenOpenedWithTheSamePasswordAndSalt_ReturnsThePlainText")
{
    const MasterKeyCipher sealing(L"secret", Salt(), TEST_ITERATIONS);
    const MasterKeyCipher opening(L"secret", Salt(), TEST_ITERATIONS);

    const std::string stored = sealing.Seal("tiger");

    CHECK(ProtectedValue::Parse(stored).protection == Protection::MasterKey);
    CHECK(stored.find("tiger") == std::string::npos);
    CHECK(opening.Open(stored) == std::optional<std::string>("tiger"));
    CHECK(opening.Open(sealing.Seal("")) == std::optional<std::string>(""));
}

TEST_CASE("MasterKeyCipher_Seal_WhenCalledTwiceOnTheSameText_ReturnsTwoDifferentValues")
{
    const MasterKeyCipher cipher(L"secret", Salt(), TEST_ITERATIONS);

    CHECK(cipher.Seal("tiger") != cipher.Seal("tiger"));
}

TEST_CASE("MasterKeyCipher_Open_WhenThePasswordIsWrong_ReturnsNothing")
{
    const MasterKeyCipher sealing(L"secret", Salt(), TEST_ITERATIONS);
    const MasterKeyCipher wrongPassword(L"Secret", Salt(), TEST_ITERATIONS);
    const MasterKeyCipher wrongSalt(L"secret", std::vector<unsigned char>(MasterKeyCipher::SALT_SIZE, 0x5B),
                                    TEST_ITERATIONS);
    const MasterKeyCipher wrongIterations(L"secret", Salt(), TEST_ITERATIONS + 1);

    const std::string stored = sealing.Seal("tiger");

    CHECK_FALSE(wrongPassword.Open(stored).has_value());
    CHECK_FALSE(wrongSalt.Open(stored).has_value());
    CHECK_FALSE(wrongIterations.Open(stored).has_value());
}

TEST_CASE("MasterKeyCipher_Open_WhenAByteOfTheNonceTextOrTagIsAltered_ReturnsNothing")
{
    const MasterKeyCipher cipher(L"secret", Salt(), TEST_ITERATIONS);
    const std::string stored = cipher.Seal("tiger");

    CHECK_FALSE(cipher.Open(Altered(stored, 0)).has_value());
    CHECK_FALSE(cipher.Open(Altered(stored, 12)).has_value());
    CHECK_FALSE(cipher.Open(Altered(stored, 20)).has_value());
}

TEST_CASE("MasterKeyCipher_Open_WhenTheValueIsMalformedOrOfAnotherProtection_ReturnsNothing")
{
    const MasterKeyCipher cipher(L"secret", Salt(), TEST_ITERATIONS);
    const DpapiCipher dpapi;

    CHECK_FALSE(cipher.Open(dpapi.Seal("tiger")).has_value());
    CHECK_FALSE(cipher.Open("q83vASNF").has_value());
    CHECK_FALSE(cipher.Open("sqlt2-key:not base64").has_value());
    CHECK_FALSE(
        cipher.Open(ProtectedValue::Compose(Protection::MasterKey, EncodeBase64({1, 2, 3}))).has_value());
}

TEST_CASE("MasterKeyCipher_NewSalt_WhenCalledTwice_ReturnsTwoDifferentSaltsOfTheExpectedSize")
{
    const std::vector<unsigned char> first = MasterKeyCipher::NewSalt();
    const std::vector<unsigned char> second = MasterKeyCipher::NewSalt();

    CHECK(first.size() == MasterKeyCipher::SALT_SIZE);
    CHECK(second.size() == MasterKeyCipher::SALT_SIZE);
    CHECK(first != second);
}

#endif // _WIN32
