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
#include "MetaDictionary/MetaSnapshotLog.h"
#include "OCI8/ServerVersion.h"
#include "Text/Substitutor.h"

#include <string>

namespace OraMetaDict {

namespace {

constexpr int cn_tbl_owner = 0;
constexpr int cn_tbl_table_name = 1;
constexpr int cn_tbl_tablespace = 2;
constexpr int cn_tbl_pct_free = 3;
constexpr int cn_tbl_pct_used = 4;
constexpr int cn_tbl_ini_trans = 5;
constexpr int cn_tbl_max_trans = 6;
constexpr int cn_tbl_initial_extent = 7;
constexpr int cn_tbl_next_extent = 8;
constexpr int cn_tbl_min_extents = 9;
constexpr int cn_tbl_max_extents = 10;
constexpr int cn_tbl_pct_increase = 11;
constexpr int cn_tbl_freelists = 12;
constexpr int cn_tbl_freelist_groups = 13;

constexpr const char* csz_log_sttm = "SELECT <RULE> "
                                     "l.log_owner,"
                                     "l.master,"
                                     "t.tablespace_name,"
                                     "t.pct_free,"
                                     "Nvl(t.pct_used, 30),"
                                     "t.ini_trans,"
                                     "t.max_trans,"
                                     "t.initial_extent,"
                                     "t.next_extent,"
                                     "t.min_extents,"
                                     "t.max_extents,"
                                     "t.pct_increase, "
                                     "Nvl(t.freelists, 1),"
                                     "Nvl(t.freelist_groups, 1) "
                                     "FROM <V_SNAPSHOT_LOGS> l, sys.all_tables t "
                                     "WHERE l.log_owner = t.owner "
                                     "AND l.log_table = t.table_name "
                                     "AND l.log_owner = :owner AND l.master <EQUAL> :name";

// The logs of another schema come from ALL_SNAPSHOT_LOGS, which Oracle 7 did not have: DBA_SNAPSHOT_LOGS
// there.
const char* SnapshotLogsView(bool useAll, OCI8::EServerVersion version)
{
    if (!useAll) {
        return "user_snapshot_logs";
    }
    return (version >= OCI8::esvServer80X) ? "sys.all_snapshot_logs" : "dba_snapshot_logs";
}

void ReadStorage(const DictionaryQuery& cur, SnapshotLog& log)
{
    Loader::Read(cur, cn_tbl_tablespace, log.m_strTablespaceName);
    Loader::Read(cur, cn_tbl_initial_extent, log.m_nInitialExtent);
    Loader::Read(cur, cn_tbl_next_extent, log.m_nNextExtent);
    Loader::Read(cur, cn_tbl_min_extents, log.m_nMinExtents);
    Loader::Read(cur, cn_tbl_max_extents, log.m_nMaxExtents);
    Loader::Read(cur, cn_tbl_pct_increase, log.m_nPctIncrease);
    Loader::Read(cur, cn_tbl_freelists, log.m_nFreeLists);
    Loader::Read(cur, cn_tbl_freelist_groups, log.m_nFreeListGroups);
    Loader::Read(cur, cn_tbl_pct_free, log.m_nPctFree);
    Loader::Read(cur, cn_tbl_pct_used, log.m_nPctUsed);
    Loader::Read(cur, cn_tbl_ini_trans, log.m_nIniTrans);
    Loader::Read(cur, cn_tbl_max_trans, log.m_nMaxTrans);
}

} // namespace

void Loader::LoadSnapshotLogs(const ObjectName& object, bool useLike)
{
    const OCI8::EServerVersion version = m_session->GetVersion();

    Text::Substitutor subst;
    subst.AddPair("<RULE>", (version < OCI8::esvServer10X) ? "/*+RULE*/" : "");
    subst.AddPair("<V_SNAPSHOT_LOGS>", SnapshotLogsView(m_strCurSchema != object.owner, version));
    subst.AddPair("<EQUAL>", useLike ? "like" : "=");
    subst << csz_log_sttm;

    DictionaryQuery cur(*m_session, subst.GetResultStr());
    cur.Bind(":owner", std::string(object.owner));
    cur.Bind(":name", std::string(object.name));

    cur.Execute();
    while (cur.Fetch()) {
        SnapshotLog& log =
            m_dictionary->CreateSnapshotLog(cur.ToString(cn_tbl_owner), cur.ToString(cn_tbl_table_name));
        log.SetOwner(cur.ToString(cn_tbl_owner));
        log.SetName(cur.ToString(cn_tbl_table_name));
        ReadStorage(cur, log);
    }
}

} // namespace OraMetaDict
