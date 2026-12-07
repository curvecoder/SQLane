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

#include "HealthCheck/DatabaseIdentity.h"

#include "HealthCheck/HealthReportWriter.h"
#include "MetaDictionary/DictionarySession.h"
#include "OCI8/ServerVersion.h"

#include <string>

namespace HealthCheck {

void ReadDatabaseIdentity(OraMetaDict::DictionarySession& session, ReportContext& context)
{
    const OCI8::EServerVersion version = session.GetVersion();
    // CON_NAME exists from 12c; asked of an older server, SYS_CONTEXT raises ORA-02003.
    OraMetaDict::DictionaryQuery names(
        session,
        version >= OCI8::esvServer12X
            ? "SELECT SYS_CONTEXT('USERENV', 'DB_NAME'), SYS_CONTEXT('USERENV', 'CON_NAME'), "
              "SYS_CONTEXT('USERENV', 'SESSION_USER') FROM dual"
            : "SELECT SYS_CONTEXT('USERENV', 'DB_NAME'), NULL, SYS_CONTEXT('USERENV', 'SESSION_USER') "
              "FROM dual");
    names.Execute();
    if (names.Fetch()) {
        context.database = names.ToString(0);
        const std::string container = names.ToString(1);
        context.container = container == context.database ? std::string() : container;
        context.account = names.ToString(2);
    }

    // VERSION_FULL (18c and later) gives the release update, VERSION only the base release.
    OraMetaDict::DictionaryQuery release(
        session, version >= OCI8::esvServer19X
                     ? "SELECT version_full FROM product_component_version WHERE product LIKE 'Oracle%'"
                     : "SELECT version FROM product_component_version WHERE product LIKE 'Oracle%'");
    release.Execute();
    if (release.Fetch()) {
        context.version = release.ToString(0);
    }
}

} // namespace HealthCheck
