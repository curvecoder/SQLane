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

// Flat borders for the views of the main window. Windows draws a view's WS_EX_CLIENTEDGE as a sunken 3D
// edge, a WS_EX_STATICEDGE as a thin one and a WS_BORDER as a dark line, all in system greys the white
// chrome has no other use for. Every
// child window of a top-level window that is not a dialog gets them redrawn after Windows: the outer
// pixel in the rule colour of the chrome and, for the two pixels of a client edge, the inner one in the
// window colour, so no window changes size.
// Dialogs keep the themed borders of their controls, and so do edit, combo and button controls wherever
// they are: their theme already draws them flat.
class FlatBorderRenderer
{
public:
    // Subclasses `frame`, to cover the grey line Windows draws under its menu bar, the child windows it
    // already has and, through a hook on the user interface thread, every child window created
    // afterwards. Called once, from that thread.
    static void Install(const CWnd& frame, COLORREF rule);
    static void Uninstall();
};
