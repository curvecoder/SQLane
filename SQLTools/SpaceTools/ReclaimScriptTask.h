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

namespace SpaceTools {

// Asks whether to measure the segments exactly (full mode, DBMS_SPACE) or from the statistics (quick mode),
// then reads the reclaimable space on the open connection in the background and opens the statements as a
// SQL script under Reports\<database> in the settings folder. Nothing is run on the database.
void SubmitReclaimScriptTask(const ReportScope::Scope& scope);

} // namespace SpaceTools
