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

#include "SQLWorksheet/SqlPlusLaunch.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace SqlPlusLaunch {

namespace {

constexpr std::string_view UserThenPassword = "$(USER)/$(PASSWORD)";

// The value a placeholder name stands for; nothing for a name this command does not know, which is then
// left in the line as written. PASSWORD is known and always empty: see BuildCommandLine.
std::optional<std::string> ValueOf(std::string_view name, const Logon& logon)
{
    if (name == "SQLPLUS") {
        return std::string("SQLPLUS");
    }
    if (name == "USER") {
        return logon.user;
    }
    if (name == "PASSWORD") {
        return std::string();
    }
    if (name == "CONNECT_STRING") {
        return logon.connectString;
    }
    if (name == "SYS_PRIVS") {
        return logon.sysPrivs;
    }
    if (name == "FILENAME") {
        return '"' + logon.fileName + '"';
    }
    return std::nullopt;
}

// One pass from left to right, so a value that itself holds `$(...)` - a file name can - is copied and
// never read as a placeholder.
std::string Substitute(std::string_view text, const Logon& logon)
{
    std::string out;
    std::size_t pos = 0;

    while (pos < text.size()) {
        const std::size_t open = text.find("$(", pos);
        const std::size_t close = open == std::string_view::npos ? open : text.find(')', open + 2);
        if (close == std::string_view::npos) {
            out.append(text.substr(pos));
            break;
        }

        out.append(text.substr(pos, open - pos));
        const std::optional<std::string> value = ValueOf(text.substr(open + 2, close - open - 2), logon);
        out.append(value ? *value : std::string(text.substr(open, close - open + 1)));
        pos = close + 1;
    }

    return out;
}

// `$(USER)/$(PASSWORD)` loses its slash when a password is to be typed at the prompt: `scott/@orcl` would
// log on with an empty password instead of asking for one.
std::string WithoutPasswordSlash(std::string text)
{
    for (std::size_t at = text.find(UserThenPassword); at != std::string::npos;
         at = text.find(UserThenPassword, at)) {
        text.replace(at, UserThenPassword.size(), "$(USER)");
    }

    return text;
}

} // namespace

std::optional<std::string> Refusal(ConnectionState state)
{
    if (!state.connected) {
        return std::string("Not connected to database.");
    }
    if (state.readOnly) {
        return std::string("The connection is read-only: SQL*Plus opens a session of its own, which SQLTools "
                           "cannot hold to read-only mode, so it was not started.");
    }

    return std::nullopt;
}

std::string BuildCommandLine(const std::string& executableTemplate, const std::string& argumentsTemplate,
                             const Logon& logon)
{
    std::string line = executableTemplate + ' ' + argumentsTemplate;
    if (logon.hasPassword) {
        line = WithoutPasswordSlash(std::move(line));
    }

    return Substitute(line, logon);
}

} // namespace SqlPlusLaunch
