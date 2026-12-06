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
constexpr int cn_ref_owner = 2;
constexpr int cn_ref_name = 3;
constexpr int cn_ref_db_link = 4;

constexpr const char* csz_syn_sttm = "SELECT <RULE> "
                                     "owner,"
                                     "synonym_name,"
                                     "table_owner,"
                                     "table_name,"
                                     "db_link "
                                     "FROM sys.all_synonyms "
                                     "WHERE owner = :owner "
                                     "AND synonym_name <EQUAL> :name";

} // namespace

void Loader::LoadSynonyms(const ObjectName& object, bool useLike)
{
    Text::Substitutor subst;
    subst.AddPair("<EQUAL>", useLike ? "like" : "=");
    subst.AddPair("<RULE>", (m_session->GetVersion() < OCI8::esvServer10X) ? "/*+RULE*/" : "");
    subst << csz_syn_sttm;

    DictionaryQuery cur(*m_session, subst.GetResultStr());
    cur.Bind(":owner", std::string(object.owner));
    cur.Bind(":name", std::string(object.name));

    cur.Execute();
    while (cur.Fetch()) {
        Synonym& synonym = m_dictionary->CreateSynonym(cur.ToString(cn_owner), cur.ToString(cn_name));
        synonym.SetOwner(cur.ToString(cn_owner));
        synonym.SetName(cur.ToString(cn_name));
        synonym.m_strRefOwner = cur.ToString(cn_ref_owner);
        synonym.m_strRefName = cur.ToString(cn_ref_name);
        synonym.m_strRefDBLink = cur.ToString(cn_ref_db_link);
    }
}

} // namespace OraMetaDict
