/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2015,2017 Aleksey Kochetov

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

// 06.04.2003 bug fix, some oracle 9i privilege are not supported
// 13.06.2005 B#1078885 - Doubled GRANT when extracting Columns Privilages (tMk).

#include "MetaDictionary/MetaGrant.h"

#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/TextOutput.h"

#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>

namespace OraMetaDict {

namespace {

using Privileges = std::set<std::string>;
using ColumnPrivileges = std::map<std::string, std::set<std::string>>;

// " ON <object> TO <grantee>[ WITH GRANT OPTION];" and the end of the line.
void WriteGrantTarget(const Grant& grant, TextOutput& out, const WriteSettings& settings,
                      bool withGrantOption)
{
    out.Put(" ON ");
    out.PutOwnerAndName(grant.m_strOwner, grant.m_strName, settings.m_ShemaName);
    out.Put(" TO ");
    out.SafeWriteDBName(grant.m_strGrantee);
    if (withGrantOption) {
        out.Put(" WITH GRANT OPTION");
    }
    out.Put(settings.m_EndOfShortStatement);
    out.NewLine();
}

void WritePrivileges(const Grant& grant, TextOutput& out, const WriteSettings& settings,
                     const Privileges& privileges, bool withGrantOption)
{
    if (privileges.empty()) {
        return;
    }
    out.Put("GRANT ");
    const char* separator = "";
    for (const std::string& privilege : privileges) {
        out.Put(separator);
        out.Put(privilege);
        separator = ",";
    }
    WriteGrantTarget(grant, out, settings, withGrantOption);
}

// The queue privileges of Advanced Queuing (ENQUEUE, DEQUEUE) are also granted through
// DBMS_AQADM.GRANT_QUEUE_PRIVILEGE.
void WriteQueuePrivilege(const Grant& grant, TextOutput& out, const WriteSettings& settings,
                         std::string_view operation, bool withGrantOption)
{
    out.Put("exec Dbms_Aqadm.Grant_Queue_Privilege('");
    out.Put(std::string(operation));
    out.Put("', '");
    out.PutOwnerAndName(grant.m_strOwner, grant.m_strName, settings.m_ShemaName);
    out.Put("','");
    out.SafeWriteDBName(grant.m_strGrantee);
    out.Put(withGrantOption ? "', TRUE);" : "', FALSE);");
    out.NewLine();
}

void WriteColumnPrivileges(const Grant& grant, TextOutput& out, const WriteSettings& settings,
                           const ColumnPrivileges& privileges, bool withGrantOption)
{
    if (privileges.empty()) {
        return;
    }
    out.Put("GRANT ");
    const char* separator = "";
    for (const auto& [privilege, columns] : privileges) {
        out.Put(separator);
        out.Put(privilege);
        out.Put("(");
        const char* columnSeparator = "";
        for (const std::string& column : columns) {
            out.Put(columnSeparator);
            out.SafeWriteDBName(column);
            columnSeparator = ", ";
        }
        out.Put(")");
        separator = ", ";
    }
    WriteGrantTarget(grant, out, settings, withGrantOption);
}

} // namespace

void Grant::Write(TextOutput& out, const WriteSettings& settings) const
{
    for (const bool withGrantOption : {false, true}) {
        const Privileges& privileges = withGrantOption ? m_privilegesWithAdminOption : m_privileges;
        WritePrivileges(*this, out, settings, privileges, withGrantOption);
        if (privileges.count("ENQUEUE") != 0) {
            WriteQueuePrivilege(*this, out, settings, "enqueue", withGrantOption);
        }
        if (privileges.count("DEQUEUE") != 0) {
            WriteQueuePrivilege(*this, out, settings, "dequeue", withGrantOption);
        }
    }
    for (const bool withGrantOption : {false, true}) {
        WriteColumnPrivileges(*this, out, settings,
                              withGrantOption ? m_colPrivilegesWithAdminOption : m_colPrivileges,
                              withGrantOption);
    }
}

Grant& GrantContainer::CreateGrant(std::string_view grantxx, std::string_view object)
{
    std::string key = make_key(grantxx, object);
    if (m_grants.find(key) != m_grants.end()) {
        throw XAlreadyExists(key);
    }
    return *m_grants.emplace(std::move(key), std::make_unique<Grant>()).first->second;
}

Grant& GrantContainer::LookupGrant(std::string_view grantxx, std::string_view object)
{
    const std::string key = make_key(grantxx, object);
    const auto grant = m_grants.find(key);
    if (grant == m_grants.end()) {
        throw XNotFound(key);
    }
    return *grant->second;
}

void GrantContainer::EnumGrants(void (*pfnDo)(const Grant&, void*), void* param) const
{
    ForEachGrant([pfnDo, param](const Grant& grant) { pfnDo(grant, param); });
}

int GrantContainer::Write(TextOutput& out, const WriteSettings& settings) const
{
    ForEachGrant([&out, &settings](const Grant& grant) { grant.Write(out, settings); });
    return 0;
}

void GrantContainer::ForEachGrant(const std::function<void(const Grant&)>& action) const
{
    for (const auto& entry : m_grants) {
        action(*entry.second);
    }
}

void Grantor::WriteObjectGrants(std::string_view name, TextOutput& out, const WriteSettings& settings) const
{
    ForEachGrant([name, &out, &settings](const Grant& grant) {
        if (grant.m_strName == name) {
            grant.Write(out, settings);
        }
    });
}

} // namespace OraMetaDict
