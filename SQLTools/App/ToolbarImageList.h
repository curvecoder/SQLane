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

// The strips of toolbar icons. Each has a bitmap per size (16 and 24 px) and per style (App/IconStyle.h).
enum class ToolbarStrip {
    File,
    Sql,
    Connect,
    Booklet,
    GridPopup,
};

// A toolbar bitmap and the size of its square images.
struct ToolbarImageSet
{
    UINT bitmapId;
    int imageSize;
};

// From 150 % the toolbars load their 24 px images and draw them as they are; below, the 16 px
// images, which CMFCToolBar enlarges itself to the screen's scale (20 px at 125 %). The
// application is DPI aware for the primary monitor only, so the choice is made once.
bool UsesLargeToolbarImages();

// The bitmap of the strip in the size UsesLargeToolbarImages picks and the style ActiveIconStyle gives.
ToolbarImageSet SelectToolbarImageSet(ToolbarStrip strip);

// Loads a CMFCToolBar with the images SelectToolbarImageSet picks. The TOOLBAR resource that lists the
// buttons does not follow the style: CMFCToolBar names it by the identifier of the colour bitmap, of the
// size picked, and takes the bitmap of the style from the parameters. With the 16 px set the 24 px one
// stays the large icons of View > Large Toolbar Icons; with the 24 px set MFC stretches it.
bool LoadScaledToolBar(CMFCToolBar& toolbar, ToolbarStrip strip);

// Fills images with the square images of a 32-bit toolbar bitmap, alpha channel included.
// TB_ADDBITMAP remaps the colours of a toolbar bitmap and CToolBar::LoadBitmap refuses one above 8 bits
// per pixel: the toolbars that are not CMFCToolBar take their generated images through an image list.
bool LoadToolbarImages(CImageList& images, const ToolbarImageSet& set);
