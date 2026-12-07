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

#include "HealthCheck/HealthReportWriter.h"
#include "SpaceTools/SpaceUsage.h"

#include <ostream>

namespace SpaceTools {

// The space usage report in Markdown: header, tablespaces, schemas (the Oracle-maintained ones on one line,
// as they are not the user's to act on), and the largest segments.
void WriteSpaceUsageReport(std::ostream& out, const HealthCheck::ReportContext& context,
                           const SpaceUsage& usage);

} // namespace SpaceTools
