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

#pragma once

#include <optional>
#include <string>

// "Execute in SQL*Plus": whether it may start, and the command line it starts. No MFC and no Win32, so
// both rules are tested offline; CPLSWorksheetDoc::OnSqlExecuteInSQLPlus does the starting.
namespace SqlPlusLaunch {

// The worksheet's connection as the command sees it.
struct ConnectionState {
    bool connected = false;
    bool readOnly = false;
};

// The message to show instead of starting SQL*Plus, or nothing when it may start. A read-only connection
// is refused: SQL*Plus opens its own session, which SQLTools cannot hold to read-only mode.
std::optional<std::string> Refusal(ConnectionState state);

// What the command line names. `hasPassword` says whether the connection has one, never what it is.
struct Logon {
    std::string user;
    std::string connectString;
    std::string sysPrivs; // " AS SYSDBA", " AS SYSOPER" or empty
    std::string fileName; // the script SQL*Plus runs, written into the line between double quotes
    bool hasPassword = false;
};

// The executable template then the argument template, joined by a space, with $(SQLPLUS), $(USER),
// $(CONNECT_STRING), $(SYS_PRIVS) and $(FILENAME) replaced. $(PASSWORD) is never: a command line is
// readable by any process of the session. With a password, `$(USER)/$(PASSWORD)` becomes `$(USER)` so
// SQL*Plus prompts for it, and the caller types it at that prompt. Without one (an external logon,
// written `/@alias`), $(PASSWORD) is simply dropped, which keeps the slash.
std::string BuildCommandLine(const std::string& executableTemplate, const std::string& argumentsTemplate,
                             const Logon& logon);

} // namespace SqlPlusLaunch
