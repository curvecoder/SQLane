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

// The images of a tree of connection folders, shared by SQLane Hub and the Connect dialog of SQLane: the
// folder icon of Windows, and the same folder marked with the colour a folder is given in the Hub. Plain
// Win32, so that both executables build it the same way.

#pragma once

#include "ConnectData/ConnectionFolders.h"

#include <windows.h>
#include <commctrl.h>

#include <map>
#include <optional>

class FolderTreeImages
{
public:
    FolderTreeImages() = default;
    ~FolderTreeImages();
    FolderTreeImages(const FolderTreeImages&) = delete;
    FolderTreeImages& operator=(const FolderTreeImages&) = delete;

    // The image list, sized for the small icons at the DPI of `window`, with the plain folder image.
    void Create(HWND window);
    [[nodiscard]] HIMAGELIST Handle() const { return m_images; }
    // Adds an image of the same size, and returns its index, or -1.
    int Add(HICON icon);
    // The plain folder without a colour; the folder marked with `color` otherwise, made on first use.
    int FolderImage(const std::optional<ConnectProfiles::FolderColor>& color);

private:
    HIMAGELIST m_images = nullptr;
    std::map<COLORREF, int> m_colorImages;
    int m_folderImage = 0;
};
