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
#ifndef __FileSystemAccess_h__
#define __FileSystemAccess_h__

namespace Platform
{
    void AppWalkDir (LPCTSTR szPath, LPCTSTR szFileMask,
                     CStringList& fileList, BOOL bSortFiles = TRUE, CStringList* folderList = 0);
    BOOL AppDeleteFiles (LPCTSTR szPath, LPCTSTR szFileMask, BOOL bAndSubdir);
    BOOL AppDeleteDirectory (LPCTSTR szPath);
    void AppGetPath (CString& path);
    void AppGetFullPathName (LPCTSTR path, CString& fullPath);

    bool AppGetFileAttrs (
            LPCTSTR szPath, DWORD* attrs, __int64* fileSize = 0,
            __int64* creationTime = 0, __int64* lastWriteTime = 0
        );
    bool AppGetFileAttrs (LPCTSTR szPath, BY_HANDLE_FILE_INFORMATION*);

    bool AppShellOpenFile (LPCTSTR file);
    bool AppIsFolder (LPCTSTR path, bool nothrow);
    void AppCreateFolderHierarchy (LPCTSTR path);
    void AppGetLastError (CString&);
}//namespace Platform

#endif//__FileSystemAccess_h__
