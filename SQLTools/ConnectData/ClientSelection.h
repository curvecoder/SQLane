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

// The Oracle client a SQLane uses for the connection chosen in its Connect dialog, added on 2026-12-10.
// OCI.DLL is loaded on the first connection and never unloaded, so a SQLane runs with one client: the first
// connection decides it, and a connection of another client is opened in a new SQLane, as SQLane Hub would.
// No Win32 here: the application applies the decision to its environment or starts the new SQLane.

#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace ClientSelection {

// The variable SQLane Hub sets for a SQLane it starts with a named client: the client its environment
// already holds, before OCI.DLL is loaded.
inline constexpr std::wstring_view ClientVariable = L"SQLANE_ORACLE_CLIENT";

enum class Step {
    KeepEnvironment, // connect with the environment as it is
    ApplyClient,     // put the variables of the client in the environment, then connect
    OpenElsewhere,   // OCI.DLL is loaded with another client: open the connection in a new SQLane
};

struct Decision {
    Step step = Step::KeepEnvironment;
    // The client the SQLane runs with once the connection is opened ("" for the environment of Windows).
    std::wstring clientAfter;

    friend bool operator==(const Decision& left, const Decision& right)
    {
        return left.step == right.step && left.clientAfter == right.clientAfter;
    }
};

// `wanted` is the Client of the connection, `declared` whether connections.xml declares it; `loaded` the
// client OCI.DLL was loaded with, nothing while it is not loaded; `preset` the client given by SQLane Hub
// (ClientVariable), empty otherwise. A connection with no client, or with a client that is not declared,
// runs with the environment as it is, as in SQLane Hub.
[[nodiscard]] Decision Decide(std::wstring_view wanted, bool declared,
                              const std::optional<std::wstring>& loaded, std::wstring_view preset);

} // namespace ClientSelection
