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

#include "Controls/FolderTreeImages.h"

#include <shellapi.h>

namespace
{
    HICON StockIcon(SHSTOCKICONID id)
    {
        SHSTOCKICONINFO info = {};
        info.cbSize = sizeof info;
        return SUCCEEDED(::SHGetStockIconInfo(id, SHGSI_ICON | SHGSI_SMALLICON, &info)) ? info.hIcon : nullptr;
    }

    // The folder icon with a square of `color` in its lower left corner, as a 32-bit bitmap with alpha:
    // the square is written pixel by pixel, GDI would leave its alpha at zero.
    HBITMAP ColoredFolder(HICON folder, int size, COLORREF color)
    {
        BITMAPINFO format = {};
        format.bmiHeader.biSize = sizeof format.bmiHeader;
        format.bmiHeader.biWidth = size;
        format.bmiHeader.biHeight = -size;
        format.bmiHeader.biPlanes = 1;
        format.bmiHeader.biBitCount = 32;
        format.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        // Out of GDI resources, the folder keeps the plain image rather than a blank one.
        if (!folder)
            return nullptr;
        HBITMAP bitmap = ::CreateDIBSection(nullptr, &format, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!bitmap)
            return nullptr;
        HDC dc = ::CreateCompatibleDC(nullptr);
        if (!dc)
        {
            ::DeleteObject(bitmap);
            return nullptr;
        }
        HGDIOBJ previous = ::SelectObject(dc, bitmap);
        ::DrawIconEx(dc, 0, 0, folder, size, size, 0, nullptr, DI_NORMAL);
        ::GdiFlush();
        auto* pixels = static_cast<DWORD*>(bits);
        const int square = size * 7 / 16;
        const DWORD pixel = 0xFF000000 | (GetRValue(color) << 16) | (GetGValue(color) << 8) | GetBValue(color);
        for (int row = size - square; row < size; ++row)
            for (int column = 0; column < square; ++column)
                pixels[row * size + column] = pixel;
        ::SelectObject(dc, previous);
        ::DeleteDC(dc);
        return bitmap;
    }
}

FolderTreeImages::~FolderTreeImages()
{
    if (m_images)
        ::ImageList_Destroy(m_images);
}

void FolderTreeImages::Create(HWND window)
{
    const int size = ::GetSystemMetricsForDpi(SM_CXSMICON, ::GetDpiForWindow(window));
    m_images = ::ImageList_Create(size, size, ILC_COLOR32, 4, 4);
    HICON folder = StockIcon(SIID_FOLDER);
    m_folderImage = Add(folder);
    if (folder)
        ::DestroyIcon(folder);
}

int FolderTreeImages::Add(HICON icon)
{
    return m_images && icon ? ::ImageList_AddIcon(m_images, icon) : -1;
}

int FolderTreeImages::FolderImage(const std::optional<ConnectProfiles::FolderColor>& color)
{
    if (!color || !m_images)
        return m_folderImage;
    const COLORREF reference = RGB(color->red, color->green, color->blue);
    if (const auto known = m_colorImages.find(reference); known != m_colorImages.end())
        return known->second;
    int width = 0;
    int height = 0;
    ::ImageList_GetIconSize(m_images, &width, &height);
    HICON folder = StockIcon(SIID_FOLDER);
    HBITMAP bitmap = ColoredFolder(folder, width, reference);
    if (folder)
        ::DestroyIcon(folder);
    if (!bitmap)
        return m_folderImage;
    const int added = ::ImageList_Add(m_images, bitmap, nullptr);
    ::DeleteObject(bitmap);
    const int image = added < 0 ? m_folderImage : added;
    m_colorImages.emplace(reference, image);
    return image;
}
