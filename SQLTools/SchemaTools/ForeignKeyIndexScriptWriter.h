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
#include "SchemaTools/UnindexedForeignKeys.h"

#include <ostream>
#include <vector>

namespace SchemaTools {

// One CREATE INDEX per unindexed foreign key, each after a comment naming the key, its columns and its parent
// table. The tool runs none of them.
void WriteForeignKeyIndexScript(std::ostream& out, const HealthCheck::ReportContext& context,
                                const std::vector<UnindexedForeignKey>& keys);

} // namespace SchemaTools
