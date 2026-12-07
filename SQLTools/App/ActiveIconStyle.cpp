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
#include "App/ActiveIconStyle.h"
#include "OpenEditor/OEDocument.h"
#include "resource.h"

#include <array>

IconStyle ActiveIconStyle()
{
    static const IconStyle style =
        ParseIconStyle(COEDocument::GetSettingsCatalog().GetGlobalSettings()->GetIconStyle());
    return style;
}

namespace
{
    // The image lists and icons drawn by tools/toolbar_icons.py, by style. The toolbars have their own
    // table in App/ToolbarImageList.cpp, by size as well.
    constexpr std::array<IconBitmapIds, 20> kStyledResources{{
        { IDB_PANE_ICONS, IDB_PANE_ICONS_STRONG, IDB_PANE_ICONS_MONO },
        { IDB_DB_OBJ, IDB_DB_OBJ_STRONG, IDB_DB_OBJ_MONO },
        { IDB_DB_OBJ_STATE_V2, IDB_DB_OBJ_STATE_V2_STRONG, IDB_DB_OBJ_STATE_V2_MONO },
        { IDB_SQL_GENERAL_LIST, IDB_SQL_GENERAL_LIST_STRONG, IDB_SQL_GENERAL_LIST_MONO },
        { IDB_FIND_FILES, IDB_FIND_FILES_STRONG, IDB_FIND_FILES_MONO },
        { IDB_CODE_OUTLINE, IDB_CODE_OUTLINE_STRONG, IDB_CODE_OUTLINE_MONO },
        { IDI_AS_LIST, IDI_AS_LIST_STRONG, IDI_AS_LIST_MONO },
        { IDI_AS_REPORT, IDI_AS_REPORT_STRONG, IDI_AS_REPORT_MONO },
        { IDI_INVALID, IDI_INVALID_STRONG, IDI_INVALID_MONO },
        { IDI_VALID, IDI_VALID_STRONG, IDI_VALID_MONO },
        { IDI_FILTER, IDI_FILTER_STRONG, IDI_FILTER_MONO },
        { IDI_SETTINGS, IDI_SETTINGS_STRONG, IDI_SETTINGS_MONO },
        { IDI_REFRESH, IDI_REFRESH_STRONG, IDI_REFRESH_MONO },
        { IDI_OBJECT_VIEWER, IDI_OBJECT_VIEWER_STRONG, IDI_OBJECT_VIEWER_MONO },
        { IDI_OBJECT_LIST, IDI_OBJECT_LIST_STRONG, IDI_OBJECT_LIST_MONO },
        { IDI_PROPERTIES, IDI_PROPERTIES_STRONG, IDI_PROPERTIES_MONO },
        { IDI_FIND_IN_FILES, IDI_FIND_IN_FILES_STRONG, IDI_FIND_IN_FILES_MONO },
        { IDI_OPEN_FILES, IDI_OPEN_FILES_STRONG, IDI_OPEN_FILES_MONO },
        { IDI_CODE_OUTLINE, IDI_CODE_OUTLINE_STRONG, IDI_CODE_OUTLINE_MONO },
        { IDI_SNIPPETS, IDI_SNIPPETS_STRONG, IDI_SNIPPETS_MONO },
    }};
}

UINT ActiveStyleResourceId(UINT colourId)
{
    return StyledResourceId(kStyledResources, colourId, ActiveIconStyle());
}

HICON LoadActiveStyleSmallIcon(UINT colourId)
{
    const LPCTSTR name = MAKEINTRESOURCE(ActiveStyleResourceId(colourId));
    // Shared: the system frees the icon, so the panes and buttons that show it do not have to destroy it.
    return static_cast<HICON>(::LoadImage(AfxFindResourceHandle(name, RT_GROUP_ICON), name, IMAGE_ICON,
                                          ::GetSystemMetrics(SM_CXSMICON), ::GetSystemMetrics(SM_CYSMICON), LR_SHARED));
}
