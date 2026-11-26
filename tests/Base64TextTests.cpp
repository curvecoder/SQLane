#include "ConnectData/Base64Text.h"

#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

using ConnectSecrets::DecodeBase64;
using ConnectSecrets::EncodeBase64;

namespace {

std::vector<unsigned char> Bytes(std::string_view text)
{
    return {text.begin(), text.end()};
}

} // namespace

TEST_CASE("EncodeBase64_WhenGivenTheRfc4648Vectors_ReturnsTheirEncodings")
{
    CHECK(EncodeBase64(Bytes("")).empty());
    CHECK(EncodeBase64(Bytes("f")) == "Zg==");
    CHECK(EncodeBase64(Bytes("fo")) == "Zm8=");
    CHECK(EncodeBase64(Bytes("foo")) == "Zm9v");
    CHECK(EncodeBase64(Bytes("foob")) == "Zm9vYg==");
    CHECK(EncodeBase64(Bytes("fooba")) == "Zm9vYmE=");
    CHECK(EncodeBase64(Bytes("foobar")) == "Zm9vYmFy");
}

TEST_CASE("DecodeBase64_WhenGivenTheRfc4648Encodings_ReturnsTheBytes")
{
    CHECK(DecodeBase64("") == Bytes(""));
    CHECK(DecodeBase64("Zg==") == Bytes("f"));
    CHECK(DecodeBase64("Zm8=") == Bytes("fo"));
    CHECK(DecodeBase64("Zm9v") == Bytes("foo"));
    CHECK(DecodeBase64("Zm9vYmFy") == Bytes("foobar"));
}

TEST_CASE("DecodeBase64_WhenGivenTheEncodingOfEveryByteValue_ReturnsThemUnchanged")
{
    std::vector<unsigned char> bytes;
    bytes.reserve(256);
    for (int value = 0; value < 256; ++value) {
        bytes.push_back(static_cast<unsigned char>(value));
    }

    CHECK(DecodeBase64(EncodeBase64(bytes)) == bytes);
    CHECK(EncodeBase64(bytes).find_first_of("+/") != std::string::npos);
}

TEST_CASE("DecodeBase64_WhenTheLengthIsNotAMultipleOfFour_ReturnsNothing")
{
    CHECK_FALSE(DecodeBase64("Zm9").has_value());
    CHECK_FALSE(DecodeBase64("Zm9vY").has_value());
}

TEST_CASE("DecodeBase64_WhenACharacterIsOutsideTheAlphabet_ReturnsNothing")
{
    CHECK_FALSE(DecodeBase64("Zm9*").has_value());
    CHECK_FALSE(DecodeBase64("Zm 9").has_value());
    CHECK_FALSE(DecodeBase64("Zm9v\r\n").has_value());
}

TEST_CASE("DecodeBase64_WhenPaddingIsMisplaced_ReturnsNothing")
{
    CHECK_FALSE(DecodeBase64("Zg=v").has_value());
    CHECK_FALSE(DecodeBase64("=Zm9").has_value());
    CHECK_FALSE(DecodeBase64("Z===").has_value());
    CHECK_FALSE(DecodeBase64("Zg==Zm9v").has_value());
}

TEST_CASE("DecodeBase64_WhenTheUnusedBitsOfTheLastCharacterAreSet_ReturnsNothing")
{
    CHECK_FALSE(DecodeBase64("Zh==").has_value());
    CHECK_FALSE(DecodeBase64("Zm9=").has_value());
}
