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

// The folders of the connection tree and the named Oracle clients, added on 2026-12-09 (roadmap item 11,
// SQLane Hub). They are stored in connections.xml: a Folder attribute on each connection, and the <Folders>
// and <OracleClients> sections. The rules (paths, inheritance, the tree, the attributes) are kept apart from
// TinyXml and MFC, so that they are tested on Windows and on Linux.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ConnectProfiles {

// A folder, as the names that lead to it from the root. Written with '/' between the names; the spaces
// around a name and the empty names are dropped, so "Production / Billing//" is "Production/Billing".
class FolderPath {
public:
    FolderPath() = default; // the root, where the connections without a folder are

    [[nodiscard]] static FolderPath Parse(std::wstring_view text);

    [[nodiscard]] const std::vector<std::wstring>& Names() const { return m_names; }
    [[nodiscard]] bool IsRoot() const { return m_names.empty(); }
    [[nodiscard]] std::wstring ToString() const;
    [[nodiscard]] FolderPath Parent() const;
    // The folder of the first `depth` names: the root for 0, this folder itself from its own depth on.
    [[nodiscard]] FolderPath Ancestor(std::size_t depth) const;
    // The subfolder `name`, or nothing when the name is empty or holds a '/', which would make it two
    // folders.
    [[nodiscard]] std::optional<FolderPath> Child(std::wstring_view name) const;
    // Whether this folder is `ancestor` or lies below it.
    [[nodiscard]] bool IsWithin(const FolderPath& ancestor) const;
    // This folder once `from` is renamed or moved to `to`, or nothing when it does not lie within `from`.
    [[nodiscard]] std::optional<FolderPath> Rebased(const FolderPath& from, const FolderPath& to) const;

    friend bool operator==(const FolderPath& left, const FolderPath& right)
    {
        return left.m_names == right.m_names;
    }
    friend bool operator!=(const FolderPath& left, const FolderPath& right) { return !(left == right); }
    friend bool operator<(const FolderPath& left, const FolderPath& right)
    {
        return left.m_names < right.m_names;
    }

private:
    explicit FolderPath(std::vector<std::wstring> names) : m_names(std::move(names)) {}

    std::vector<std::wstring> m_names;
};

// The colour of a folder, written "#RRGGBB" in connections.xml.
struct FolderColor {
    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;

    // Nothing for anything but '#' and six hexadecimal digits.
    [[nodiscard]] static std::optional<FolderColor> Parse(std::wstring_view text);
    [[nodiscard]] std::wstring ToString() const;

    friend bool operator==(const FolderColor& left, const FolderColor& right)
    {
        return left.red == right.red && left.green == right.green && left.blue == right.blue;
    }
};

// A <Folder> of the <Folders> section: a folder kept even when it holds no connection, and its settings.
struct FolderSettings {
    FolderPath path;
    std::optional<FolderColor> color; // inherited by the subfolders that have none
    std::wstring defaultClient;       // the Oracle client given to a new connection, inherited likewise

    friend bool operator==(const FolderSettings& left, const FolderSettings& right)
    {
        return left.path == right.path && left.color == right.color &&
               left.defaultClient == right.defaultClient;
    }
};

// A <Client> of the <OracleClients> section: what a SQLane started on a connection of this client gets in
// its environment. Each value is optional; an empty one leaves the variable as the parent process has it.
struct OracleClient {
    std::wstring name;
    std::wstring binFolder;  // put in front of PATH: where OCI.DLL is loaded from
    std::wstring oracleHome; // ORACLE_HOME
    std::wstring tnsAdmin;   // TNS_ADMIN
    std::wstring nlsLang;    // NLS_LANG, unless the connection gives its own

    friend bool operator==(const OracleClient& left, const OracleClient& right)
    {
        return left.name == right.name && left.binFolder == right.binFolder &&
               left.oracleHome == right.oracleHome && left.tnsAdmin == right.tnsAdmin &&
               left.nlsLang == right.nlsLang;
    }
};

// The colour of `path`: its own, or that of the nearest folder above it that has one.
[[nodiscard]] std::optional<FolderColor> InheritedColor(const std::vector<FolderSettings>& folders,
                                                        const FolderPath& path);

// The default Oracle client of `path`: its own, or that of the nearest folder above it that has one; empty
// when no folder on the way names one.
[[nodiscard]] std::wstring InheritedDefaultClient(const std::vector<FolderSettings>& folders,
                                                  const FolderPath& path);

// The Oracle client a connection runs with: its own, or else the default client of its folder, inherited.
// SQLane started on its own and SQLane Hub both take it, so that a connection saved into a folder from the
// Connect dialog, which names no client, runs with the client of the folder.
[[nodiscard]] std::wstring EffectiveClient(std::wstring_view ownClient,
                                           const std::vector<FolderSettings>& folders,
                                           const FolderPath& folder);

// A folder of the tree, with its subfolders sorted by name and the indexes of its connections in the order
// they were given.
struct FolderNode {
    FolderPath path;
    std::vector<FolderNode> folders;
    std::vector<std::size_t> connections;
};

// The tree of the declared folders and of the folders the connections are in, the connection n being in
// connectionFolders[n]. A folder named only by a connection exists as well, and so does every folder above.
[[nodiscard]] FolderNode BuildTree(const std::vector<FolderSettings>& declaredFolders,
                                   const std::vector<FolderPath>& connectionFolders);

// Whether the Connect dialog lists a connection whose Folder attribute is `connectionFolder` while the tree
// shows `shown`: every connection when no folder is chosen, else those of the folder and of its subfolders.
[[nodiscard]] bool IsShownIn(std::wstring_view connectionFolder, const std::optional<FolderPath>& shown);

// The Folder attribute of a connection saved for the first time from the Connect dialog: the folder chosen
// in the tree, or, with every connection shown, that of the connection it was typed over.
[[nodiscard]] std::wstring FolderOfNewConnection(const std::optional<FolderPath>& shown,
                                                 std::wstring_view derivedFrom);

// The value of an attribute of the XML element being read, or nothing when it is absent.
using AttributeReader = std::function<std::optional<std::wstring>(std::string_view name)>;
// The attributes to write, in order.
using Attributes = std::vector<std::pair<std::string, std::wstring>>;

// A <Folder> element, or nothing when its Path is missing or names the root.
[[nodiscard]] std::optional<FolderSettings> ReadFolder(const AttributeReader& attribute);
[[nodiscard]] Attributes WriteFolder(const FolderSettings& folder);

// A <Client> element, or nothing when its Name is missing or blank.
[[nodiscard]] std::optional<OracleClient> ReadOracleClient(const AttributeReader& attribute);
[[nodiscard]] Attributes WriteOracleClient(const OracleClient& client);

// The client named `name`, or nothing; names are compared exactly, as typed in the Hub.
[[nodiscard]] const OracleClient* FindOracleClient(const std::vector<OracleClient>& clients,
                                                   std::wstring_view name);

// The attributes of a <Connection> that place it for SQLane Hub: its folder, its Oracle client and its own
// NLS_LANG. The Hub writes them; SQLane, which only shows them, keeps them as the file has them when it
// writes a connection back, so that a change made in the Hub while a Connect dialog was open is not lost.
inline constexpr std::array<std::string_view, 3> HubPlacementAttributes = {"Folder", "Client", "NlsLang"};

// The placement attributes that `element` has, with their values, in the order above.
[[nodiscard]] Attributes HubPlacementOf(const AttributeReader& element);

} // namespace ConnectProfiles
