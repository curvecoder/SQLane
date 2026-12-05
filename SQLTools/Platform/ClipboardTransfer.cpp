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

// 24.09.2007 some improvements taken from sqltools++ by Randolf Geist
// 2016.06.28 cleaned up AppCopyTextToClipboard / AppSetClipboardText

#include "stdafx.h"
#include <afxole.h>
#include "ClipboardTransfer.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

namespace Platform
{

void AppCopyTextToClipboard (const CString& theText)
{
    if (::OpenClipboard(NULL))
    {
        CWaitCursor wait;
        ::EmptyClipboard();

        if (theText.GetLength())
        {
            size_t size = sizeof(TCHAR) * (theText.GetLength() + 1);
            HGLOBAL hDataDest = ::GlobalAlloc(GMEM_MOVEABLE|GMEM_DDESHARE, size);
            
            if (hDataDest)
            {
                void* dest = ::GlobalLock(hDataDest);

                if (dest)
                    memcpy(dest, (LPCTSTR)theText, size);

                ::GlobalUnlock(hDataDest);
                ::SetClipboardData(CF_UNICODETEXT, hDataDest);
            }
        }
        ::CloseClipboard();
    }
}

bool AppSetClipboardText (const char* text, int length, UINT format /*= CF_TEXT*/)
{
    HGLOBAL hData = GlobalAlloc(GMEM_MOVEABLE|GMEM_DDESHARE, length + 1);
    
    if (hData)
    {
        if (void* mem = GlobalLock(hData)) 
        {
            memcpy(mem, text, length + 1);
            ::GlobalUnlock(hData);
        }
    }
    return ::SetClipboardData(format, hData) ? true : false;
}

bool AppSetClipboardText (const wchar_t* text, int length, UINT format /*= CF_UNICODETEXT*/)
{
    int size = sizeof(wchar_t) * (length + 1);
    HGLOBAL hData = ::GlobalAlloc(GMEM_MOVEABLE|GMEM_DDESHARE, size);
    if (hData)
    {
        if (void* dest = ::GlobalLock(hData))
        {
            memcpy(dest, text, size);
            ::GlobalUnlock(hData);
        }
    }
    return ::SetClipboardData(format, hData);
}

bool AppGetClipboardText (std::string& buffer, UINT format /*= CF_TEXT*/)
{
    if (HGLOBAL hData = ::GetClipboardData(format))
        if (char* text = (char*)GlobalLock(hData)) 
        {
            buffer = text;
            GlobalUnlock(hData);
            return true;
        }
    return false;
}

bool AppGetClipboardText (CString& buffer, UINT format /*= CF_UNICODETEXT*/)
{
    if (HGLOBAL hData = ::GetClipboardData(format))
        if (TCHAR* text = (TCHAR*)GlobalLock(hData)) 
        {
            buffer = text;
            GlobalUnlock(hData);
            return true;
        }
    return false;
}

bool AppGetDragAndDroData (std::string& buffer, COleDataObject* pDataObject, CLIPFORMAT format /*= CF_TEXT*/)
{
    if (HGLOBAL hData = pDataObject->GetGlobalData(format))
        if (char* text = (char*)GlobalLock(hData)) 
        {
            buffer = text;
            GlobalUnlock(hData);
            return true;
        }
    return false;
}

bool AppGetDragAndDroData (std::wstring& buffer, COleDataObject* pDataObject, CLIPFORMAT format /*= CF_UNICODETEXT*/)
{
    if (HGLOBAL hData = pDataObject->GetGlobalData(format))
        if (wchar_t* text = (wchar_t*)GlobalLock(hData)) 
        {
            buffer = text;
            GlobalUnlock(hData);
            return true;
        }
    return false;
}

bool AppGetDragAndDroData (CString& buffer, COleDataObject* pDataObject, CLIPFORMAT format /*= CF_UNICODETEXT*/)
{
    if (HGLOBAL hData = pDataObject->GetGlobalData(format))
        if (TCHAR* text = (TCHAR*)GlobalLock(hData)) 
        {
            buffer = text;
            GlobalUnlock(hData);
            return true;
        }
    return false;
}

}//namespace Platform
