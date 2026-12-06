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

// 04.08.02 bug fix: debug privilege for 9i
// 17.06.2005 B#1119107 - SYS. & dba_ views for DDL reverse-engineering (tMk).

#include "MetaDictionary/DictionarySession.h"
#include "MetaDictionary/Loader.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaGrant.h"
#include "OCI8/ServerVersion.h"
#include "Text/Substitutor.h"

#include <string>

namespace OraMetaDict {

namespace {

constexpr int cn_grantee = 0;
constexpr int cn_table_schema = 1;
constexpr int cn_table_name = 2;
constexpr int cn_column_name = 3;
constexpr int cn_privilege = 4;
constexpr int cn_grantable = 5;

// <NAME> is table_name or grantee.
constexpr const char* csz_grant_sttm = "SELECT /*+NO_MERGE <RULE>*/ "
                                       "grantee,"
                                       "table_schema,"
                                       "table_name,"
                                       "NULL,"
                                       "privilege,"
                                       "grantable "
                                       "FROM sys.all_tab_privs "
                                       "WHERE table_schema <EQUAL> :owner "
                                       "AND <NAME> <EQUAL> :name "
                                       "UNION ALL "
                                       "SELECT /*+NO_MERGE <RULE>*/ "
                                       "grantee,"
                                       "table_schema,"
                                       "table_name,"
                                       "column_name,"
                                       "privilege,"
                                       "grantable "
                                       "FROM sys.all_col_privs "
                                       "WHERE table_schema <EQUAL> :owner "
                                       "AND <NAME> <EQUAL> :name";

constexpr int GrantPrefetch = 1000;

// A grantor holds its grants by grantee, a grantee by grantor (the owner of the object).
enum class GrantsBy : unsigned char { Grantor, Grantee };

// A grantor or a grantee appears on many rows: the first one creates it, the next ones find it.
GrantContainer& GrantContainerOf(Dictionary& dictionary, const std::string& name, GrantsBy by)
{
    try {
        if (by == GrantsBy::Grantor) {
            return dictionary.LookupGrantor(name);
        }
        return dictionary.LookupGrantee(name);
    } catch (const XNotFound&) {
        // Dictionary tells an absent object only by XNotFound: on the first row of a grantor or grantee it is
        // expected, and the container is created.
        if (by == GrantsBy::Grantor) {
            return dictionary.CreateGrantor(name);
        }
        return dictionary.CreateGrantee(name);
    }
}

// The privileges on one object for one grantee arrive on several rows, the first of which creates the grant.
Grant& GrantOf(GrantContainer& container, const std::string& grantxx, const std::string& object)
{
    try {
        return container.LookupGrant(grantxx, object);
    } catch (const XNotFound&) {
        // GrantContainer tells an absent grant only by XNotFound: expected on the first row of the grant.
        return container.CreateGrant(grantxx, object);
    }
}

void AddPrivilege(const DictionaryQuery& cur, Grant& grant)
{
    const std::string privilege = cur.ToString(cn_privilege);
    const bool withAdminOption = Loader::IsYes(cur.ToString(cn_grantable));
    if (cur.IsNull(cn_column_name)) {
        (withAdminOption ? grant.m_privilegesWithAdminOption : grant.m_privileges).insert(privilege);
    } else {
        auto& columnPrivileges =
            withAdminOption ? grant.m_colPrivilegesWithAdminOption : grant.m_colPrivileges;
        columnPrivileges[privilege].insert(cur.ToString(cn_column_name));
    }
}

void LoadGrants(DictionarySession& session, Dictionary& dictionary, const ObjectName& object, GrantsBy by,
                bool useLike)
{
    const bool byGrantor = by == GrantsBy::Grantor;
    Text::Substitutor subst;
    subst.AddPair("<EQUAL>", useLike ? "like" : "=");
    subst.AddPair("<NAME>", byGrantor ? "table_name" : "grantee");
    subst.AddPair("<RULE>", (session.GetVersion() < OCI8::esvServer10X) ? "RULE" : "");
    subst << csz_grant_sttm;

    DictionaryQuery cur(session, subst.GetResultStr(), GrantPrefetch);
    cur.Bind(":owner", std::string(object.owner));
    cur.Bind(":name", std::string(object.name));

    cur.Execute();
    while (cur.Fetch()) {
        const std::string containerName = cur.ToString(byGrantor ? cn_table_schema : cn_grantee);
        GrantContainer& container = GrantContainerOf(dictionary, containerName, by);
        container.SetName(containerName);

        Grant& grant = GrantOf(container, cur.ToString(byGrantor ? cn_grantee : cn_table_schema),
                               cur.ToString(cn_table_name));
        grant.m_strOwner = cur.ToString(cn_table_schema);
        grant.m_strName = cur.ToString(cn_table_name);
        grant.m_strGrantee = cur.ToString(cn_grantee);
        AddPrivilege(cur, grant);
    }
}

} // namespace

void Loader::LoadGrantByGrantors(const ObjectName& object, bool useLike)
{
    LoadGrants(*m_session, *m_dictionary, object, GrantsBy::Grantor, useLike);
}

void Loader::LoadGrantByGranteies(const ObjectName& object, bool useLike)
{
    LoadGrants(*m_session, *m_dictionary, object, GrantsBy::Grantee, useLike);
}

} // namespace OraMetaDict
