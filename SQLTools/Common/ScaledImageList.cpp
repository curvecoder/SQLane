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
#include "Common/ScaledImageList.h"
#include <gdiplus.h>
#include <memory>

namespace
{
    int ScaledPixels(int pixels, double scale)
    {
        return static_cast<int>(pixels * scale + 0.5);
    }

    // ImageList_Add takes the pixels of a 32-bit DIB section with straight (not premultiplied) alpha.
    HBITMAP CreateStraightAlphaDib(Gdiplus::Bitmap& source)
    {
        const UINT width = source.GetWidth();
        const UINT height = source.GetHeight();

        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = static_cast<LONG>(width);
        info.bmiHeader.biHeight = -static_cast<LONG>(height);
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;

        void* bits = nullptr;
        const HBITMAP dib = ::CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (dib == nullptr)
            return nullptr;

        // GDI+ writes the pixels straight into the DIB section, converted to straight alpha.
        Gdiplus::BitmapData data{};
        data.Width = width;
        data.Height = height;
        data.Stride = static_cast<INT>(width * 4);
        data.PixelFormat = PixelFormat32bppARGB;
        data.Scan0 = bits;

        Gdiplus::Rect rect(0, 0, static_cast<INT>(width), static_cast<INT>(height));
        if (source.LockBits(&rect, Gdiplus::ImageLockModeRead | Gdiplus::ImageLockModeUserInputBuf, PixelFormat32bppARGB, &data) != Gdiplus::Ok)
        {
            ::DeleteObject(dib);
            return nullptr;
        }
        source.UnlockBits(&data);
        return dib;
    }

    // Each image is cut out of the strip and enlarged on its own: the bicubic filter reads a few pixels
    // around what it draws, and with a source rectangle GDI+ reads them in the neighbouring image.
    bool DrawScaledImages(Gdiplus::Bitmap& strip, Gdiplus::Bitmap& target, CSize source, CSize scaled, int count, COLORREF transparent)
    {
        Gdiplus::Graphics graphics(&target);
        graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);

        const Gdiplus::Color key(GetRValue(transparent), GetGValue(transparent), GetBValue(transparent));
        Gdiplus::ImageAttributes attributes;
        attributes.SetColorKey(key, key);
        // Beyond the edges of the image the filter reads its own mirrored edge.
        attributes.SetWrapMode(Gdiplus::WrapModeTileFlipXY);

        for (int index = 0; index < count; ++index)
        {
            const std::unique_ptr<Gdiplus::Bitmap> image(strip.Clone(index * source.cx, 0, source.cx, source.cy, PixelFormat32bppARGB));
            if (image == nullptr || image->GetLastStatus() != Gdiplus::Ok)
                return false;

            const Gdiplus::Rect destination(index * scaled.cx, 0, scaled.cx, scaled.cy);
            if (graphics.DrawImage(image.get(), destination, 0, 0, source.cx, source.cy, Gdiplus::UnitPixel, &attributes) != Gdiplus::Ok)
                return false;
        }
        return true;
    }
}

bool LoadScaledImageList(CImageList& images, UINT bitmapId, int imageWidth, COLORREF transparent)
{
    // MFC's measure of the screen's scale (LOGPIXELSX / 96), the factor its toolbars and menus use too.
    const double scale = GetGlobalData()->GetRibbonImageScale();
    if (scale <= 1.0)
        return images.Create(bitmapId, imageWidth, 0, transparent) != FALSE;

    const HINSTANCE module = AfxFindResourceHandle(MAKEINTRESOURCE(bitmapId), RT_BITMAP);
    Gdiplus::Bitmap strip(module, MAKEINTRESOURCEW(bitmapId));
    if (strip.GetLastStatus() != Gdiplus::Ok || imageWidth <= 0)
        return false;

    const CSize source(imageWidth, static_cast<int>(strip.GetHeight()));
    const CSize scaled(ScaledPixels(source.cx, scale), ScaledPixels(source.cy, scale));
    const int count = static_cast<int>(strip.GetWidth()) / imageWidth;

    Gdiplus::Bitmap target(scaled.cx * count, scaled.cy, PixelFormat32bppARGB);
    if (target.GetLastStatus() != Gdiplus::Ok || !DrawScaledImages(strip, target, source, scaled, count, transparent))
        return false;

    CBitmap bitmap;
    bitmap.Attach(CreateStraightAlphaDib(target));
    if (bitmap.GetSafeHandle() == nullptr)
        return false;

    if (!images.Create(scaled.cx, scaled.cy, ILC_COLOR32, count, 4))
        return false;

    return images.Add(&bitmap, static_cast<CBitmap*>(nullptr)) != -1;
}
