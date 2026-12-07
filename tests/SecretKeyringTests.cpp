#include "ConnectData/Base64Text.h"
#include "ConnectData/ProtectedValue.h"
#include "ConnectData/SecretCipher.h"
#include "ConnectData/SecretKeyring.h"

#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

using ConnectSecrets::DecodeBase64;
using ConnectSecrets::EncodeBase64;
using ConnectSecrets::IterationCounts;
using ConnectSecrets::KeyParameters;
using ConnectSecrets::OpenFailure;
using ConnectSecrets::ProtectedValue;
using ConnectSecrets::Protection;
using ConnectSecrets::SecretCipher;
using ConnectSecrets::SecretKeyring;

namespace {

// A cipher whose stored form shows what sealed it: "<key>|<plain>" in base64 behind the prefix. It opens a
// value only when the key matches, as a real cipher fails on another key.
class FakeCipher final : public SecretCipher {
public:
    FakeCipher(Protection protection, std::string key) : m_protection(protection), m_key(std::move(key)) {}

    [[nodiscard]] std::string Seal(std::string_view plain) const override
    {
        const std::string text = m_key + "|" + std::string(plain);
        return ProtectedValue::Compose(m_protection, EncodeBase64({text.begin(), text.end()}));
    }

    [[nodiscard]] std::optional<std::string> Open(std::string_view stored) const override
    {
        const ProtectedValue value = ProtectedValue::Parse(stored);
        const std::optional<std::vector<unsigned char>> bytes = DecodeBase64(value.payload);
        if (value.protection != m_protection || !bytes) {
            return std::nullopt;
        }
        const std::string text(bytes->begin(), bytes->end());
        const std::string prefix = m_key + "|";
        if (text.compare(0, prefix.size(), prefix) != 0) {
            return std::nullopt;
        }
        return text.substr(prefix.size());
    }

private:
    Protection m_protection;
    std::string m_key;
};

// The test passwords are ASCII: each character keeps its value.
std::string Narrow(std::wstring_view text)
{
    std::string narrow;
    narrow.reserve(text.size());
    for (const wchar_t character : text) {
        narrow += static_cast<char>(character);
    }
    return narrow;
}

std::string SaltText(const KeyParameters& parameters)
{
    return {parameters.salt.begin(), parameters.salt.end()};
}

// The n-th salt the fixture draws: "salt<n>" padded to the 16 bytes of a real salt.
std::string NthSalt(int number)
{
    std::string salt = "salt" + std::to_string(number);
    salt.resize(SecretKeyring::MIN_SALT_SIZE, '.');
    return salt;
}

// The keyring under test, with fake ciphers: the DPAPI one keyed "account", the master key one keyed by the
// password, salt and iterations it was derived from, the legacy reader accepting the password "none" only.
struct Fixture {
    int derivations = 0;
    int salts = 0;
    std::string account = "account";
    SecretKeyring keyring{
        [this] { return std::make_unique<FakeCipher>(Protection::Dpapi, account); },
        [this](std::wstring_view password, const KeyParameters& parameters) {
            ++derivations;
            return std::make_unique<FakeCipher>(Protection::MasterKey,
                                                Narrow(password) + "/" + SaltText(parameters) + "/" +
                                                    std::to_string(parameters.iterations));
        },
        [](std::wstring_view password, std::string_view stored) -> std::optional<std::string> {
            if (password != L"none") {
                return std::nullopt;
            }
            return "legacy:" + std::string(stored);
        },
        [this] {
            ++salts;
            const std::string salt = NthSalt(salts);
            return std::vector<unsigned char>(salt.begin(), salt.end());
        },
        IterationCounts{7, 7}};

    // Why the value does not open under these parameters, or nothing when it opens.
    [[nodiscard]] std::optional<OpenFailure> FailureWith(const KeyParameters& parameters,
                                                         const std::string& stored)
    {
        keyring.SetKeyParameters(parameters);
        const std::variant<std::string, OpenFailure> opened = keyring.Open(L"secret", stored);
        if (const OpenFailure* failure = std::get_if<OpenFailure>(&opened)) {
            return *failure;
        }
        return std::nullopt;
    }

    [[nodiscard]] static std::string Text(const std::variant<std::string, OpenFailure>& opened)
    {
        const std::string* text = std::get_if<std::string>(&opened);
        return text != nullptr ? *text : "<failure>";
    }
};

} // namespace

