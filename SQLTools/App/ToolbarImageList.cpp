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

bool LoadToolbarImages(CImageList& images, UINT bitmapId, int imageSize)
{
    const HINSTANCE module = AfxFindResourceHandle(MAKEINTRESOURCE(bitmapId), RT_BITMAP);
    // A DIB section keeps the bitmap's own pixels: a device-dependent bitmap would lose the alpha channel.
    const auto bitmap = static_cast<HBITMAP>(::LoadImage(module, MAKEINTRESOURCE(bitmapId), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
    if (bitmap == nullptr)
        return false;

    CBitmap strip;
    strip.Attach(bitmap);

    if (!images.Create(imageSize, imageSize, ILC_COLOR32, 0, 4))
        return false;

    return images.Add(&strip, static_cast<CBitmap*>(nullptr)) != -1;
}
