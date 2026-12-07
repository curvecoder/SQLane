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
#include "App/ActiveIconStyle.h"
#include "App/IconStyle.h"
#include "Controls/ScreenScale.h"
#include "resource.h"

namespace
{
    constexpr int kSmallImageSize = 16;
    constexpr int kLargeImageSize = 24;
    // The scale at which the 24 px images are drawn at their nominal size.
    constexpr double kLargeImageScale = 1.5;

    // The resources of a strip, by size in pixels. The colour bitmap of each size also names the TOOLBAR
    // resource. Not "small": windows.h defines it as a macro.
    struct StripResources
    {
        IconBitmapIds size16;
        IconBitmapIds size24;
    };

    StripResources ResourcesOf(ToolbarStrip strip)
    {
        switch (strip)
        {
        case ToolbarStrip::File:
            return { { IDT_FILE, IDT_FILE_STRONG, IDT_FILE_MONO },
                     { IDT_FILE_LARGE, IDT_FILE_STRONG_LARGE, IDT_FILE_MONO_LARGE } };
        case ToolbarStrip::Sql:
            return { { IDT_SQL, IDT_SQL_STRONG, IDT_SQL_MONO },
                     { IDT_SQL_LARGE, IDT_SQL_STRONG_LARGE, IDT_SQL_MONO_LARGE } };
        case ToolbarStrip::Connect:
            return { { IDT_CONNECT, IDT_CONNECT_STRONG, IDT_CONNECT_MONO },
                     { IDT_CONNECT_LARGE, IDT_CONNECT_STRONG_LARGE, IDT_CONNECT_MONO_LARGE } };
        case ToolbarStrip::Booklet:
            return { { IDT_BOOKLET, IDT_BOOKLET_STRONG, IDT_BOOKLET_MONO },
                     { IDT_BOOKLET_LARGE, IDT_BOOKLET_STRONG_LARGE, IDT_BOOKLET_MONO_LARGE } };
        case ToolbarStrip::GridPopup:
            break;
        }
        return { { IDT_GRIDPOPUP, IDT_GRIDPOPUP_STRONG, IDT_GRIDPOPUP_MONO },
                 { IDT_GRIDPOPUP_LARGE, IDT_GRIDPOPUP_STRONG_LARGE, IDT_GRIDPOPUP_MONO_LARGE } };
    }
}

bool UsesLargeToolbarImages()
{
    return ScreenScale() >= kLargeImageScale;
}

ToolbarImageSet SelectToolbarImageSet(ToolbarStrip strip)
{
    const StripResources resources = ResourcesOf(strip);
    if (UsesLargeToolbarImages())
        return { IconBitmapId(resources.size24, ActiveIconStyle()), kLargeImageSize };
    return { IconBitmapId(resources.size16, ActiveIconStyle()), kSmallImageSize };
}

bool LoadScaledToolBar(CMFCToolBar& toolbar, ToolbarStrip strip)
{
    const StripResources resources = ResourcesOf(strip);
    const IconStyle style = ActiveIconStyle();
    CMFCToolBarInfo images;
    // The bitmaps of the style, of the size the TOOLBAR resource declares.
    if (UsesLargeToolbarImages())
    {
        images.m_uiHotResID = IconBitmapId(resources.size24, style);
        return toolbar.LoadToolBarEx(resources.size24.colour, images) != FALSE;
    }
    images.m_uiHotResID = IconBitmapId(resources.size16, style);
    images.m_uiLargeHotResID = IconBitmapId(resources.size24, style);
    return toolbar.LoadToolBarEx(resources.size16.colour, images) != FALSE;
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