TEST_CASE("Seal_WhenThePasswordIsEmpty_ProtectsWithDpapi")
{
    Fixture fixture;

    const std::string stored = fixture.keyring.Seal(L"", "tiger");

    CHECK(ProtectedValue::Parse(stored).protection == Protection::Dpapi);
    CHECK(fixture.Text(fixture.keyring.Open(L"", stored)) == "tiger");
    CHECK(fixture.derivations == 0);
    CHECK(fixture.keyring.GetKeyParameters().salt.empty());
}

TEST_CASE("Seal_WhenAPasswordIsGivenForTheFirstTime_DrawsASaltAndProtectsWithTheMasterKey")
{
    Fixture fixture;

    const std::string stored = fixture.keyring.Seal(L"secret", "tiger");

    CHECK(ProtectedValue::Parse(stored).protection == Protection::MasterKey);
    CHECK(SaltText(fixture.keyring.GetKeyParameters()) == NthSalt(1));
    CHECK(fixture.keyring.GetKeyParameters().iterations == 7);
    CHECK(fixture.Text(fixture.keyring.Open(L"secret", stored)) == "tiger");
}

TEST_CASE("Seal_WhenCalledAgainWithTheSamePassword_DerivesTheKeyOnce")
{
    Fixture fixture;

    const std::string first = fixture.keyring.Seal(L"secret", "a");
    const std::string second = fixture.keyring.Seal(L"secret", "b");

    CHECK(fixture.derivations == 1);
    CHECK(fixture.salts == 1);
    CHECK(fixture.Text(fixture.keyring.Open(L"secret", first)) == "a");
    CHECK(fixture.Text(fixture.keyring.Open(L"secret", second)) == "b");
    CHECK(fixture.derivations == 1);
}

TEST_CASE("Seal_WhenThePasswordChanges_DerivesANewKeyWithTheSameSalt")
{
    Fixture fixture;
    const std::string first = fixture.keyring.Seal(L"secret", "a");

    const std::string second = fixture.keyring.Seal(L"other", "b");

    CHECK(fixture.derivations == 2);
    CHECK(fixture.salts == 1);
    CHECK(std::holds_alternative<OpenFailure>(fixture.keyring.Open(L"other", first)));
    CHECK(fixture.Text(fixture.keyring.Open(L"other", second)) == "b");
}

TEST_CASE("RenewKey_WhenCalled_DrawsANewSaltAndTheCurrentIterationsForTheNextSeal")
{
    Fixture fixture;
    const std::string before = fixture.keyring.Seal(L"secret", "a");

    fixture.keyring.RenewKey();
    const std::string after = fixture.keyring.Seal(L"secret", "b");

    CHECK(SaltText(fixture.keyring.GetKeyParameters()) == NthSalt(2));
    CHECK(fixture.derivations == 2);
    CHECK(std::holds_alternative<OpenFailure>(fixture.keyring.Open(L"secret", before)));
    CHECK(fixture.Text(fixture.keyring.Open(L"secret", after)) == "b");
}

TEST_CASE("SetKeyParameters_WhenGivenTheParametersOfAFile_OpensItsValuesWithThem")
{
    Fixture writer;
    const std::string stored = writer.keyring.Seal(L"secret", "tiger");
    Fixture reader;

    reader.keyring.SetKeyParameters(KeyParameters{writer.keyring.GetKeyParameters().salt, 7});

    CHECK(reader.Text(reader.keyring.Open(L"secret", stored)) == "tiger");
    CHECK(reader.salts == 0);
}

TEST_CASE("ForgetKey_WhenCalled_ClearsTheParametersSoThatTheNextMasterKeySealDrawsASalt")
{
    Fixture fixture;
    static_cast<void>(fixture.keyring.Seal(L"secret", "a"));

    fixture.keyring.ForgetKey();

    CHECK(fixture.keyring.GetKeyParameters().salt.empty());
    CHECK(fixture.keyring.GetKeyParameters().iterations == 0);
    static_cast<void>(fixture.keyring.Seal(L"secret", "b"));
    CHECK(SaltText(fixture.keyring.GetKeyParameters()) == NthSalt(2));
}

TEST_CASE("Open_WhenTheValueIsDpapi_OpensItWhateverThePassword")
{
    Fixture fixture;
    const std::string stored = fixture.keyring.Seal(L"", "tiger");

    CHECK(fixture.Text(fixture.keyring.Open(L"secret", stored)) == "tiger");
}

