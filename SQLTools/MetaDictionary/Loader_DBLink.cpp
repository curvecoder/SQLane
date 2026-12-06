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

// 2017-12-31 bug fix, Oracle client version was used to control RULE hint

#include "MetaDictionary/DictionarySession.h"
#include "MetaDictionary/Loader.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaSynonym.h"
#include "OCI8/ServerVersion.h"
#include "Text/Substitutor.h"

#include <string>

namespace OraMetaDict {

namespace {

constexpr int cn_owner = 0;
constexpr int cn_name = 1;
constexpr int cn_username = 2;
constexpr int cn_host = 3;
constexpr int cn_password = 4;

constexpr const char* csz_dbl_sttm = "SELECT <RULE> "
                                     "<OWNER>,"
                                     "db_link,"
                                     "username,"
                                     "host,"
                                     "<PASSWORD> "
                                     "FROM <V_DB_LINKS> "
                                     "WHERE db_link <EQUAL> :name"
                                     "<OWNER_EQL>";

} // namespace

// The links of the current schema come from USER_DB_LINKS, the only view that shows their password; those of
// another schema from ALL_DB_LINKS, without it.
void Loader::LoadDBLinks(const ObjectName& object, bool useLike)
{
    const bool useAll = m_strCurSchema != object.owner;

    Text::Substitutor subst;
    subst.AddPair("<OWNER>", useAll ? "owner" : "USER");
    subst.AddPair("<PASSWORD>", useAll ? "NULL" : "password");
    subst.AddPair("<V_DB_LINKS>", useAll ? "sys.all_db_links" : "user_db_links");
    subst.AddPair("<OWNER_EQL>", useAll ? " AND owner = :owner" : "");
    subst.AddPair("<EQUAL>", useLike ? "like" : "=");
    subst.AddPair("<RULE>", (m_session->GetVersion() < OCI8::esvServer10X) ? "/*+RULE*/" : "");
    subst << csz_dbl_sttm;

    DictionaryQuery cur(*m_session, subst.GetResultStr());
    if (useAll) {
        cur.Bind(":owner", std::string(object.owner));
    }
    cur.Bind(":name", std::string(object.name));

    cur.Execute();
    while (cur.Fetch()) {
        DBLink& link = m_dictionary->CreateDBLink(cur.ToString(cn_owner), cur.ToString(cn_name));
        link.SetOwner(cur.ToString(cn_owner));
        link.SetName(cur.ToString(cn_name));
        link.m_strUser = cur.ToString(cn_username);
        link.m_strHost = cur.ToString(cn_host);
        link.m_strPassword = cur.ToString(cn_password);
    }
}

} // namespace OraMetaDict
