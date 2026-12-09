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

#include "stdafx.h"
#include "Dialogs/ConnectFolderTree.h"

#include <algorithm>

using namespace ConnectProfiles;

void CConnectFolderTree::Fill (const std::vector<FolderSettings>& folders, const std::vector<ConnectEntry>& entries)
{
    if (!m_images.Handle())
    {
        m_images.Create(m_hWnd);
        SetImageList(CImageList::FromHandle(m_images.Handle()), TVSIL_NORMAL);
    }
    DeleteAllItems();
    m_paths.clear();

    std::vector<FolderPath> connectionFolders;
    connectionFolders.reserve(entries.size());
    std::transform(entries.begin(), entries.end(), std::back_inserter(connectionFolders),
        [](const ConnectEntry& entry) { return FolderPath::Parse(entry.GetFolder()); });

    const int image = m_images.FolderImage(std::nullopt);
    HTREEITEM all = InsertItem(TVIF_TEXT | TVIF_IMAGE | TVIF_SELECTEDIMAGE | TVIF_PARAM, L"All connections",
                               image, image, 0, 0, 0, TVI_ROOT, TVI_LAST);
    insertFolders(BuildTree(folders, connectionFolders), all, folders);
    Expand(all, TVE_EXPAND);
    SelectItem(all);
}

void CConnectFolderTree::insertFolders (const FolderNode& node, HTREEITEM parent, const std::vector<FolderSettings>& folders)
{
    for (const FolderNode& folder : node.folders)
    {
        const auto settings = std::find_if(folders.begin(), folders.end(),
            [&folder](const FolderSettings& declared) { return declared.path == folder.path; });
        const int image = m_images.FolderImage(settings == folders.end() ? std::nullopt : settings->color);
        m_paths.push_back(folder.path);
        HTREEITEM item = InsertItem(TVIF_TEXT | TVIF_IMAGE | TVIF_SELECTEDIMAGE | TVIF_PARAM,
                                    folder.path.Names().back().c_str(), image, image, 0, 0,
                                    static_cast<LPARAM>(m_paths.size()), parent, TVI_LAST);
        insertFolders(folder, item, folders);
        Expand(item, TVE_EXPAND);
    }
}

std::optional<FolderPath> CConnectFolderTree::SelectedFolder () const
{
    HTREEITEM item = GetSelectedItem();
    const auto index = item ? static_cast<std::size_t>(GetItemData(item)) : 0;
    if (index == 0 || index > m_paths.size())
        return std::nullopt;
    return m_paths[index - 1];
}