TEST_CASE("Open_WhenDpapiCannotOpenTheValue_ReturnsUnreadable")
{
    Fixture fixture;
    const std::string stored = fixture.keyring.Seal(L"", "tiger");
    fixture.account = "another account";

    const auto opened = fixture.keyring.Open(L"", stored);

    REQUIRE(std::holds_alternative<OpenFailure>(opened));
    CHECK(std::get<OpenFailure>(opened) == OpenFailure::Unreadable);
}

TEST_CASE("Open_WhenTheMasterKeyPasswordIsWrongOrEmpty_ReturnsWrongPassword")
{
    Fixture fixture;
    const std::string stored = fixture.keyring.Seal(L"secret", "tiger");

    const auto wrong = fixture.keyring.Open(L"Secret", stored);
    const auto empty = fixture.keyring.Open(L"", stored);

    REQUIRE(std::holds_alternative<OpenFailure>(wrong));
    CHECK(std::get<OpenFailure>(wrong) == OpenFailure::WrongPassword);
    REQUIRE(std::holds_alternative<OpenFailure>(empty));
    CHECK(std::get<OpenFailure>(empty) == OpenFailure::WrongPassword);
}

TEST_CASE("Open_WhenTheValueIsLegacyAndThePasswordIsEmpty_ReadsItWithTheOriginalDefaultPassword")
{
    Fixture fixture;
    fixture.keyring.SetLegacyAccepted(true);

    CHECK(fixture.Text(fixture.keyring.Open(L"", "q83vASNF")) == "legacy:q83vASNF");
    CHECK(SecretKeyring::LEGACY_DEFAULT_PASSWORD == L"none");
}

TEST_CASE("Open_WhenTheValueIsLegacyAndThePasswordIsWrong_ReturnsWrongPassword")
{
    Fixture fixture;
    fixture.keyring.SetLegacyAccepted(true);

    const auto opened = fixture.keyring.Open(L"secret", "q83vASNF");

    REQUIRE(std::holds_alternative<OpenFailure>(opened));
    CHECK(std::get<OpenFailure>(opened) == OpenFailure::WrongPassword);
}

TEST_CASE("Open_WhenTheValueIsEmpty_ReturnsAnEmptyTextWithoutAnyCipher")
{
    Fixture fixture;

    CHECK(fixture.Text(fixture.keyring.Open(L"secret", "")) == "");
    CHECK(fixture.derivations == 0);
}

TEST_CASE(
    "Open_WhenTheValueIsLegacyAndLegacyIsNotAccepted_ReturnsLegacyNotAcceptedEvenWithTheDefaultPassword")
{
    Fixture fixture;

    const auto opened = fixture.keyring.Open(L"", "q83vASNF");

    REQUIRE(std::holds_alternative<OpenFailure>(opened));
    CHECK(std::get<OpenFailure>(opened) == OpenFailure::LegacyNotAccepted);
}

TEST_CASE("Open_WhenTheKeyParametersAreOutOfBounds_ReturnsWrongPasswordWithoutDerivingAKey")
{
    Fixture writer;
    const std::string stored = writer.keyring.Seal(L"secret", "tiger");
    const std::vector<unsigned char> salt = writer.keyring.GetKeyParameters().salt;
    Fixture reader;

    CHECK(reader.FailureWith(KeyParameters{salt, 6}, stored) == OpenFailure::WrongPassword);
    CHECK(reader.FailureWith(KeyParameters{salt, 71}, stored) == OpenFailure::WrongPassword);
    CHECK(reader.FailureWith(KeyParameters{std::vector<unsigned char>(15, 1), 7}, stored) ==
          OpenFailure::WrongPassword);
    CHECK(
        reader.FailureWith(KeyParameters{std::vector<unsigned char>(SecretKeyring::MAX_SALT_SIZE + 1, 1), 7},
                           stored) == OpenFailure::WrongPassword);
    CHECK(reader.derivations == 0);
}

TEST_CASE("Seal_WhenTheKeyParametersAreOutOfBounds_DrawsANewKeyBeforeSealing")
{
    Fixture fixture;
    fixture.keyring.SetKeyParameters(
        KeyParameters{std::vector<unsigned char>(SecretKeyring::MIN_SALT_SIZE, 1), 1});

    const std::string stored = fixture.keyring.Seal(L"secret", "tiger");

    CHECK(SaltText(fixture.keyring.GetKeyParameters()) == NthSalt(1));
    CHECK(fixture.keyring.GetKeyParameters().iterations == 7);
    CHECK(fixture.Text(fixture.keyring.Open(L"secret", stored)) == "tiger");
}
