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

#include "LaunchPlan.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace LaunchPlan {

std::optional<std::string> ConfigFilePath(std::string_view launcherPath)
{
    const std::size_t separator = launcherPath.find_last_of("\\/");
    if (separator == std::string_view::npos) {
        return std::nullopt;
    }

    std::string path(launcherPath.substr(0, separator + 1));
    path += "sqlt-launcher.xml";
    return path;
}

std::optional<std::size_t> DefaultProgram(std::optional<std::string_view> defaultId,
                                          const std::vector<std::optional<std::string_view>>& programIds)
{
    if (!defaultId) {
        return std::nullopt;
    }

    const auto match = std::find(programIds.begin(), programIds.end(), defaultId);
    if (match == programIds.end()) {
        return std::nullopt;
    }

    return static_cast<std::size_t>(std::distance(programIds.begin(), match));
}

std::optional<std::string> CommandLine(std::string_view executable)
{
    if (executable.empty() || executable.find('"') != std::string_view::npos) {
        return std::nullopt;
    }

    std::string line;
    line.reserve(executable.size() + 2);
    line += '"';
    line += executable;
    line += '"';
    return line;
}

} // namespace LaunchPlan
