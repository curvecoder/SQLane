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

#include "App/IconStyle.h"

// The style of the application's icons in this run: the one chosen in Tools > Settings when the
// application started. The setting applies at the next start, so a change made now must not give a
// window opened later icons of another style than the toolbars already drawn; the value is read on the
// first call, while the main frame is created, and kept. Every strip of icons asks here.
IconStyle ActiveIconStyle();

// The image list or icon of the style of this run for a resource named by the identifier of its colour
// image, the identifier the code has always loaded. A resource without variants comes back unchanged.
UINT ActiveStyleResourceId(UINT colourId);

// The small icon of the style of this run (16 px at 100 %, 32 at 200 %): the size of the panes'
// captions and of the buttons of the object list. The icon is shared and is not destroyed by the caller.
HICON LoadActiveStyleSmallIcon(UINT colourId);
