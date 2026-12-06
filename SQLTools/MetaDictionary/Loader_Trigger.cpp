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

// 22.04.2002 "Load DDL script" fails on table with trigger which body is bigger then 4K
// 14.04.2003 bug fix, Oracle9i and UTF8 data truncation
// 08.02.2004 bug fix, DDL reengineering: 64K limit for trigger increaced to 512M
// 17.06.2005 B#1119107 - SYS. & dba_ views for DDL reverse-engineering (tMk)
// 19.01.2006 B#1404162 - Trigger with CALL - unsupported syntax (tMk)
// 22.10.2006 B#XXXXXXX - (ak) compatibily issue with Oracle & and 8.0.X

#include "MetaDictionary/DictionarySession.h"
#include "MetaDictionary/Loader.h"
#include "MetaDictionary/LongTextReader.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaTable.h"
#include "MetaDictionary/MetaTrigger.h"
#include "MetaDictionary/MetaView.h"
#include "OCI8/ServerVersion.h"
#include "Text/Substitutor.h"

#include <set>
#include <string>
#include <vector>

namespace OraMetaDict {

namespace {

constexpr const char* csz_trg_sttm = "SELECT <RULE> "
                                     "owner,"
                                     "trigger_name,"
                                     "table_owner,"
                                     "table_name,"
                                     "referencing_names,"
                                     "when_clause,"
                                     "description,"
                                     "trigger_body,"
                                     "status,"
                                     "<ACTION_TYPE>,"
                                     "<BASE_OBJECT_TYPE> "
                                     "FROM sys.all_triggers "
                                     "WHERE <OWNER> = :owner "
                                     "AND <NAME> <EQUAL> :name";

constexpr int cn_owner = 0;
constexpr int cn_trigger_name = 1;
constexpr int cn_table_owner = 2;
constexpr int cn_table_name = 3;
constexpr int cn_ref_names = 4;
constexpr int cn_when_clause = 5;
constexpr int cn_description = 6;
constexpr int cn_trigger_body = 7;
constexpr int cn_status = 8;
constexpr int cn_action_type = 9;
constexpr int cn_base_object_type = 10;

constexpr int TriggerTextLimit = 1024;

struct TriggerQuery {
    ObjectName object;
    // The triggers of the tables named object.name, otherwise the triggers named object.name.
    bool byTable{false};
    bool useLike{false};
    int textLimit{0};
};

std::string TriggerStatement(OCI8::EServerVersion version, const TriggerQuery& query)
{
    Text::Substitutor subst;
    subst.AddPair("<EQUAL>", query.useLike ? "like" : "=");
    subst.AddPair("<OWNER>", query.byTable ? "table_owner" : "owner");
    subst.AddPair("<NAME>", query.byTable ? "table_name" : "trigger_name");
    subst.AddPair("<RULE>", (version < OCI8::esvServer10X) ? "/*+RULE*/" : "");
    subst.AddPair("<ACTION_TYPE>", (version > OCI8::esvServer80X) ? "action_type" : "NULL");
    subst.AddPair("<BASE_OBJECT_TYPE>", (version > OCI8::esvServer9X) ? "base_object_type" : "'TABLE'");
    subst << csz_trg_sttm;
    return subst.GetResultStr();
}

std::set<std::string>* TriggersOfView(Dictionary& dictionary, const Trigger& trigger)
{
    try {
        return &dictionary.LookupView(trigger.m_strTableOwner, trigger.m_strTableName).m_setTriggers;
    } catch (const XNotFound&) {
        // The trigger is on neither a loaded table nor a loaded view (a schema or database trigger, or an
        // object outside what was loaded): it is not attached to any object.
        return nullptr;
    }
}

// The triggers of the table or view the trigger is on, when that object is loaded.
std::set<std::string>* TriggersOfBaseObject(Dictionary& dictionary, const Trigger& trigger)
{
    try {
        return &dictionary.LookupTable(trigger.m_strTableOwner, trigger.m_strTableName).m_setTriggers;
    } catch (const XNotFound&) {
        // Dictionary tells an absent object only by XNotFound: the trigger may be on a view.
        return TriggersOfView(dictionary, trigger);
    }
}

void ReadTrigger(const DictionaryQuery& cur, Dictionary& dictionary)
{
    Trigger& trigger = dictionary.CreateTrigger(cur.ToString(cn_owner), cur.ToString(cn_trigger_name));
    trigger.SetOwner(cur.ToString(cn_owner));
    trigger.SetName(cur.ToString(cn_trigger_name));
    trigger.m_strTableOwner = cur.ToString(cn_table_owner);
    trigger.m_strTableName = cur.ToString(cn_table_name);
    trigger.m_strDescription = cur.ToString(cn_description);
    trigger.m_strWhenClause = cur.ToString(cn_when_clause);
    trigger.m_strRefNames = cur.ToString(cn_ref_names);
    trigger.m_strTriggerBody = cur.ToString(cn_trigger_body);
    trigger.m_strStatus = cur.ToString(cn_status);
    trigger.m_strActionType = cur.ToString(cn_action_type);
    trigger.m_strBaseObjectType = cur.ToString(cn_base_object_type);

    // The body of a CALL trigger ends with a semicolon that its DDL does not accept (ORA-00911).
    if (trigger.m_strActionType == "CALL" && !trigger.m_strTriggerBody.empty() &&
        trigger.m_strTriggerBody.back() == ';') {
        trigger.m_strTriggerBody.pop_back();
    }

    if (std::set<std::string>* triggers = TriggersOfBaseObject(dictionary, trigger)) {
        triggers->insert(trigger.Owner() + '.' + trigger.Name());
    }
}

// Loads the triggers of the query; returns the names of those whose text overflowed the buffer.
std::vector<std::string> LoadTriggersWithin(DictionarySession& session, Dictionary& dictionary,
                                            const TriggerQuery& query)
{
    DictionaryQuery cur(session, TriggerStatement(session.GetVersion(), query), query.useLike ? 32 : 1,
                        query.textLimit);
    cur.Bind(":owner", std::string(query.object.owner));
    cur.Bind(":name", std::string(query.object.name));

    std::vector<std::string> overflowed;
    cur.Execute();
    while (cur.Fetch()) {
        if (cur.IsRecordGood()) {
            ReadTrigger(cur, dictionary);
        } else {
            overflowed.push_back(cur.ToString(cn_trigger_name));
        }
    }
    return overflowed;
}

void LoadTriggers(DictionarySession& session, Dictionary& dictionary, const TriggerQuery& query)
{
    // As in the original, a trigger is read again by its name in the owner the query was given, which is the
    // owner of the table when the triggers are loaded by table.
    ReadOverflowedTexts(LoadTriggersWithin(session, dictionary, query), query.textLimit,
                        "Trigger loading error:\n text size exceed 512K!",
                        [&](const std::string& name, int textLimit) {
                            const TriggerQuery byName{{query.object.owner, name}, false, false, textLimit};
                            return LoadTriggersWithin(session, dictionary, byName);
                        });
}

} // namespace

void Loader::LoadTriggers(const ObjectName& object, bool byTable, bool useLike)
{
    OraMetaDict::LoadTriggers(*m_session, *m_dictionary,
                              TriggerQuery{object, byTable, useLike, TriggerTextLimit});
}

} // namespace OraMetaDict
