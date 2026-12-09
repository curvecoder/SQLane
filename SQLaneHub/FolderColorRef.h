// The colour of a folder as GDI draws it, and back.

#pragma once

#include "ConnectData/ConnectionFolders.h"

inline COLORREF ToColorRef(const ConnectProfiles::FolderColor& color)
{
    return RGB(color.red, color.green, color.blue);
}

inline ConnectProfiles::FolderColor ToFolderColor(COLORREF color)
{
    return ConnectProfiles::FolderColor{ GetRValue(color), GetGValue(color), GetBValue(color) };
}
