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

// 14.08.2002 bug fix, empty string cannot be saved in in combo box history
// 24.09.2007 some improvements taken from sqltools++ by Randolf Geist

#include "stdafx.h"
#include "ComboHistory.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

using namespace std;

namespace Controls
{

void AppRestoreHistory (CComboBox& wndList, LPCTSTR szSection, LPCTSTR szEntry, int nSize)
{
    BOOL useRegistry = AfxGetApp()->m_pszRegistryKey ?  TRUE : FALSE;

    wndList.ResetContent();

    for (int i(0); i < nSize; i++)
    {
        CString strEntry, strBuffer;
        strEntry.Format(useRegistry ? _T("%s_%d") : _T("%s_v2_%d"), (LPCTSTR)szEntry, i);
        
        if (useRegistry)
            strBuffer = AfxGetApp()->GetProfileString(szSection, strEntry);
        else
        {
            LPBYTE data; 
            UINT   bytes;
            if (AfxGetApp()->GetProfileBinary(szSection, strEntry, &data, &bytes))
                strBuffer = Text::wstr(string((const char*)data, bytes)).c_str();
        }

        if (!i)
            wndList.SetWindowText(strBuffer);

        if (!strBuffer.IsEmpty())
            wndList.AddString(strBuffer);
        else 
            if (i) break; // only the first string can be null
    }
}

void AppSaveHistory (CComboBox& wndList, LPCTSTR szSection, LPCTSTR szEntry, int nSize)
{
    BOOL useRegistry = AfxGetApp()->m_pszRegistryKey ?  TRUE : FALSE;

    int i(0);
    CString strText, strEntry;
    wndList.GetWindowText(strText);

    strEntry.Format(useRegistry ? L"%s_%d" : L"%s_v2_%d", szEntry, i);
    if (useRegistry)
        AfxGetApp()->WriteProfileString(szSection, strEntry, strText);
    else
    {
        string utf8buffer = Text::str(strText);
        AfxGetApp()->WriteProfileBinary(szSection, strEntry, (LPBYTE)utf8buffer.data(), utf8buffer.length());
    }
    i++;

    int nCount = wndList.GetCount();
    for (int j(0); i < nSize && j < nCount; i++, j++)
    {
        CString strBuffer;

        while (j < nCount)
        {
            wndList.GetLBText(j, strBuffer);

            if (strBuffer == strText) j++;
            else break;
        }

        if (strBuffer.IsEmpty()
        || strBuffer == strText) break;

        strEntry.Format(useRegistry ? L"%s_%d" : L"%s_v2_%d", szEntry, i);
        if (useRegistry)
            AfxGetApp()->WriteProfileString(szSection, strEntry, strBuffer);
        else
        {
            string utf8buffer = Text::str(strBuffer);
            AfxGetApp()->WriteProfileBinary(szSection, strEntry, (LPBYTE)utf8buffer.data(), utf8buffer.length());
        }
    }
}

}//namespace Controls
