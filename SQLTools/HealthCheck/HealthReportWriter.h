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

#include "HealthCheck/Finding.h"
#include "HealthCheck/NameMasker.h"
#include "HealthCheck/Thresholds.h"

#include <ostream>
#include <string>
#include <vector>

namespace HealthCheck {

// What the report says about where and when it was taken. The time is given formatted, so that the writer
// reads no clock.
struct ReportContext {
    std::string database;
    // CDB$ROOT, a PDB name, or empty for a database that is not a container database.
    std::string container;
    std::string version;
    std::string account;
    std::string generatedAt;
    std::string product;
    CheckMode mode = CheckMode::Quick;
    // The scope the user chose for the report, one field per line; empty when it reads everything.
    std::vector<std::string> scope;
};

// The health report in Markdown: header, summary by severity, one section per area (with the checks that
// looked, so an empty section is not read as a clean one), the checks not run, the thresholds, and the
// proposed scripts in an appendix, none of them run.
void WriteHealthReport(std::ostream& out, const ReportContext& context,
                       const std::vector<CheckResult>& results, const Thresholds& thresholds,
                       NameMasker& masker);

// The measures of the report in JSON, for comparing reports and projecting a history.
void WriteHealthMeasures(std::ostream& out, const ReportContext& context,
                         const std::vector<CheckResult>& results, NameMasker& masker);

} // namespace HealthCheck
