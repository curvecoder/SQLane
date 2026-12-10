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

// The environment of a SQLane started by SQLane Hub on a connection, added on 2026-12-09 (roadmap item 11).
// The former sqlt-launcher set the Oracle variables in its own environment before starting SQLane; the Hub
// stays open and starts SQLane for several clients, so it builds a separate block for each child from its
// own, which it never changes. No Win32 here: the Hub reads its block with GetEnvironmentStringsW and passes
// the result to CreateProcessW with CREATE_UNICODE_ENVIRONMENT.

#pragma once

#include "ConnectData/ConnectionFolders.h"

#include <string>
#include <string_view>
#include <vector>

namespace LaunchEnvironment {

struct Variable {
    std::wstring name;
    std::wstring value;

    friend bool operator==(const Variable& left, const Variable& right)
    {
        return left.name == right.name && left.value == right.value;
    }
};

// The variables of an environment block: "NAME=value" strings, each ended by a NUL, the block ended by an
// empty string. The entries Windows keeps for the current directory of each drive ("=C:=C:\\work") have a
// name starting with '='; they are kept as they are.
[[nodiscard]] std::vector<Variable> ParseBlock(std::wstring_view block);

// The variables of a SQLane started with `client`: its bin folder in front of PATH, its ORACLE_HOME,
// TNS_ADMIN and NLS_LANG, the connection's NLS_LANG before the client's. A value left empty keeps the
// inherited variable. Names are matched without regard to case, as Windows does ("Path" is PATH), and an
// inherited variable keeps its spelling.
[[nodiscard]] std::vector<Variable> ForClient(std::vector<Variable> inherited,
                                              const ConnectProfiles::OracleClient& client,
                                              std::wstring_view connectionNlsLang);

// The variables with ClientSelection::ClientVariable naming `clientName`, the client they hold, so that the
// SQLane started with them knows it before loading OCI.DLL; an empty name removes an inherited one.
[[nodiscard]] std::vector<Variable> NameClient(std::vector<Variable> variables, std::wstring_view clientName);

// The block CreateProcessW takes: sorted by name without regard to case, as its documentation requires,
// and ended by an empty string.
[[nodiscard]] std::wstring ToBlock(const std::vector<Variable>& variables);

} // namespace LaunchEnvironment
