/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2020 Aleksey Kochetov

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

#include "ConnectData/ConnectData.h"
#include "ConnectData/ConnectionFolders.h"

#include <string>
#include <vector>

// The Oracle client of the connection chosen in the Connect dialog, for a SQLane started on its own as for
// one started by SQLane Hub. OCI.DLL is delay-loaded by the first connection: before that, the variables of
// the client of the connection are put in the environment of the process, which OCI.DLL reads when it
// loads (ClientSelection decides). Called from the user interface thread.
namespace OracleClientLoader
{
    enum class Outcome
    {
        Ready,         // the connection can be opened in this SQLane
        OtherClient,   // OCI.DLL is loaded with another client: the connection belongs to a new SQLane
    };

    Outcome Prepare (const ConnectEntry& entry, const ConnectData& data);

    // The name of the client `entry` runs with: its own, or else the default client of its folder.
    std::wstring ClientNameOf (const ConnectEntry& entry, const ConnectData& data);

    // The client this SQLane runs with, for a message: its name in quotes, or what stands for PATH.
    std::wstring LoadedClientLabel ();

    // Starts a new SQLane on `entry`, its Connect dialog showing the connection, with the environment the
    // process had at its start and the variables of the client of the connection.
    bool OpenInNewSQLane (const ConnectEntry& entry, const ConnectData& data, std::wstring& error);
}
