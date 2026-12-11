#include "ConnectData/ConnectionElements.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

using ConnectProfiles::AssignElements;

namespace {

// The elements each profile goes to, profiles and elements given by their signatures.
std::vector<std::optional<std::size_t>> Assign(const std::vector<std::string>& profiles,
                                               const std::vector<std::string>& elements)
{
    return AssignElements({profiles.size(), elements.size()}, [&](std::size_t profile, std::size_t element) {
        return profiles.at(profile) == elements.at(element);
    });
}

} // namespace

TEST_CASE("AssignElements_WhenTwoProfilesShareASignature_GivesEachItsOwnElementInOrder")
{
    const auto assigned = Assign({"scott@orcl", "scott@orcl"}, {"scott@orcl", "scott@orcl"});

    CHECK(assigned == std::vector<std::optional<std::size_t>>{0U, 1U});
}

TEST_CASE("AssignElements_WhenAProfileMatchesNoElement_GivesItNoElement")
{
    const auto assigned = Assign({"scott@orcl", "hr@orcl"}, {"scott@orcl"});

    CHECK(assigned == std::vector<std::optional<std::size_t>>{0U, std::nullopt});
}

TEST_CASE("AssignElements_WhenTheElementsAreInAnotherOrder_MatchesEachProfileBySignature")
{
    const auto assigned = Assign({"hr@orcl", "scott@orcl"}, {"scott@orcl", "sys@orcl", "hr@orcl"});

    CHECK(assigned == std::vector<std::optional<std::size_t>>{2U, 0U});
}

TEST_CASE("AssignElements_WhenMoreProfilesShareASignatureThanElements_GivesTheExtraOnesNoElement")
{
    const auto assigned = Assign({"scott@orcl", "scott@orcl", "scott@orcl"}, {"scott@orcl", "hr@orcl"});

    CHECK(assigned == std::vector<std::optional<std::size_t>>{0U, std::nullopt, std::nullopt});
}
