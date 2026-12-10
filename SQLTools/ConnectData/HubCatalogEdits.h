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

// The changes SQLane Hub makes to connections.xml, added on 2026-12-09 (roadmap item 11, lot 4): folders
// created, renamed, moved and deleted, connections moved, the Oracle client of a connection and of a
// folder, the list of the Oracle clients. The Hub reads the file again just before each change and writes
// it at once, so that a change made meanwhile by a SQLane is not lost; an edit is therefore a function
// applied to the catalog as freshly read, and a connection is named by its signature, not by its place in
// the file. The Hub owns the attributes Folder, Client and NlsLang of a connection and the <Folders> and
// <OracleClients> sections; SQLane owns everything else. Kept apart from TinyXml and MFC, tested on
// Windows and Linux.

#pragma once

#include "ConnectData/ConnectionFolders.h"
#include "ConnectData/HubCatalog.h"
#include "ConnectData/ProfileReference.h"

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ConnectProfiles {

// What the Hub shows and edits of connections.xml.
struct HubCatalog {
    std::vector<HubConnection> connections; // in the order of their elements
    std::vector<FolderSettings> folders;
    std::vector<OracleClient> clients;
};

// A connection, as found again in the file read anew: the n-th connection of its signature (the same
// user and target, without regard to case, as SQLane compares them).
struct ConnectionKey {
    ProfileSignature signature;
    std::size_t occurrence = 0;
};

[[nodiscard]] ConnectionKey KeyOf(const HubCatalog& catalog, std::size_t index);
// The connection `key` names, or nothing when SQLane removed it meanwhile.
[[nodiscard]] std::optional<std::size_t> FindConnection(const HubCatalog& catalog, const ConnectionKey& key);

// Whether `folder` is shown: the root, a declared folder, or a folder holding a connection.
[[nodiscard]] bool FolderExists(const HubCatalog& catalog, const FolderPath& folder);
// Every folder shown, the root first, then each folder before its subfolders, in the order of the tree.
[[nodiscard]] std::vector<FolderPath> ShownFolders(const HubCatalog& catalog);

// A folder offered by Move To, and whether it is where the item already is.
struct MoveTarget {
    FolderPath folder;
    bool current = false;
};
// The folders a connection in `current` may move to: every folder shown, whatever the search hides.
[[nodiscard]] std::vector<MoveTarget> ConnectionMoveTargets(const HubCatalog& catalog,
                                                            const FolderPath& current);
// The folders `folder` may move into: every folder shown but itself and its subfolders.
[[nodiscard]] std::vector<MoveTarget> FolderMoveTargets(const HubCatalog& catalog, const FolderPath& folder);

// Each edit either changes the catalog and returns nothing, or leaves it as it was and returns the reason,
// in the words shown to the user.
using EditRefusal = std::optional<std::wstring>;
using CatalogEdit = std::function<EditRefusal(HubCatalog& catalog)>;

[[nodiscard]] EditRefusal CreateFolder(HubCatalog& catalog, const FolderPath& parent, std::wstring_view name);
[[nodiscard]] EditRefusal RenameFolder(HubCatalog& catalog, const FolderPath& folder, std::wstring_view name);
// Moves `folder`, with all it holds, into `parent`.
[[nodiscard]] EditRefusal MoveFolder(HubCatalog& catalog, const FolderPath& folder, const FolderPath& parent);
// Removes `folder`: what it holds goes one level up, where a subfolder of the same name merges with it.
// The Hub never deletes a connection; that stays in SQLane's Connect dialog.
[[nodiscard]] EditRefusal DeleteFolder(HubCatalog& catalog, const FolderPath& folder);

// Moves a connection into `folder`; a connection without an Oracle client takes the default client of
// its new folder.
[[nodiscard]] EditRefusal MoveConnection(HubCatalog& catalog, std::size_t index, const FolderPath& folder);

// The settings of a folder that the Hub edits, besides its name.
struct FolderLook {
    std::optional<FolderColor> color; // nothing to take the colour of the folder above
    std::wstring defaultClient;       // empty to take the default client of the folder above
};
[[nodiscard]] EditRefusal SetFolderLook(HubCatalog& catalog, const FolderPath& folder,
                                        const FolderLook& look);

// The Oracle client of a connection; an empty client starts SQLane with the environment of Windows.
struct ConnectionClient {
    std::wstring client;
    std::wstring nlsLang; // empty for the NLS_LANG of the client
};
[[nodiscard]] EditRefusal SetConnectionClient(HubCatalog& catalog, std::size_t index,
                                              const ConnectionClient& setting);

// Adds `client` when `originalName` is empty, otherwise replaces the client of that name; a new name is
// carried to the connections and folders that used the former one.
[[nodiscard]] EditRefusal SaveOracleClient(HubCatalog& catalog, std::wstring_view originalName,
                                           const OracleClient& client);
// Refused while a connection or a folder uses the client: the refusal names them.
[[nodiscard]] EditRefusal RemoveOracleClient(HubCatalog& catalog, std::wstring_view name);

} // namespace ConnectProfiles
