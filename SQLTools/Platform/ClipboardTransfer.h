/* 
    Copyright (C) 2002 Aleksey Kochetov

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

// Split from Common/AppUtilities.h on 2026-11-27 (one header per responsibility).

#pragma once
#ifndef __ClipboardTransfer_h__
#define __ClipboardTransfer_h__

#include <string>

namespace Platform
{
    void AppCopyTextToClipboard (const CString& theText);

    bool AppSetClipboardText (const char*, int, UINT = CF_TEXT);
    bool AppSetClipboardText (const wchar_t*, int, UINT = CF_UNICODETEXT);
    bool AppGetClipboardText (std::string&, UINT = CF_TEXT);
    bool AppGetClipboardText (CString&, UINT = CF_UNICODETEXT);
    bool AppGetDragAndDroData (std::string&, COleDataObject*, CLIPFORMAT = CF_TEXT);
    bool AppGetDragAndDroData (std::wstring&, COleDataObject*, CLIPFORMAT = CF_UNICODETEXT);
    bool AppGetDragAndDroData (CString&, COleDataObject*, CLIPFORMAT = CF_UNICODETEXT);
}//namespace Platform

#endif//__ClipboardTransfer_h__
