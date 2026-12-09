#include "ConnectData/ProfileReference.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

using ConnectProfiles::FindProfile;
using ConnectProfiles::ProfileReference;
using ConnectProfiles::ProfileSignature;

namespace {

ProfileSignature ThroughAlias(const wchar_t* user, const wchar_t* alias)
{
    return ProfileSignature{user, false, alias, L"", L"", L""};
}

ProfileSignature Direct(const wchar_t* user, const wchar_t* host, const wchar_t* port, const wchar_t* sid)
{
    return ProfileSignature{user, true, L"", host, port, sid};
}

std::optional<std::wstring> Parsed(const wchar_t* text)
{
    const std::optional<ProfileReference> reference = ProfileReference::Parse(text);
    if (!reference.has_value()) {
        return std::nullopt;
    }
    return reference->ToString();
}

std::optional<std::size_t> Found(const std::vector<ProfileSignature>& profiles, const wchar_t* text)
{
    const std::optional<ProfileReference> reference = ProfileReference::Parse(text);
    if (!reference.has_value()) {
        return std::nullopt;
    }
    return FindProfile(profiles, *reference);
}

bool Names(const wchar_t* text, const ProfileSignature& profile)
{
    const std::optional<ProfileReference> reference = ProfileReference::Parse(text);
    return reference.has_value() && reference->Matches(profile);
}

} // namespace

TEST_CASE("Parse_WhenTextHasUserAndTarget_KeepsBothTrimmed")
{
    CHECK(Parsed(L" scott @ ORCL ") == std::optional<std::wstring>(L"scott@ORCL"));
    CHECK(Parsed(L"scott@db1:1521/sales.example.com") ==
          std::optional<std::wstring>(L"scott@db1:1521/sales.example.com"));
}

TEST_CASE("Parse_WhenUserOrTargetIsMissing_ReturnsNothing")
{
    CHECK_FALSE(Parsed(L"scott").has_value());
    CHECK_FALSE(Parsed(L"@ORCL").has_value());
    CHECK_FALSE(Parsed(L"scott@ ").has_value());
    CHECK_FALSE(Parsed(L"").has_value());
}

TEST_CASE("Parse_WhenTextHoldsAPassword_ReturnsNothing")
{
    CHECK_FALSE(Parsed(L"scott/tiger@ORCL").has_value());
}

TEST_CASE("Matches_WhenUserAndAliasDifferOnlyInCase_ReturnsTrue")
{
    CHECK(Names(L"SCOTT@orcl", ThroughAlias(L"scott", L"ORCL")));
}

TEST_CASE("Matches_WhenUserOrAliasDiffers_ReturnsFalse")
{
    CHECK_FALSE(Names(L"scott@ORCL", ThroughAlias(L"hr", L"ORCL")));
    CHECK_FALSE(Names(L"scott@ORCL", ThroughAlias(L"scott", L"ORCL2")));
}

TEST_CASE("Matches_WhenDirectTargetUsesColonOrSlash_ReturnsTrue")
{
    const ProfileSignature profile = Direct(L"scott", L"db1", L"1521", L"sales");

    CHECK(Names(L"scott@db1:1521:sales", profile));
    CHECK(Names(L"scott@DB1:1521/SALES", profile));
}

TEST_CASE("Matches_WhenDirectTargetDiffersInPortOrSid_ReturnsFalse")
{
    const ProfileSignature profile = Direct(L"scott", L"db1", L"1521", L"sales");

    CHECK_FALSE(Names(L"scott@db1:1522/sales", profile));
    CHECK_FALSE(Names(L"scott@db1:1521/sales2", profile));
    CHECK_FALSE(Names(L"scott@db1", profile));
}

TEST_CASE("Matches_WhenAliasLooksLikeADirectTarget_ComparesTheWholeAlias")
{
    CHECK(Names(L"scott@db1:1521/sales", ThroughAlias(L"scott", L"db1:1521/sales")));
    CHECK_FALSE(Names(L"scott@db1:1521/sales", ThroughAlias(L"scott", L"db1:1521:sales")));
}

TEST_CASE("Of_WhenProfileIsDirect_WritesHostPortAndServiceWithASlash")
{
    CHECK(ProfileReference::Of(Direct(L"scott", L"db1", L"1521", L"sales")).ToString() ==
          L"scott@db1:1521/sales");
    CHECK(ProfileReference::Of(ThroughAlias(L"scott", L"ORCL")).ToString() == L"scott@ORCL");
}

TEST_CASE("Of_WhenReadBack_NamesTheSameProfile")
{
    const ProfileSignature profile = Direct(L"hr", L"10.0.0.5", L"1522", L"PDB1");
    const std::optional<ProfileReference> reference =
        ProfileReference::Parse(ProfileReference::Of(profile).ToString());

    CHECK((reference.has_value() && reference->Matches(profile)));
}

TEST_CASE("FindProfile_WhenSeveralProfilesMatch_ReturnsTheFirst")
{
    const std::vector<ProfileSignature> profiles{
        ThroughAlias(L"hr", L"ORCL"), ThroughAlias(L"scott", L"ORCL"), ThroughAlias(L"SCOTT", L"orcl")};
    CHECK(Found(profiles, L"scott@ORCL") == std::optional<std::size_t>(1));
}

TEST_CASE("FindProfile_WhenNoProfileMatches_ReturnsNothing")
{
    const std::vector<ProfileSignature> profiles{ThroughAlias(L"hr", L"ORCL")};
    CHECK_FALSE(Found(profiles, L"scott@ORCL").has_value());
}
