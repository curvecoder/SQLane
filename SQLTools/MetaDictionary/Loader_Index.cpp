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

// 17.09.2002 bug fix: cluster reengineering fails
// 14.04.2003 bug fix, Oracle9i and UTF8 data truncation
// 03.08.2003 improvement, domain index support
// 09.02.2004 bug fix, DDL reengineering: Oracle Server 8.0.5 support (indexes)
// 21.03.2004 bug fix, DDL reengineering: domain index bug (introduced in 141b46)
// 17.06.2005 B#1119107 - SYS. & dba_ views for DDL reverse-engineering (tMk).
// 08.10.2006 B#XXXXXXX - (ak) handling NULLs for PCTUSED, FREELISTS, and FREELIST GROUPS storage parameters
// 25.02.2007 improvement, partition support
// 26.09.2007 bug fix, compatibility with 8.0.X
// 18.12.2016 DDL reverse engineering incrorrectly handles function-base indexes with quoted columns
// 2017-12-31 bug fix, Oracle client version was used to control RULE hint

#include "MetaDictionary/DictionarySession.h"
#include "MetaDictionary/Loader.h"
#include "MetaDictionary/MetaCluster.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/MetaTable.h"
#include "OCI8/ServerVersion.h"
#include "Text/Substitutor.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <exception>
#include <iterator>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace OraMetaDict {

