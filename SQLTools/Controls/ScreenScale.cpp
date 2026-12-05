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
#include "Controls/ScreenScale.h"

double ScreenScale()
{
    // MFC's measure (LOGPIXELSX / 96), the factor its toolbars and menus are enlarged by, so that
    // custom drawing grows in step with them. It reads 1.0 up to 110 %.
    return GetGlobalData()->GetRibbonImageScale();
}

int ScaleToScreen(int pixels)
{
    return static_cast<int>(pixels * ScreenScale() + 0.5);
}
