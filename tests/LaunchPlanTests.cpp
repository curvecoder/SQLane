/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2004 Aleksey Kochetov

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
*/

#include "sqlt-launcher/LaunchPlan.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

using Ids = std::vector<std::optional<std::string_view>>;

} // namespace

TEST_CASE("ConfigFilePath_WhenLauncherPathHasFolder_ReturnsConfigurationInThatFolder")
{
    const std::string expected = R"(C:\Program Files\sqlt\sqlt-launcher.xml)";

    CHECK(LaunchPlan::ConfigFilePath(R"(C:\Program Files\sqlt\sqlt-launcher.exe)") == expected);
}

TEST_CASE("ConfigFilePath_WhenLauncherIsRenamed_KeepsConfigurationName")
{
    const std::string expected = R"(D:\sqlt\sqlt-launcher.xml)";

    CHECK(LaunchPlan::ConfigFilePath(R"(D:\sqlt\launch.exe)") == expected);
}

TEST_CASE("ConfigFilePath_WhenPathUsesForwardSlashes_ReturnsConfigurationInThatFolder")
{
    CHECK(LaunchPlan::ConfigFilePath("D:/sqlt/sqlt-launcher.exe") ==
          std::string("D:/sqlt/sqlt-launcher.xml"));
}

TEST_CASE("ConfigFilePath_WhenPathNamesNoFolder_ReturnsNothing")
{
    CHECK_FALSE(LaunchPlan::ConfigFilePath("sqlt-launcher.exe").has_value());
}

TEST_CASE("DefaultProgram_WhenIdMatchesSecondProgram_ReturnsItsIndex")
{
    CHECK(LaunchPlan::DefaultProgram("2", Ids{"1", "2", "3"}) == std::size_t{1});
}

TEST_CASE("DefaultProgram_WhenDefaultAttributeIsMissing_ReturnsNothing")
{
    CHECK_FALSE(LaunchPlan::DefaultProgram(std::nullopt, Ids{"1", "2"}).has_value());
}

TEST_CASE("DefaultProgram_WhenIdMatchesNoProgram_ReturnsNothing")
{
    CHECK_FALSE(LaunchPlan::DefaultProgram("0", Ids{"1", "2"}).has_value());
}

TEST_CASE("DefaultProgram_WhenProgramHasNoId_SkipsIt")
{
    CHECK(LaunchPlan::DefaultProgram("2", Ids{std::nullopt, "2"}) == std::size_t{1});
}

TEST_CASE("DefaultProgram_WhenIdIsRepeated_ReturnsFirstProgram")
{
    CHECK(LaunchPlan::DefaultProgram("4", Ids{"1", "4", "4"}) == std::size_t{1});
}

TEST_CASE("CommandLine_WhenPathHoldsSpace_QuotesWholePath")
{
    const std::string expected = R"("C:\Program Files\sqlt\SQLTools.exe")";

    CHECK(LaunchPlan::CommandLine(R"(C:\Program Files\sqlt\SQLTools.exe)") == expected);
}

TEST_CASE("CommandLine_WhenPathHoldsNoSpace_QuotesPath")
{
    const std::string expected = R"("D:\sqlt\SQLTools.exe")";

    CHECK(LaunchPlan::CommandLine(R"(D:\sqlt\SQLTools.exe)") == expected);
}

TEST_CASE("CommandLine_WhenPathIsEmpty_ReturnsNothing")
{
    CHECK_FALSE(LaunchPlan::CommandLine("").has_value());
}

TEST_CASE("CommandLine_WhenPathHoldsDoubleQuote_ReturnsNothing")
{
    CHECK_FALSE(LaunchPlan::CommandLine(R"(D:\sqlt\SQLTools.exe" /evil)").has_value());
}
