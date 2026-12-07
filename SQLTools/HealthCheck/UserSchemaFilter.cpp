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

#include "HealthCheck/UserSchemaFilter.h"

#include "OCI8/ServerVersion.h"

#include <string>

namespace HealthCheck {

std::string UserSchemaCondition(OCI8::EServerVersion version, const std::string& ownerColumn)
{
    return version >= OCI8::esvServer12X
               ? ownerColumn + " NOT IN (SELECT d.username FROM dba_users d WHERE d.oracle_maintained = 'Y') "
               : ownerColumn + " NOT IN ('SYS', 'SYSTEM') ";
}

} // namespace HealthCheck
