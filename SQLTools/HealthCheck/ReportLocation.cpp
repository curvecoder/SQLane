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

#include "HealthCheck/ReportLocation.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace HealthCheck {

namespace {

// Tested on the byte rather than with isalnum, whose answer for a byte above 127 depends on the locale.
bool IsKept(char character)
{
    return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z') ||
           (character >= '0' && character <= '9') || character == '_' || character == '$' || character == '#';
}

// "-YYYYmmdd-HHMMSS", as StartReport names the files: only its shape counts here.
constexpr std::string_view TimeSuffix = "-00000000-000000";

bool IsTimeSuffix(const std::string& name, std::size_t start)
{
    if (name.size() < start + TimeSuffix.size()) {
        return false;
    }
    for (std::size_t index = 0; index < TimeSuffix.size(); ++index) {
        const char expected = TimeSuffix.at(index);
        const char actual = name.at(start + index);
        if (expected == '-' ? actual != '-' : (actual < '0' || actual > '9')) {
            return false;
        }
    }
    return true;
}

} // namespace

std::string ReportFolderName(const std::string& database)
{
    if (database.empty()) {
        return "UNKNOWN";
    }
    std::string folder = database;
    std::replace_if(folder.begin(), folder.end(), [](char character) { return !IsKept(character); }, '_');
    return folder;
}

std::optional<std::string> FindLatestReport(const std::vector<std::string>& fileNames,
                                            const std::string& newStem, const std::string& extension)
{
    if (newStem.size() <= TimeSuffix.size() || !IsTimeSuffix(newStem, newStem.size() - TimeSuffix.size())) {
        return std::nullopt;
    }
    const std::string prefix = newStem.substr(0, newStem.size() - TimeSuffix.size());
    std::optional<std::string> latest;
    for (const std::string& name : fileNames) {
        const bool sameKind =
            name.size() == prefix.size() + TimeSuffix.size() + extension.size() &&
            name.compare(0, prefix.size(), prefix) == 0 && IsTimeSuffix(name, prefix.size()) &&
            name.compare(prefix.size() + TimeSuffix.size(), extension.size(), extension) == 0;
        if (sameKind && name != newStem + extension && (!latest || name > *latest)) {
            latest = name;
        }
    }
    return latest;
}

} // namespace HealthCheck