namespace {

//
//  Attention: in cluster case user_indexes or dba_indexes must be used
//  if schema is equal user, then we can use user_indexes
//  else we must use dba_indexes (user must have select grant)
//

constexpr const char* csz_tab_index_sttm = "SELECT <RULE> "
                                           "1,"
                                           "owner,"
                                           "index_name,"
                                           "<INDEX_TYPE>," // NORMAL for 7.3
                                           "table_owner,"
                                           "table_name,"
                                           "table_type,"
                                           "uniqueness,"
                                           "tablespace_name,"
                                           "initial_extent,"
                                           "next_extent,"
                                           "min_extents,"
                                           "max_extents,"
                                           "pct_increase,"
                                           "freelists,"
                                           "freelist_groups,"
                                           "pct_free,"
                                           "ini_trans,"
                                           "max_trans,"
                                           "<TEMPORARY>,"     // N for 7.3
                                           "<GENERATED>,"     // N for 7.3
                                           "<LOGGING>,"       // YES for 7.3
                                           "<COMPRESSION>,"   // NULL
                                           "<PREFIX_LENGTH>," // To_Number(NULL)
                                           "<ITYP_OWNER>,"    // NULL
                                           "<ITYP_NAME>,"     // NULL
                                           "<PARAMETERS>,"    // NULL
                                           "<PARTITIONED>,"
                                           "<BUFFER_POOL>,"
                                           "<DEGREE>,"
                                           "<INSTANCES> "
                                           "FROM sys.all_indexes "
                                           "WHERE <OWNER> = :owner "
                                           "AND <NAME> <EQUAL> :name "
                                           "UNION ALL "
                                           "SELECT "
                                           "2,"
                                           "v2.index_owner,"
                                           "v2.index_name,"
                                           "NULL,"
                                           "v2.table_owner,"
                                           "v2.table_name,"
                                           "v2.column_name,"
                                           "NULL,"
                                           "NULL,"
                                           "v2.column_position,"
                                           "To_Number(NULL),"
                                           "To_Number(NULL),"
                                           "To_Number(NULL),"
                                           "To_Number(NULL),"
                                           "To_Number(NULL),"
                                           "To_Number(NULL),"
                                           "To_Number(NULL),"
                                           "To_Number(NULL),"
                                           "To_Number(NULL),"
                                           "NULL,"
                                           "NULL,"
                                           "NULL,"
                                           "NULL,"
                                           "To_Number(NULL),"
                                           "NULL,"
                                           "NULL,"
                                           "NULL,"
                                           "NULL,"
                                           "NULL,"
                                           "NULL,"
                                           "NULL "
                                           "FROM sys.all_indexes v1, sys.all_ind_columns v2 "
                                           "WHERE v2.index_owner = v1.owner "
                                           "AND v2.index_name = v1.index_name "
                                           "AND v1.<OWNER> = :owner "
                                           "AND v1.<NAME> <EQUAL> :name";

constexpr const char* csz_ind_exp_sttm = "SELECT column_position, column_expression "
                                         "FROM sys.all_ind_expressions "
                                         "WHERE index_owner = :owner "
                                         "AND index_name = :name";

constexpr const char* csz_clu_index_sttm =
    "SELECT <RULE> "
    "1,"
    "<INDEX_OWNER>," // if (dba) then "INDEX_OWNER" else "USER"
    "index_name,"
    "<INDEX_TYPE>," // NORMAL for 7.3
    "table_owner,"
    "table_name,"
    "table_type,"
    "uniqueness,"
    "tablespace_name,"
    "initial_extent,"
    "next_extent,"
    "min_extents,"
    "max_extents,"
    "pct_increase,"
    "freelists,"
    "freelist_groups,"
    "pct_free,"
    "ini_trans,"
    "max_trans, "
    "<TEMPORARY>,"     // N for 7.3
    "<GENERATED>,"     // N for 7.3
    "<LOGGING>,"       // YES for 7.3
    "<COMPRESSION>,"   // NULL
    "<PREFIX_LENGTH>," // To_Number(NULL)
    "<ITYP_OWNER>,"    // NULL
    "<ITYP_NAME>,"     // NULL
    "<PARAMETERS>,"    // NULL
    "<PARTITIONED>,"
    "<BUFFER_POOL>,"
    "<DEGREE>,"
    "<INSTANCES> "
    "FROM <SRC_INDEXES> " // if (dba) then "dba_indexes" else "user_indexes"
    "WHERE table_owner = :owner "
    "AND table_name <EQUAL> :name "
    "AND EXISTS "
    "("
    "SELECT NULL FROM <SRC_CLUSTERS> " // if (dba) then "dba_clusters" else
                                       // "user_clusters"
    "WHERE <CLUSTER_OWNER> = :owner "
    "AND cluster_name <EQUAL> :name "
    ")";

constexpr int cn_inx_rec_type = 0;

constexpr int cn_inx_owner = 1;
constexpr int cn_inx_index_name = 2;
constexpr int cn_inx_index_type = 3;
constexpr int cn_inx_table_owner = 4;
constexpr int cn_inx_table_name = 5;
constexpr int cn_inx_uniqueness = 7;
constexpr int cn_inx_tablespace_name = 8;
constexpr int cn_inx_initial_extent = 9;
constexpr int cn_inx_next_extent = 10;
constexpr int cn_inx_min_extents = 11;
constexpr int cn_inx_max_extents = 12;
constexpr int cn_inx_pct_increase = 13;
constexpr int cn_inx_freelists = 14;
constexpr int cn_inx_freelist_groups = 15;
constexpr int cn_inx_pct_free = 16;
constexpr int cn_inx_ini_trans = 17;
constexpr int cn_inx_max_trans = 18;
constexpr int cn_inx_temporary = 19;
constexpr int cn_inx_generated = 20;
constexpr int cn_inx_logging = 21;
constexpr int cn_inx_compression = 22;
constexpr int cn_inx_prefix_length = 23;
constexpr int cn_inx_domain_owner = 24; // 03.08.2003 improvement, domain index support
constexpr int cn_inx_domain = 25;
constexpr int cn_inx_domain_params = 26;
constexpr int cn_inx_partitioned = 27;
constexpr int cn_inx_buffer_pool = 28;
constexpr int cn_inx_degree = 29;
constexpr int cn_inx_instances = 30;

constexpr int cn_inx_column_name = 6;
constexpr int cn_inx_column_position = 9;

constexpr int cn_inx_exp_column_position = 0;
constexpr int cn_inx_exp_column_expression = 1;

constexpr int IndexRecord = 1;
constexpr int IndexPrefetch = 50;
constexpr int ExpressionLimit = 4 * 1024;
constexpr int NoSuchTable = 942;

// The storage columns of a query; pctUsed is -1 when the query has none (an index has no PCTUSED).
struct StorageColumns {
    int tablespace{-1};
    int initialExtent{-1};
    int nextExtent{-1};
    int minExtents{-1};
    int maxExtents{-1};
    int pctIncrease{-1};
    int freeLists{-1};
    int freeListGroups{-1};
    int pctFree{-1};
    int pctUsed{-1};
    int iniTrans{-1};
    int maxTrans{-1};
    int bufferPool{-1};
};

void ReadStorage(const DictionaryQuery& cur, const StorageColumns& columns, TableStorage& storage)
{
    Loader::Read(cur, columns.tablespace, storage.m_strTablespaceName);
    Loader::Read(cur, columns.initialExtent, storage.m_nInitialExtent);
    Loader::Read(cur, columns.nextExtent, storage.m_nNextExtent);
    Loader::Read(cur, columns.minExtents, storage.m_nMinExtents);
    Loader::Read(cur, columns.maxExtents, storage.m_nMaxExtents);
    Loader::Read(cur, columns.pctIncrease, storage.m_nPctIncrease);
    Loader::Read(cur, columns.freeLists, storage.m_nFreeLists);
    Loader::Read(cur, columns.freeListGroups, storage.m_nFreeListGroups);
    Loader::Read(cur, columns.pctFree, storage.m_nPctFree);
    if (columns.pctUsed >= 0) {
        Loader::Read(cur, columns.pctUsed, storage.m_nPctUsed);
    }
    Loader::Read(cur, columns.iniTrans, storage.m_nIniTrans);
    Loader::Read(cur, columns.maxTrans, storage.m_nMaxTrans);
    Loader::Read(cur, columns.bufferPool, storage.m_strBufferPool);
}

constexpr StorageColumns IndexStorageColumns{cn_inx_tablespace_name, cn_inx_initial_extent,
                                             cn_inx_next_extent,     cn_inx_min_extents,
                                             cn_inx_max_extents,     cn_inx_pct_increase,
                                             cn_inx_freelists,       cn_inx_freelist_groups,
                                             cn_inx_pct_free,        -1,
                                             cn_inx_ini_trans,       cn_inx_max_trans,
                                             cn_inx_buffer_pool};

struct IndexTypeName {
    std::string_view name;
    IndexType type{IndexType::Normal};
    bool reverse{false};
};

constexpr std::array<IndexTypeName, 9> IndexTypeNames{{
    {"NORMAL", IndexType::Normal, false},
    {"NORMAL/REV", IndexType::Normal, true},
    {"BITMAP", IndexType::Bitmap, false},
    {"CLUSTER", IndexType::Cluster, false},
    {"FUNCTION-BASED NORMAL", IndexType::FunctionBased, false},
    {"FUNCTION-BASED NORMAL/REV", IndexType::FunctionBased, true},
    {"FUNCTION-BASED BITMAP", IndexType::FunctionBasedBitmap, false},
    {"IOT - TOP", IndexType::IotTop, false},
    {"DOMAIN", IndexType::Domain, false}, // 03.08.2003 improvement, domain index support
}};

void ReadIndexType(const std::string& type, Index& index)
{
    // The position rather than the iterator: std::array's iterator is a pointer under GCC and a class under
    // MSVC, which readability-qualified-auto would have spelled differently.
    const auto position = static_cast<std::size_t>(
        std::distance(IndexTypeNames.begin(),
                      std::find_if(IndexTypeNames.begin(), IndexTypeNames.end(),
                                   [&](const IndexTypeName& entry) { return entry.name == type; })));
    if (position == IndexTypeNames.size()) {
        throw std::runtime_error("Index loading error:\n\"" + type + "\" unsupporded index type!");
    }
    index.m_Type = IndexTypeNames.at(position).type;
    index.m_bReverse = IndexTypeNames.at(position).reverse;
}

bool IsFunctionBased(const Index& index)
{
    return index.m_Type == IndexType::FunctionBased || index.m_Type == IndexType::FunctionBasedBitmap;
}

struct IndexQuery {
    ObjectName object;
    bool byTable{false};
    bool isCluster{false};
    bool useDba{false};
    bool useLike{false};
};

// A column of all_indexes that an older server does not have: the value the query reads in its place.
struct VersionedColumn {
    const char* placeholder{nullptr};
    OCI8::EServerVersion lastWithout{OCI8::esvServer73X};
    const char* column{nullptr};
    const char* fallback{nullptr};
};

constexpr std::array<VersionedColumn, 13> IndexColumns{{
    {"<COMPRESSION>", OCI8::esvServer80X, "compression", "NULL"},
    {"<PREFIX_LENGTH>", OCI8::esvServer80X, "prefix_length", "To_Number(NULL)"},
    {"<ITYP_OWNER>", OCI8::esvServer80X, "ityp_owner", "NULL"},
    {"<ITYP_NAME>", OCI8::esvServer80X, "ityp_name", "NULL"},
    {"<PARAMETERS>", OCI8::esvServer80X, "parameters", "NULL"},
    {"<INDEX_TYPE>", OCI8::esvServer73X, "index_type", "'NORMAL'"},
    {"<TEMPORARY>", OCI8::esvServer73X, "temporary", "'N'"},
    {"<GENERATED>", OCI8::esvServer73X, "generated", "'N'"},
    {"<LOGGING>", OCI8::esvServer73X, "logging", "'YES'"},
    {"<PARTITIONED>", OCI8::esvServer73X, "partitioned", "'NO'"},
    {"<BUFFER_POOL>", OCI8::esvServer73X, "buffer_pool", "'DEFAULT'"},
    {"<DEGREE>", OCI8::esvServer73X, "degree", "NULL"},
    {"<INSTANCES>", OCI8::esvServer73X, "instances", "NULL"},
}};

// The indexes of a cluster of the current schema are read from the USER_ views, those of another schema from
// the DBA_ views.
void AddClusterSources(Text::Substitutor& subst, bool useDba)
{
    subst.AddPair("<INDEX_OWNER>", useDba ? "owner" : "user");
    subst.AddPair("<CLUSTER_OWNER>", useDba ? "owner" : "user");
    subst.AddPair("<SRC_INDEXES>", useDba ? "dba_indexes" : "user_indexes");
    subst.AddPair("<SRC_CLUSTERS>", useDba ? "dba_clusters" : "user_clusters");
}

std::string IndexStatement(OCI8::EServerVersion version, const IndexQuery& query)
{
    Text::Substitutor subst;
    subst.AddPair("<OWNER>", query.byTable ? "table_owner" : "owner");
    subst.AddPair("<NAME>", query.byTable ? "table_name" : "index_name");
    subst.AddPair("<EQUAL>", query.useLike ? "like" : "=");
    subst.AddPair("<RULE>", version < OCI8::esvServer10X ? "/*+RULE*/" : "");
    for (const VersionedColumn& column : IndexColumns) {
        subst.AddPair(column.placeholder, version > column.lastWithout ? column.column : column.fallback);
    }
    if (query.isCluster) {
        AddClusterSources(subst, query.useDba);
    }
    subst << (query.isCluster ? csz_clu_index_sttm : csz_tab_index_sttm);
    return subst.GetResultStr();
}

////////////////////////////////////////////////////////////////////////////////
// Partitioning
////////////////////////////////////////////////////////////////////////////////

std::string PartitionStatement(OCI8::EServerVersion version, const std::string& statement)
{
    const bool above80 = version > OCI8::esvServer80X;

    Text::Substitutor subst;
    subst.AddPair("<OWNER>", "owner");
    subst.AddPair("<NAME>", "index_name");
    subst.AddPair("<EQUAL>", "=");

    subst.AddPair("<RULE>", (version < OCI8::esvServer10X) ? "/*+RULE*/" : "");
    subst.AddPair("<COMPOSITE>", above80 ? "composite" : "NULL");
    subst.AddPair("<COMPRESSION>", above80 ? "compression" : "NULL");
    subst.AddPair("<SUBPARTITIONING_TYPE>", above80 ? "subpartitioning_type" : "NULL");
    subst.AddPair("<DEF_SUBPARTITION_COUNT>", above80 ? "def_subpartition_count" : "NULL");
    subst.AddPair("<SUBPARTITIONING_KEY_COUNT>", above80 ? "subpartitioning_key_count" : "NULL");
    subst.AddPair("<BLOCK_SIZE>", (version > OCI8::esvServer81X) ? "block_size" : "NULL");
    subst.AddPair("<INTERVAL>", (version >= OCI8::esvServer11X) ? "interval" : "NULL");
    subst.AddPair("<INTERVAL_FILTER_112>",
                  (version >= OCI8::esvServer112) ? "AND Nvl(interval, 'NO') <> 'YES'" : "");

    subst.AddPair("<SUBPART_HIGH_VALUE_DUMMY>",
                  (version == OCI8::esvServer81X)
                      ? ",(SELECT data_default high_value FROM all_tab_columns WHERE owner "
                        "= 'SYS' AND table_name = 'DUAL' AND column_name = 'DUMMY')"
                      : "");
    subst << statement.c_str();
    return subst.GetResultStr();
}

void PreparePartitionCursor(DictionaryQuery& cur, const std::string& statement, const ObjectName& object)
{
    cur.Prepare(PartitionStatement(cur.Session().GetVersion(), statement));
    cur.Bind(":owner", std::string(object.owner));
    cur.Bind(":name", std::string(object.name));
}

constexpr int cn_iot_owrflw_table_name = 0;
constexpr int cn_iot_owrflw_pct_threshold = 1;
constexpr int cn_iot_owrflw_include_column = 2;
constexpr int cn_iot_owrflw_tablespace_name = 3;
constexpr int cn_iot_owrflw_ini_trans = 4;
constexpr int cn_iot_owrflw_max_trans = 5;
constexpr int cn_iot_owrflw_initial_extent = 6;
constexpr int cn_iot_owrflw_next_extent = 7;
constexpr int cn_iot_owrflw_min_extents = 8;
constexpr int cn_iot_owrflw_max_extents = 9;
constexpr int cn_iot_owrflw_pct_increase = 10;
constexpr int cn_iot_owrflw_freelists = 11;
constexpr int cn_iot_owrflw_freelist_groups = 12;
constexpr int cn_iot_owrflw_pct_free = 13;
constexpr int cn_iot_owrflw_pct_used = 14;
constexpr int cn_iot_owrflw_logging = 15;
constexpr int cn_iot_owrflw_buffer_pool = 16;

constexpr const char* csz_iot_owrflw_sttm = "SELECT <RULE> "
                                            "v2.table_name,"
                                            "v1.pct_threshold,"
                                            "v1.include_column,"
                                            "v2.tablespace_name,"
                                            "v2.ini_trans,"
                                            "v2.max_trans,"
                                            "v2.initial_extent,"
                                            "v2.next_extent,"
                                            "v2.min_extents,"
                                            "v2.max_extents,"
                                            "v2.pct_increase,"
                                            "v2.freelists,"
                                            "v2.freelist_groups,"
                                            "v2.pct_free,"
                                            "v2.pct_used,"
                                            "v2.logging,"
                                            "v2.buffer_pool "
                                            // compress is not supported for IOT overflow
                                            "FROM sys.all_indexes v1, sys.all_tables v2 "
                                            "WHERE v1.index_type = 'IOT - TOP' "
                                            "AND v1.table_name = v2.iot_name "
                                            "AND v1.table_name = :name "
                                            "AND v1.table_owner = v2.owner "
                                            "AND v1.table_owner = :owner";

constexpr StorageColumns IotOverflowColumns{
    cn_iot_owrflw_tablespace_name, cn_iot_owrflw_initial_extent,  cn_iot_owrflw_next_extent,
    cn_iot_owrflw_min_extents,     cn_iot_owrflw_max_extents,     cn_iot_owrflw_pct_increase,
    cn_iot_owrflw_freelists,       cn_iot_owrflw_freelist_groups, cn_iot_owrflw_pct_free,
    cn_iot_owrflw_pct_used,        cn_iot_owrflw_ini_trans,       cn_iot_owrflw_max_trans,
    cn_iot_owrflw_buffer_pool};

void LoadIotOverflow(DictionarySession& session, Index& index, Table& table)
{
    DictionaryQuery cur(session, 1);
    PreparePartitionCursor(cur, csz_iot_owrflw_sttm, ObjectName{index.Owner(), index.m_strTableName});
    cur.Execute();
    if (!cur.Fetch()) {
        return;
    }
    ReadStorage(cur, IotOverflowColumns, index.m_IOTOverflow_Storage);
    Loader::ReadYes(cur, cn_iot_owrflw_logging, index.m_IOTOverflow_Storage.m_bLogging);

    index.m_IOTOverflow_PCTThreshold = cur.ToInt(cn_iot_owrflw_pct_threshold);
    table.m_IOTOverflow_includeColumn = cur.ToInt(cn_iot_owrflw_include_column);

    // The overflow segment is a table of its own, partitioned as the index: its partitioning defaults are
    // read as those of a table, and only the storage part is kept.
    Table overflow(table.GetDictionary());
    overflow.SetName(cur.ToString(cn_iot_owrflw_table_name));
    overflow.SetOwner(table.Owner());
    LoadTablePartitioning(session, overflow);
    index.m_IOTOverflowPartitionDefaultStrorage = static_cast<const TableStorage&>(overflow);
}

constexpr int cn_part_col_name = 0;

constexpr const char* csz_part_col_sttm = "SELECT column_name "
                                          "FROM sys.all_part_key_columns "
                                          "WHERE object_type = 'INDEX'"
                                          "AND owner = :owner "
                                          "AND name = :name "
                                          "ORDER BY column_position";

constexpr int cn_part_info_type = 0;
constexpr int cn_part_info_subpart_type = 1;
constexpr int cn_part_info_locality = 5;
constexpr int cn_part_info_def_tablespace_name = 6;
constexpr int cn_part_info_def_pct_free = 7;
constexpr int cn_part_info_def_ini_trans = 8;
constexpr int cn_part_info_def_max_trans = 9;
constexpr int cn_part_info_def_initial_extent = 10;
constexpr int cn_part_info_def_next_extent = 11;
constexpr int cn_part_info_def_min_extents = 12;
constexpr int cn_part_info_def_max_extents = 13;
constexpr int cn_part_info_def_pct_increase = 14;
constexpr int cn_part_info_def_freelists = 15;
constexpr int cn_part_info_def_freelist_groups = 16;
constexpr int cn_part_info_def_logging = 17;
constexpr int cn_part_info_def_buffer_pool = 18;
constexpr int cn_part_info_block_size = 19;
constexpr int cn_part_info_interval = 20;

constexpr const char* csz_part_info_sttm =
    "SELECT "
    "v1.partitioning_type, "
    "<SUBPARTITIONING_TYPE>,"
    "<DEF_SUBPARTITION_COUNT>,"
    "v1.partitioning_key_count,"
    "<SUBPARTITIONING_KEY_COUNT>,"
    "v1.locality,"
    "Nvl(v1.def_tablespace_name, v3.default_tablespace),"
    "v1.def_pct_free,"
    "v1.def_ini_trans,"
    "v1.def_max_trans,"
    "v1.def_initial_extent,"
    "v1.def_next_extent,"
    "v1.def_min_extents,"
    "v1.def_max_extents,"
    "v1.def_pct_increase,"
    "v1.def_freelists,"
    "v1.def_freelist_groups,"
    "v1.def_logging,"
    "v1.def_buffer_pool,"
    "Nvl(v2.block_size, v4.block_size),"
    "<INTERVAL> "
    "FROM sys.all_part_indexes v1,"
    "(SELECT tablespace_name, <BLOCK_SIZE> block_size FROM sys.user_tablespaces) v2, "
    "sys.user_users v3,"
    "(SELECT tablespace_name, <BLOCK_SIZE> block_size FROM sys.user_tablespaces) v4 "
    "WHERE v1.owner = :owner "
    "AND v1.<NAME> = :name "
    "AND v1.def_tablespace_name = v2.tablespace_name(+) "
    "AND v1.owner = v3.username(+) "
    "AND v3.default_tablespace = v4.tablespace_name(+) ";

constexpr int cn_part_partition_name = 0;
constexpr int cn_part_subpartition_name = 2;
constexpr int cn_part_high_value = 4;
constexpr int cn_part_tablespace_name = 6;
constexpr int cn_part_pct_free = 7;
constexpr int cn_part_ini_trans = 8;
constexpr int cn_part_max_trans = 9;
constexpr int cn_part_initial_extent = 10;
constexpr int cn_part_next_extent = 11;
constexpr int cn_part_min_extent = 12;
constexpr int cn_part_max_extent = 13;
constexpr int cn_part_pct_increase = 14;
constexpr int cn_part_freelists = 15;
constexpr int cn_part_freelist_groups = 16;
constexpr int cn_part_logging = 17;
constexpr int cn_part_buffer_pool = 19;
constexpr int cn_part_record_type = 20;

constexpr StorageColumns PartitionColumns{cn_part_tablespace_name, cn_part_initial_extent,
                                          cn_part_next_extent,     cn_part_min_extent,
                                          cn_part_max_extent,      cn_part_pct_increase,
                                          cn_part_freelists,       cn_part_freelist_groups,
                                          cn_part_pct_free,        -1,
                                          cn_part_ini_trans,       cn_part_max_trans,
                                          cn_part_buffer_pool};

constexpr const char* csz_part_sttm = "SELECT <RULE>"
                                      "partition_name,"
                                      "partition_position,"
                                      "To_Char(NULL) subpartition_name,"
                                      "To_Number(NULL) subpartition_position,"
                                      "high_value,"
                                      "<COMPOSITE>,"
                                      "tablespace_name,"
                                      "pct_free,"
                                      "ini_trans,"
                                      "max_trans,"
                                      "initial_extent,"
                                      "next_extent,"
                                      "min_extent,"
                                      "max_extent,"
                                      "pct_increase,"
                                      "freelists,"
                                      "freelist_groups,"
                                      "logging,"
                                      "<COMPRESSION>,"
                                      "buffer_pool,"
                                      "'P' record_type "
                                      "FROM sys.all_ind_partitions "
                                      "WHERE index_owner = :owner "
                                      "AND index_name = :name "
                                      "<INTERVAL_FILTER_112> ";

constexpr const char* csz_part_order_by_sttm = "ORDER BY partition_position";

constexpr const char* csz_subpart_sttm = "UNION ALL SELECT <RULE>"
                                         "partition_name,"
                                         "To_Number(NULL) partition_position,"
                                         "subpartition_name,"
                                         "subpartition_position,"
                                         "high_value,"
                                         "NULL composite,"
                                         "tablespace_name,"
                                         "To_Number(NULL) pct_free,"
                                         "To_Number(NULL) ini_trans,"
                                         "To_Number(NULL) max_trans,"
                                         "To_Number(NULL) initial_extent,"
                                         "To_Number(NULL) next_extent,"
                                         "To_Number(NULL) min_extent,"
                                         "To_Number(NULL) max_extent,"
                                         "To_Number(NULL) pct_increase,"
                                         "To_Number(NULL) freelists,"
                                         "To_Number(NULL) freelist_groups,"
                                         "logging,"
                                         "NULL compression,"
                                         "NULL buffer_pool,"
                                         "'S' record_type "
                                         "FROM sys.all_ind_subpartitions <SUBPART_HIGH_VALUE_DUMMY>"
                                         "WHERE index_owner = :owner "
                                         "AND index_name = :name "
                                         //"<INTERVAL_FILTER_112> "
                                         "ORDER BY record_type, partition_position, subpartition_position";

constexpr int cn_overflow_part_tablespace_name = 1;
constexpr int cn_overflow_part_pct_free = 2;
constexpr int cn_overflow_part_pct_used = 3;
constexpr int cn_overflow_part_ini_trans = 4;
constexpr int cn_overflow_part_max_trans = 5;
constexpr int cn_overflow_part_initial_extent = 6;
constexpr int cn_overflow_part_next_extent = 7;
constexpr int cn_overflow_part_min_extent = 8;
constexpr int cn_overflow_part_max_extent = 9;
constexpr int cn_overflow_part_pct_increase = 10;
constexpr int cn_overflow_part_freelists = 11;
constexpr int cn_overflow_part_freelist_groups = 12;
constexpr int cn_overflow_part_logging = 13;
constexpr int cn_overflow_part_buffer_pool = 15;

constexpr StorageColumns OverflowPartitionColumns{
    cn_overflow_part_tablespace_name, cn_overflow_part_initial_extent,  cn_overflow_part_next_extent,
    cn_overflow_part_min_extent,      cn_overflow_part_max_extent,      cn_overflow_part_pct_increase,
    cn_overflow_part_freelists,       cn_overflow_part_freelist_groups, cn_overflow_part_pct_free,
    cn_overflow_part_pct_used,        cn_overflow_part_ini_trans,       cn_overflow_part_max_trans,
    cn_overflow_part_buffer_pool};

constexpr const char* csz_overflow_part_sttm = "SELECT <RULE>"
                                               "partition_name,"
                                               "tablespace_name,"
                                               "pct_free,"
                                               "pct_used,"
                                               "ini_trans,"
                                               "max_trans,"
                                               "initial_extent,"
                                               "next_extent,"
                                               "min_extent,"
                                               "max_extent,"
                                               "pct_increase,"
                                               "freelists,"
                                               "freelist_groups,"
                                               "logging,"
                                               "<COMPRESSION>,"
                                               "buffer_pool "
                                               "FROM sys.all_tab_partitions "
                                               "WHERE (table_owner, table_name) = ( "
                                               "SELECT tab.owner, tab.table_name "
                                               "FROM sys.all_tables tab, sys.all_indexes ind "
                                               "WHERE ind.owner = :owner "
                                               "AND ind.index_name = :name "
                                               "AND ind.owner = tab.owner "
                                               "AND ind.table_name = tab.iot_name "
                                               ") "
                                               "ORDER BY partition_position";

PartitioningType ToPartitioningType(const std::string& text)
{
    if (text == "RANGE") {
        return PartitioningType::Range;
    }
    if (text == "HASH") {
        return PartitioningType::Hash;
    }
    if (text == "LIST") {
        return PartitioningType::List;
    }
    return PartitioningType::None;
}

void SetWhenGiven(Variable<int>& value, std::optional<int> number)
{
    if (number.has_value()) {
        value.Set(*number);
    }
}

// FREELISTS and FREELIST GROUPS at 0 mean that the partitions take the default of their tablespace.
void SetWhenNotZero(Variable<int>& value, std::optional<int> number)
{
    if (number.has_value() && *number != 0) {
        value.Set(*number);
    }
}

// The DEF_* columns of all_part_indexes are texts: a number, or DEFAULT; the extents are counted in blocks.
void ReadPartitionDefaults(const DictionaryQuery& cur, Index& index)
{
    if (!cur.IsNull(cn_part_info_block_size)) {
        const int blockSize = cur.ToInt(cn_part_info_block_size);
        if (const auto blocks = Loader::ReadPartitionDefault(cur, cn_part_info_def_initial_extent);
            blocks.has_value()) {
            index.m_nInitialExtent.Set(*blocks * blockSize);
        }
        if (const auto blocks = Loader::ReadPartitionDefault(cur, cn_part_info_def_next_extent);
            blocks.has_value()) {
            index.m_nNextExtent.Set(*blocks * blockSize);
        }
    }
    SetWhenGiven(index.m_nMinExtents, Loader::ReadPartitionDefault(cur, cn_part_info_def_min_extents));
    SetWhenGiven(index.m_nMaxExtents, Loader::ReadPartitionDefault(cur, cn_part_info_def_max_extents));
    SetWhenGiven(index.m_nPctIncrease, Loader::ReadPartitionDefault(cur, cn_part_info_def_pct_increase));
    SetWhenNotZero(index.m_nFreeLists, Loader::ReadPartitionDefault(cur, cn_part_info_def_freelists));
    SetWhenNotZero(index.m_nFreeListGroups,
                   Loader::ReadPartitionDefault(cur, cn_part_info_def_freelist_groups));

    // 'NONE', 'YES', 'NO', 'UNKNOWN'
    const std::string logging = cur.ToString(cn_part_info_def_logging);
    if (!cur.IsNull(cn_part_info_def_logging) && logging != "NONE" && logging != "UNKNOWN") {
        index.m_bLogging.Set(Loader::IsYes(logging));
    }
    //  DEFAULT, KEEP, RECYCLE
    const std::string bufferPool = cur.ToString(cn_part_info_def_buffer_pool);
    if (!cur.IsNull(cn_part_info_def_buffer_pool) && bufferPool != "DEFAULT") {
        index.m_strBufferPool.Set(bufferPool);
    }
}

void LoadPartitioningInfo(DictionarySession& session, Index& index)
{
    DictionaryQuery cur(session);
    PreparePartitionCursor(cur, csz_part_info_sttm, ObjectName{index.Owner(), index.Name()});
    cur.Execute();
    if (!cur.Fetch()) {
        return;
    }
    index.m_PartitioningType = ToPartitioningType(cur.ToString(cn_part_info_type));
    index.m_subpartitioningType = ToPartitioningType(cur.ToString(cn_part_info_subpart_type));
    index.m_bLocal = cur.ToString(cn_part_info_locality) == "LOCAL";

    Loader::Read(cur, cn_part_info_def_tablespace_name, index.m_strTablespaceName);
    Loader::Read(cur, cn_part_info_def_pct_free, index.m_nPctFree);
    Loader::Read(cur, cn_part_info_def_ini_trans, index.m_nIniTrans);
    Loader::Read(cur, cn_part_info_def_max_trans, index.m_nMaxTrans);
    ReadPartitionDefaults(cur, index);

    index.m_interval = cur.ToString(cn_part_info_interval);
}

void LoadPartitionKeyColumns(DictionarySession& session, Index& index)
{
    DictionaryQuery cur(session);
    PreparePartitionCursor(cur, csz_part_col_sttm, ObjectName{index.Owner(), index.Name()});
    cur.Execute();
    while (cur.Fetch()) {
        index.m_PartKeyColumns.push_back(cur.ToString(cn_part_col_name));
    }
}

Index::PartitionPtr ReadPartition(const DictionaryQuery& cur)
{
    auto partition = std::make_shared<IndexPartition>();
    partition->m_strHighValue = cur.ToString(cn_part_high_value);
    ReadStorage(cur, PartitionColumns, *partition);

    const std::string logging = cur.ToString(cn_part_logging);
    if (!logging.empty() && logging != "NONE") {
        partition->m_bLogging.Set(Loader::IsYes(logging));
    }
    // Oracle does not allow to change the compression of a partition.
    partition->m_bCompression.SetNull();
    return partition;
}

Index::PartitionPtr FindPartition(const Index& index, const std::string& name)
{
    const auto found =
        std::find_if(index.m_Partitions.begin(), index.m_Partitions.end(),
                     [&](const Index::PartitionPtr& partition) { return partition->m_strName == name; });
    return found != index.m_Partitions.end() ? *found : nullptr;
}

// The partitions (record type P) come first, the subpartitions (S) then, grouped by partition.
void LoadPartitions(DictionarySession& session, Index& index)
{
    std::string statement = csz_part_sttm;
    statement +=
        (index.m_subpartitioningType != PartitioningType::None) ? csz_subpart_sttm : csz_part_order_by_sttm;
    DictionaryQuery cur(session);
    PreparePartitionCursor(cur, statement, ObjectName{index.Owner(), index.Name()});

    Index::PartitionPtr parent;
    cur.Execute();
    while (cur.Fetch()) {
        const std::string recordType = cur.ToString(cn_part_record_type);
        const std::string partitionName = cur.ToString(cn_part_partition_name);
        const Index::PartitionPtr partition = ReadPartition(cur);
        if (recordType == "P") {
            partition->m_strName = partitionName;
            index.m_Partitions.push_back(partition);
            continue;
        }
        if (recordType != "S") {
            continue;
        }
        partition->m_strName = cur.ToString(cn_part_subpartition_name);
        if (!parent || parent->m_strName != partitionName) {
            parent = FindPartition(index, partitionName);
        }
        if (parent) {
            parent->m_subpartitions.push_back(partition);
        } else if (index.m_interval.empty()) {
            // The partitions an interval created are filtered out (11.2 and later) but not their
            // subpartitions: only those may miss their parent.
            throw std::runtime_error("Index subpartition loading error:\nParent partition not found!");
        }
    }
}

void LoadOverflowPartitions(DictionarySession& session, Index& index)
{
    DictionaryQuery cur(session);
    PreparePartitionCursor(cur, csz_overflow_part_sttm, ObjectName{index.Owner(), index.Name()});
    cur.Execute();
    while (cur.Fetch()) {
        auto partition = std::make_shared<TableStorage>();
        ReadStorage(cur, OverflowPartitionColumns, *partition);
        Loader::ReadYes(cur, cn_overflow_part_logging, partition->m_bLogging);
        index.m_IOTOverflowPartitions.push_back(partition);
    }
}

void LoadPartitioning(DictionarySession& session, Index& index)
{
    index.m_PartitioningType = PartitioningType::None;
    index.m_subpartitioningType = PartitioningType::None;
    LoadPartitioningInfo(session, index);
    LoadPartitionKeyColumns(session, index);
    LoadPartitions(session, index);
    if (index.m_Type == IndexType::IotTop) {
        LoadOverflowPartitions(session, index);
    }
}

////////////////////////////////////////////////////////////////////////////////
// Indexes
////////////////////////////////////////////////////////////////////////////////

void LoadExpressions(DictionarySession& session, Index& index)
{
    DictionaryQuery cur(session, csz_ind_exp_sttm, 1, ExpressionLimit);
    cur.Bind(":owner", index.Owner());
    cur.Bind(":name", index.Name());
    cur.Execute();
    while (cur.Fetch()) {
        if (!cur.IsGood(cn_inx_exp_column_expression)) {
            throw std::runtime_error("Index loading error:\nexpression is too long!");
        }
        const int position = cur.ToInt(cn_inx_exp_column_position) - 1;
        index.m_Columns[position] = cur.ToString(cn_inx_exp_column_expression);
        index.m_isExpression[position] = true;
    }
}

void ReadIndex(const DictionaryQuery& cur, Index& index)
{
    index.SetOwner(cur.ToString(cn_inx_owner));
    index.SetName(cur.ToString(cn_inx_index_name));
    index.m_strTableOwner = cur.ToString(cn_inx_table_owner);
    index.m_strTableName = cur.ToString(cn_inx_table_name);
    ReadIndexType(cur.ToString(cn_inx_index_type), index);

    index.m_bUniqueness = cur.ToString(cn_inx_uniqueness) == "UNIQUE";
    index.m_bTemporary = Loader::IsYes(cur.ToString(cn_inx_temporary));
    index.m_bGenerated = Loader::IsYes(cur.ToString(cn_inx_generated));
    Loader::ReadYes(cur, cn_inx_logging, index.m_bLogging);

    index.m_bIndexCompression = cur.ToString(cn_inx_compression) == "ENABLED";
    if (index.m_bIndexCompression) {
        index.m_nCompressionPrefixLength = cur.ToInt(cn_inx_prefix_length);
    }

    ReadStorage(cur, IndexStorageColumns, index);
    Loader::Read(cur, cn_inx_degree, index.m_nDegree);
    Loader::Read(cur, cn_inx_instances, index.m_nInstances);
    index.m_nPctUsed.SetNull();

    if (index.m_Type == IndexType::Domain) { // 03.08.2003 improvement, domain index support
        index.m_strDomainOwner = cur.ToString(cn_inx_domain_owner);
        index.m_strDomain = cur.ToString(cn_inx_domain);
        index.m_strDomainParams = cur.ToString(cn_inx_domain_params);
    }
}

void AttachToTableOrCluster(DictionarySession& session, Dictionary& dictionary, Index& index, bool byTable)
{
    const std::string key = index.Owner() + '.' + index.Name();
    try {
        if (index.m_Type == IndexType::Cluster) {
            dictionary.LookupCluster(index.m_strTableOwner, index.m_strTableName).m_setIndexes.insert(key);
            return;
        }
        Table& table = dictionary.LookupTable(index.m_strTableOwner, index.m_strTableName);
        table.m_setIndexes.insert(key);
        if (index.m_Type == IndexType::IotTop) {
            LoadIotOverflow(session, index, table);
        }
    } catch (const XNotFound&) {
        // Loaded with its table or cluster (byTable), the index must find it: the error goes up. Loaded by
        // its own name, an index whose table is not loaded stays unattached, and only its own DDL lists it.
        if (byTable) {
            throw;
        }
    }
}

void LoadIndexBody(const DictionaryQuery& cur, Dictionary& dictionary, bool byTable)
{
    Index& index = dictionary.CreateIndex(cur.ToString(cn_inx_owner), cur.ToString(cn_inx_index_name));
    ReadIndex(cur, index);
    if (IsFunctionBased(index)) {
        LoadExpressions(cur.Session(), index);
    }
    if (Loader::IsYes(cur.ToString(cn_inx_partitioned))) {
        LoadPartitioning(cur.Session(), index);
    }
    AttachToTableOrCluster(cur.Session(), dictionary, index, byTable);
}

void LoadIndexColumn(const DictionaryQuery& cur, Dictionary& dictionary)
{
    Index& index = dictionary.LookupIndex(cur.ToString(cn_inx_owner), cur.ToString(cn_inx_index_name));
    const int position = cur.ToInt(cn_inx_column_position) - 1;
    if (index.m_Columns.try_emplace(position, cur.ToString(cn_inx_column_name)).second) {
        return;
    }
    // The position of an expression of a function-based index is already filled from all_ind_expressions;
    // all_ind_columns gives a hidden column name for it.
    if (!IsFunctionBased(index)) {
        throw std::runtime_error("Index reengineering algorithm failure!");
    }
}

void LoadIndexRows(DictionarySession& session, Dictionary& dictionary, const IndexQuery& query)
{
    DictionaryQuery cur(session, IndexStatement(session.GetVersion(), query), IndexPrefetch);
    cur.Bind(":owner", std::string(query.object.owner));
    cur.Bind(":name", std::string(query.object.name));
    cur.Execute();
    while (cur.Fetch()) {
        if (cur.ToInt(cn_inx_rec_type) == IndexRecord) {
            LoadIndexBody(cur, dictionary, query.byTable);
        } else {
            LoadIndexColumn(cur, dictionary);
        }
    }
}

} // namespace

void Loader::LoadIndexes(const ObjectName& object, bool useLike)
{
    loadIndexes(object, false /*byTable*/, false /*isCluster*/, useLike);
}

void Loader::loadIndexes(const ObjectName& object, bool byTable, bool isCluster, bool useLike)
{
    const bool useDba = isCluster && m_strCurSchema != object.owner;
    try {
        LoadIndexRows(*m_session, *m_dictionary, IndexQuery{object, byTable, isCluster, useDba, useLike});
    } catch (const std::exception& error) {
        // The indexes of a cluster of another schema are read from DBA_INDEXES and DBA_CLUSTERS: without the
        // grant (ORA-00942) the user is told how to load them instead. Any other error goes up unchanged.
        if (useDba && m_session->ServerErrorCode(error) == NoSuchTable) {
            throw std::runtime_error("DBA_INDEXES or DBA_CLUSTERS is not accessble! "
                                     "Can't capture claster table definition. "
                                     "Reconnect as schema owner and repeat");
        }
        throw;
    }
}

} // namespace OraMetaDict
