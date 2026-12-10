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

// What SQLane Hub reads of connections.xml and how it starts a SQLane, added on 2026-12-09 (roadmap item
// 11, lot 3). The Hub never decrypts a password: it reads the attributes that name and place each
// connection (HubCatalogEdits.h says which of them it writes), shows them as a tree, and starts
// "SQLane /profile=<reference>", which asks SQLane itself to find the connection and its password.
// Kept apart from TinyXml, MFC and Win32 so that it is tested on Windows and on Linux.

#pragma once

#include "ConnectData/ConnectionFolders.h"
#include "ConnectData/ProfileReference.h"

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ConnectProfiles {

// A <Connection> element, as the Hub sees it.
struct HubConnection {
    ProfileSignature signature;
    FolderPath folder;
    std::wstring client;     // the name of its Oracle client, empty for none
    std::wstring nlsLang;    // its own NLS_LANG, empty for the client's
    bool useService = false; // for a direct connection, whether its SID is a service name
};

// A <Connection> element, or nothing when its user or its target is blank: SQLane could not open it.
[[nodiscard]] std::optional<HubConnection> ReadHubConnection(const AttributeReader& attribute);

// The text the Hub shows for a connection, which is also the reference it passes to SQLane.
[[nodiscard]] std::wstring LabelOf(const HubConnection& connection);

// The tree of BuildTree, the connections of each folder sorted by label without regard to case, as a
// list of names is read.
[[nodiscard]] FolderNode BuildHubTree(const std::vector<FolderSettings>& declaredFolders,
                                      const std::vector<HubConnection>& connections);
// The same tree, reduced to the connections whose label or folder holds `search`, without regard to case,
// and to the folders above them; a blank search keeps every folder and connection. The indices still name
// the connections of `connections`.
[[nodiscard]] FolderNode BuildHubTree(const std::vector<FolderSettings>& declaredFolders,
                                      const std::vector<HubConnection>& connections,
                                      std::wstring_view search);

// An argument as CommandLineToArgvW reads it back: between quotes, a quote escaped by a backslash, and the
// backslashes before a quote, or before the closing one, doubled.
[[nodiscard]] std::wstring QuotedArgument(std::wstring_view argument);

// The command line that starts `executable` on the connection `reference`: each argument quoted as
// CommandLineToArgvW and the C runtime read it back.
[[nodiscard]] std::wstring SQLaneCommandLine(std::wstring_view executable, const ProfileReference& reference);

// Where SQLane keeps connections.xml, found as SQLane's ConfigFilesLocator finds its settings: the
// folder under the user's application data when it holds settings.xml, else the SharedDataU folder next
// to the program when it does; nothing when neither does, SQLane never having been set up.
struct SettingsFolders {
    std::wstring userFolder;    // %APPDATA%\SQLane
    std::wstring programFolder; // <folder of SQLane.exe>\SharedDataU
};
using FileExists = std::function<bool(const std::wstring& path)>;
[[nodiscard]] std::optional<std::wstring> ConnectionsFile(const SettingsFolders& folders,
                                                          const FileExists& exists);

} // namespace ConnectProfiles
