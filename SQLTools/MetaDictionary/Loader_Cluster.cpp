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

// 14.04.2003 bug fix, Oracle9i and UTF8 data truncation
// 17.06.2005 B#1119107 - SYS. & dba_ views for DDL reverse-engineering (tMk).
// 08.10.2006 B#XXXXXXX - (ak) handling NULLs for PCTUSED, FREELISTS, and FREELIST GROUPS storage parameters
// 2017-12-31 bug fix, Oracle client version was used to control RULE hint
// 17.09.02 bug fix: cluster reengineering fails

#include "MetaDictionary/DictionarySession.h"
#include "MetaDictionary/Loader.h"
#include "MetaDictionary/MetaCluster.h"
#include "MetaDictionary/MetaColumn.h"
#include "MetaDictionary/MetaDictionary.h"
#include "OCI8/ServerVersion.h"
#include "Text/StringTransforms.h"
#include "Text/Substitutor.h"

#include <memory>
#include <stdexcept>
#include <string>

namespace OraMetaDict {

namespace {

constexpr int cn_owner = 0;
constexpr int cn_cluster_name = 1;
constexpr int cn_tablespace_name = 2;
constexpr int cn_pct_free = 3;
constexpr int cn_pct_used = 4;
constexpr int cn_key_size = 5;
constexpr int cn_ini_trans = 6;
constexpr int cn_max_trans = 7;
constexpr int cn_initial_extent = 8;
constexpr int cn_next_extent = 9;
constexpr int cn_min_extents = 10;
constexpr int cn_max_extents = 11;
constexpr int cn_pct_increase = 12;
constexpr int cn_freelists = 13;
constexpr int cn_freelist_groups = 14;
constexpr int cn_cluster_type = 15;
constexpr int cn_function = 16;
constexpr int cn_hashkeys = 17;
constexpr int cn_cache = 18;
constexpr int cn_buffer_pool = 19;
constexpr int cn_degree = 20;
constexpr int cn_instances = 21;

constexpr const char* csz_clu_sttm = "SELECT <RULE> "
                                     "owner,"
                                     "cluster_name,"
                                     "tablespace_name,"
                                     "pct_free,"
                                     "Nvl(pct_used, 40),"
                                     "key_size,"
                                     "ini_trans,"
                                     "max_trans,"
                                     "initial_extent,"
                                     "next_extent,"
                                     "min_extents,"
                                     "max_extents,"
                                     "pct_increase,"
                                     "Nvl(freelists, 1),"
                                     "Nvl(freelist_groups, 1),"
                                     "cluster_type,"
                                     "function,"
                                     "hashkeys,"
                                     "cache,"
                                     "<BUFFER_POOL>,"
                                     "<DEGREE>,"
                                     "<INSTANCES> "
                                     "FROM sys.all_clusters "
                                     "WHERE owner = :owner AND cluster_name <EQUAL> :name ";

constexpr int cn_hash_expression = 2;

constexpr const char* csz_hash_exp_sttm = "SELECT <RULE> "
                                          "owner,"
                                          "cluster_name,"
                                          "hash_expression "
                                          "FROM sys.all_cluster_hash_expressions "
                                          "WHERE owner = :owner AND cluster_name <EQUAL> :name ";

constexpr int cn_column_id = 2;
constexpr int cn_column_name = 3;
constexpr int cn_data_type = 4;
constexpr int cn_data_length = 5;
constexpr int cn_data_precision = 6;
constexpr int cn_data_scale = 7;
constexpr int cn_nullable = 8;

constexpr const char* csz_clu_col_sttm = "SELECT <RULE> "
                                         "owner,"
                                         "table_name,"
                                         "column_id,"
                                         "column_name,"
                                         "data_type,"
                                         "data_length,"
                                         "data_precision,"
                                         "data_scale,"
                                         "nullable "
                                         "FROM sys.all_tab_columns v1 "
                                         "WHERE (owner, table_name) IN "
                                         "(SELECT owner, cluster_name FROM sys.all_clusters) "
                                         "AND owner = :owner AND table_name <EQUAL> :name ";

constexpr int HashExpressionLimit = 64 * 1024;

void PrepareCursor(DictionaryQuery& cur, const char* statement, const ObjectName& object, bool useLike)
{
    const OCI8::EServerVersion version = cur.Session().GetVersion();
    Text::Substitutor subst;
    subst.AddPair("<EQUAL>", useLike ? "like" : "=");
    subst.AddPair("<RULE>", (version < OCI8::esvServer10X) ? "/*+RULE*/" : "");
    subst.AddPair("<BUFFER_POOL>", (version > OCI8::esvServer73X) ? "buffer_pool" : "'DEFAULT'");
    subst.AddPair("<DEGREE>", (version > OCI8::esvServer73X) ? "degree" : "NULL");
    subst.AddPair("<INSTANCES>", (version > OCI8::esvServer73X) ? "instances" : "NULL");
    subst << statement;

    cur.Prepare(subst.GetResultStr());
    cur.Bind(":owner", std::string(object.owner));
    cur.Bind(":name", std::string(object.name));
}

void LoadHashExpression(DictionarySession& session, Cluster& cluster)
{
    DictionaryQuery cur(session, 1, HashExpressionLimit);
    PrepareCursor(cur, csz_hash_exp_sttm, ObjectName{cluster.Owner(), cluster.Name()}, false);
    cur.Execute();
    if (!cur.Fetch()) {
        throw std::runtime_error("Cluster loading error:\nhash expression not found!");
    }
    if (!cur.IsGood(cn_hash_expression)) {
        throw std::runtime_error("Cluster hash expression loading error:\nsize exceed 64K!");
    }
    cluster.m_strHashExpression = cur.ToString(cn_hash_expression);
    Text::trim_symmetric(cluster.m_strHashExpression);
}

// A hash cluster uses the hash function of Oracle (DEFAULT2) or a HASH IS expression.
void ReadHashFunction(const DictionaryQuery& cur, Cluster& cluster)
{
    const std::string function = cur.ToString(cn_function);
    if (function == "HASH EXPRESSION") {
        LoadHashExpression(cur.Session(), cluster);
        return;
    }
    if (function != "DEFAULT2") {
        throw std::runtime_error("Cluster loading error:\nunsupporded hash function type!");
    }
}

void ReadStorage(const DictionaryQuery& cur, Cluster& cluster)
{
    Loader::Read(cur, cn_tablespace_name, cluster.m_strTablespaceName);
    Loader::Read(cur, cn_initial_extent, cluster.m_nInitialExtent);
    Loader::Read(cur, cn_next_extent, cluster.m_nNextExtent);
    Loader::Read(cur, cn_min_extents, cluster.m_nMinExtents);
    Loader::Read(cur, cn_max_extents, cluster.m_nMaxExtents);
    Loader::Read(cur, cn_pct_increase, cluster.m_nPctIncrease);
    Loader::Read(cur, cn_freelists, cluster.m_nFreeLists);
    Loader::Read(cur, cn_freelist_groups, cluster.m_nFreeListGroups);
    Loader::Read(cur, cn_pct_free, cluster.m_nPctFree);
    Loader::Read(cur, cn_pct_used, cluster.m_nPctUsed);
    Loader::Read(cur, cn_ini_trans, cluster.m_nIniTrans);
    Loader::Read(cur, cn_max_trans, cluster.m_nMaxTrans);
    Loader::Read(cur, cn_buffer_pool, cluster.m_strBufferPool);
    Loader::Read(cur, cn_degree, cluster.m_nDegree);
    Loader::Read(cur, cn_instances, cluster.m_nInstances);
}

const Cluster& ReadCluster(const DictionaryQuery& cur, Dictionary& dictionary)
{
    Cluster& cluster = dictionary.CreateCluster(cur.ToString(cn_owner), cur.ToString(cn_cluster_name));
    cluster.SetOwner(cur.ToString(cn_owner));
    cluster.SetName(cur.ToString(cn_cluster_name));
    cluster.m_bIsHash = cur.ToString(cn_cluster_type) == "HASH";
    cluster.m_strSize = cur.ToString(cn_key_size);
    cluster.m_strHashKeys = cur.ToString(cn_hashkeys);
    ReadStorage(cur, cluster);
    cluster.m_bCache = Loader::IsYes(cur.ToString(cn_cache));
    if (cluster.m_bIsHash) {
        ReadHashFunction(cur, cluster);
    }
    return cluster;
}

// The key columns of a cluster are the columns ALL_TAB_COLUMNS lists under the name of the cluster.
void ReadClusterColumn(const DictionaryQuery& cur, Dictionary& dictionary)
{
    Cluster& cluster = dictionary.LookupCluster(cur.ToString(cn_owner), cur.ToString(cn_cluster_name));
    auto column = std::make_shared<Column>();
    column->m_strColumnName = cur.ToString(cn_column_name);
    column->m_strDataType = cur.ToString(cn_data_type);
    column->m_nDataPrecision = cur.ToInt(cn_data_precision, -1);
    column->m_nDataScale = cur.ToInt(cn_data_scale, -1);
    column->m_nDataLength = cur.ToInt(cn_data_length);
    column->m_bNullable = Loader::IsYes(cur.ToString(cn_nullable));
    cluster.m_Columns[cur.ToInt(cn_column_id)] = column;
}

} // namespace

void Loader::LoadClusters(const ObjectName& object, bool useLike)
{
    bool found = false;
    {
        DictionaryQuery cur(*m_session);
        PrepareCursor(cur, csz_clu_sttm, object, useLike);
        cur.Execute();
        while (cur.Fetch()) {
            found = true;
            const Cluster& cluster = ReadCluster(cur, *m_dictionary);
            if (!cluster.m_bIsHash) {
                loadIndexes(std::string(object.owner).c_str(), cluster.Name().c_str(), true /*byTable*/,
                            true /*isCluster*/, false /*useLike*/);
            }
        }
    }
    if (!found) {
        return;
    }

    DictionaryQuery cur(*m_session);
    PrepareCursor(cur, csz_clu_col_sttm, object, useLike);
    cur.Execute();
    while (cur.Fetch()) {
        ReadClusterColumn(cur, *m_dictionary);
    }
}

} // namespace OraMetaDict
