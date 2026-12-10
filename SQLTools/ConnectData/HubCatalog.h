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
#include <cstdint>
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

// The connection a SQLane names in its title, "SCOTT@ORCL - SQLane 2.1.0 x64"; nothing for the title of a
// SQLane that is not connected, "SQLane 2.1.0 x64".
[[nodiscard]] std::optional<std::wstring> SQLaneTitleConnection(std::wstring_view title);

// The title SQLane gives its main window, before MFC appends " - <document>": the connection,
// `user@database`, or "SQLane" when not connected, so that the taskbar and Alt+Tab show which database each
// SQLane is on; then " - {workspace}" when a workspace is open and named in the title, and " (Automated)"
// under /AutomatedTesting. Empty `connection` or `workspace` means none.
[[nodiscard]] std::wstring SQLaneFrameTitle(std::wstring_view connection, std::wstring_view workspace,
                                            bool automated);

// The main window of a running SQLane, as the Hub finds it.
struct SessionWindow {
    std::uint32_t processId = 0;
    std::wstring title;
};

// A SQLane the Hub started: the label of its connection, and the colour of the folder of that connection.
struct StartedSession {
    std::uint32_t processId = 0;
    std::wstring label;
    std::optional<FolderColor> color;
};

// A row of the list of the open sessions.
struct SessionRow {
    std::uint32_t processId = 0;
    std::wstring label;
    std::optional<FolderColor> color;

    friend bool operator==(const SessionRow& left, const SessionRow& right)
    {
        return left.processId == right.processId && left.label == right.label && left.color == right.color;
    }
};

// The rows of the open sessions: those the Hub started, in the order it started them, then the other SQLane
// windows, by process. A row is labelled by the connection its title names, the one in use even when the user
// connected elsewhere since; a SQLane not connected keeps the label the Hub gave it, if any. A SQLane started
// by the Hub whose window is not shown yet has its row already.
[[nodiscard]] std::vector<SessionRow> SessionRows(const std::vector<SessionWindow>& windows,
                                                  const std::vector<StartedSession>& started);

// The rows the session switcher keeps while `filter` is typed: those whose label holds every word of it,
// without regard to case, in their order; all of them for a blank filter.
[[nodiscard]] std::vector<SessionRow> FilterSessionRows(const std::vector<SessionRow>& rows,
                                                        std::wstring_view filter);

} // namespace ConnectProfiles
