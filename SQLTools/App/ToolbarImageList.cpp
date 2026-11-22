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

#include "stdafx.h"
#include "App/ToolbarImageList.h"

namespace
{
    constexpr int kSmallImageSize = 16;
    constexpr int kLargeImageSize = 24;
    // The scale at which the 24 px images are drawn at their nominal size.
    constexpr double kLargeImageScale = 1.5;
}

bool UsesLargeToolbarImages()
{
    // MFC's own measure of the screen's scale (LOGPIXELSX / 96), the factor CMFCToolBar enlarges its images by.
    return GetGlobalData()->GetRibbonImageScale() >= kLargeImageScale;
}

ToolbarImageSet SelectToolbarImageSet(UINT smallBitmapId, UINT largeBitmapId)
{
    if (UsesLargeToolbarImages())
        return { largeBitmapId, kLargeImageSize };
    return { smallBitmapId, kSmallImageSize };
}

bool LoadScaledToolBar(CMFCToolBar& toolbar, UINT smallToolbarId, UINT largeToolbarId)
{
    const ToolbarImageSet set = SelectToolbarImageSet(smallToolbarId, largeToolbarId);
    CMFCToolBarInfo images;
    if (set.bitmapId == smallToolbarId)
        images.m_uiLargeHotResID = largeToolbarId;
    return toolbar.LoadToolBarEx(set.bitmapId, images) != FALSE;
}

bool LoadToolbarImages(CImageList& images, const ToolbarImageSet& set)
{
    const HINSTANCE module = AfxFindResourceHandle(MAKEINTRESOURCE(set.bitmapId), RT_BITMAP);
    // A DIB section keeps the bitmap's own pixels: a device-dependent bitmap would lose the alpha channel.
    const auto bitmap = static_cast<HBITMAP>(::LoadImage(module, MAKEINTRESOURCE(set.bitmapId), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
    if (bitmap == nullptr)
        return false;

    CBitmap strip;
    strip.Attach(bitmap);

    if (!images.Create(set.imageSize, set.imageSize, ILC_COLOR32, 0, 4))
        return false;

    return images.Add(&strip, static_cast<CBitmap*>(nullptr)) != -1;
}
