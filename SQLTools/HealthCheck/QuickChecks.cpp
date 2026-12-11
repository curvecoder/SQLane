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

#include "HealthCheck/QuickChecks.h"

#include "HealthCheck/AccountStatusCheck.h"
#include "HealthCheck/CheckRunner.h"
#include "HealthCheck/InvalidObjectsCheck.h"
#include "HealthCheck/TablespaceUsageCheck.h"
#include "HealthCheck/UnusableIndexesCheck.h"
#include "ReportScope/ReportScope.h"

#include <memory>
#include <vector>

namespace HealthCheck {

std::vector<std::unique_ptr<Check>> MakeQuickChecks(const ReportScope::Scope& scope)
{
    std::vector<std::unique_ptr<Check>> checks;
    checks.push_back(std::make_unique<TablespaceUsageCheck>(scope));
    checks.push_back(std::make_unique<AccountStatusCheck>(scope));
    checks.push_back(std::make_unique<InvalidObjectsCheck>(scope));
    checks.push_back(std::make_unique<UnusableIndexesCheck>(scope));
    return checks;
}

} // namespace HealthCheck
