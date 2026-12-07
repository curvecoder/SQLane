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

#pragma once

// Fills images with the images of a bitmap strip drawn for 100 %, each imageWidth pixels wide and as
// tall as the strip, enlarged to the screen's scale. The pixels of the transparent colour become
// transparent before the enlargement, so that the smoothing does not blend that colour into the
// edges. At 100 % this is CImageList::Create(bitmapId, imageWidth, 0, transparent), unchanged.
bool LoadScaledImageList(CImageList& images, UINT bitmapId, int imageWidth, COLORREF transparent);

// The same for a 32-bit bitmap whose alpha channel gives the transparency, as the generated image lists
// of tools/toolbar_icons.py: the image list keeps that channel (ILC_COLOR32), at 100 % too.
bool LoadScaledImageList(CImageList& images, UINT bitmapId, int imageWidth);
