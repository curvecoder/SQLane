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
#include <string>

namespace HealthCheck {

namespace {

// Tested on the byte rather than with isalnum, whose answer for a byte above 127 depends on the locale.
bool IsKept(char character)
{
    return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z') ||
           (character >= '0' && character <= '9') || character == '_' || character == '$' || character == '#';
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

} // namespace HealthCheck
