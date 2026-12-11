/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2004 Aleksey Kochetov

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

#include "ReportScope/ReportScope.h"

#include <filesystem>

namespace SpaceTools {

// Reads where the space of the database goes on the open connection in the background, then writes the space
// usage report under Reports\<database> in the settings folder and opens it in an editor tab. A target rewrites
// that report in place.
void SubmitSpaceUsageReportTask(const ReportScope::Scope& scope,
                                const std::filesystem::path& target = std::filesystem::path());

} // namespace SpaceTools
