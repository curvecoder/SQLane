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

// The folders of connections.xml in the Connect dialog, as SQLane Hub arranges them: "All connections",
// then the tree of folders, each folder with the colour the Hub gave it. Choosing a folder filters the list
// of profiles; the folders are arranged in the Hub only.

#pragma once

#include "ConnectData/ConnectData.h"
#include "ConnectData/ConnectionFolders.h"
#include "Controls/FolderTreeImages.h"

#include <optional>
#include <vector>

class CConnectFolderTree : public CTreeCtrl
{
public:
    // Shows the declared folders and those the connections are in, every folder expanded, "All connections"
    // selected.
    void Fill (const std::vector<ConnectProfiles::FolderSettings>& folders, const std::vector<ConnectEntry>& entries);
    // The folder chosen, or nothing for "All connections".
    std::optional<ConnectProfiles::FolderPath> SelectedFolder () const;

private:
    void insertFolders (const ConnectProfiles::FolderNode& node, HTREEITEM parent,
                        const std::vector<ConnectProfiles::FolderSettings>& folders);

    FolderTreeImages m_images;
    // The folder of each folder item, whose data is its index here plus one; "All connections" holds 0.
    std::vector<ConnectProfiles::FolderPath> m_paths;
};
