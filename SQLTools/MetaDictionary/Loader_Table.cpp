/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2007, 2017 Aleksey Kochetov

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

/*
    29.05.2002 bug fix, using number intead of integer
    10.02.2003 bug fix, wrong declaration length of character type column for fixed charset
    14.04.2003 bug fix, Oracle9i and UTF8 data truncation
    09.02.2004 bug fix, DDL reengineering: Oracle Server 8.0.5 support (tables)
    17.06.2005 B#1119107 - SYS. & dba_ views for DDL reverse-engineering (tMk).
    08.10.2006 B#XXXXXXX - (ak) handling NULLs for PCTUSED, FREELISTS, and FREELIST GROUPS storage parameters
    25.02.2007 improvement, partition support
    26.09.2007 bug fix, compatibility with 8.0.X
    2011.11.06 bug fix, DDL reengineering returns wrong column size for CHAR types in AL32UTF8 database
    2011.11.06 bug fix, DDL reengineering returns zero column size for RAW type
    2017-12-31 bug fix, Oracle client version was used to control RULE hint
    2017-12-31 improvement, DDL reverse engineering handles 12c indentity columns
*/

#include "MetaDictionary/DictionarySession.h"
#include "MetaDictionary/Loader.h"
#include "MetaDictionary/MetaColumn.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/MetaTable.h"
#include "MetaDictionary/PartitionReader.h"
#include "MetaDictionary/VersionedColumns.h"
#include "OCI8/ServerVersion.h"
#include "Text/StringTransforms.h"
#include "Text/Substitutor.h"

#include <array>
#include <exception>
#include <memory>
#include <stdexcept>
#include <string>

namespace OraMetaDict {

namespace {

constexpr int TablePrefetch = 50;
constexpr int TableStringLimit = 196;
constexpr int LongTextLimit = 4 * 1024;
constexpr int ClusterColumnPrefetch = 20;
constexpr int NoSuchTable = 942;
constexpr int TableRecord = 1;

constexpr int cn_rec_type = 0;

constexpr int cn_tbl_owner = 1;
constexpr int cn_tbl_table_name = 2;
constexpr int cn_tbl_tablespace = 3;
constexpr int cn_tbl_cluster = 4;
constexpr int cn_tbl_initial_extent = 5;
constexpr int cn_tbl_next_extent = 6;
constexpr int cn_tbl_min_extents = 7;
constexpr int cn_tbl_max_extents = 8;
constexpr int cn_tbl_pct_increase = 9;
constexpr int cn_tbl_freelists = 10;
constexpr int cn_tbl_freelist_groups = 11;
constexpr int cn_tbl_pct_free = 12;
constexpr int cn_tbl_pct_used = 13;
constexpr int cn_tbl_ini_trans = 14;
constexpr int cn_tbl_max_trans = 15;
constexpr int cn_tbl_cache = 16;
constexpr int cn_tbl_temporary = 17;
constexpr int cn_tbl_duration = 18;
constexpr int cn_tbl_iot_type = 19;
constexpr int cn_tbl_logging = 20;
constexpr int cn_tbl_partitioned = 21;
constexpr int cn_tbl_buffer_pool = 22;
constexpr int cn_tbl_row_movement = 23;
constexpr int cn_tbl_compression = 24;
constexpr int cn_tbl_degree = 25;
constexpr int cn_tbl_instances = 26;
constexpr int cn_tbl_compress_for = 27;

constexpr int cn_cmt_owner = 1;
constexpr int cn_cmt_table_name = 2;
constexpr int cn_cmt_comments = 3;

constexpr const char* csz_tab_sttm = "SELECT <RULE> 1,"
                                     "owner,"
                                     "table_name,"
                                     "tablespace_name,"
                                     "cluster_name,"
                                     "initial_extent,"
                                     "next_extent,"
                                     "min_extents,"
                                     "max_extents,"
                                     "pct_increase,"
                                     "freelists,"
                                     "freelist_groups,"
                                     "pct_free,"
                                     "pct_used,"
                                     "ini_trans,"
                                     "max_trans,"
                                     "cache,"
                                     "<TEMPORARY>,"
                                     "<DURATION>,"
                                     "<IOT_TYPE>,"
                                     "<LOGGING>,"
                                     "<PARTITIONED>,"
                                     "<BUFFER_POOL>,"
                                     "<ROW_MOVEMENT>,"
                                     "<TAB_COMPRESSION>,"
                                     "<DEGREE>,"
                                     "<INSTANCES>,"
                                     "<TAB_COMPRESS_FOR>,"
                                     "<OBJECT_ID_TYPE>,"
                                     "<TABLE_TYPE_OWNER>,"
                                     "<TABLE_TYPE> "
                                     "FROM sys.<ALL_TABLES> "
                                     "WHERE owner = :owner AND table_name <EQUAL> :name "
                                     "<AND_IOT_NAME_IS_NULL>"
                                     "UNION ALL "
                                     "SELECT 2,"
                                     "owner,"
                                     "table_name,"
                                     "comments,"
                                     "NULL,"
                                     "To_Number(NULL),"
                                     "To_Number(NULL),"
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
                                     "NULL,"
                                     "NULL,"
                                     "NULL,"
                                     "NULL,"
                                     "NULL,"
                                     "NULL,"
                                     "NULL,"
                                     "NULL,"
                                     "NULL,"
                                     "NULL,"
                                     "NULL "
                                     "FROM sys.all_tab_comments "
                                     "WHERE owner = :owner AND table_name <EQUAL> :name "
                                     "AND table_type = 'TABLE' "
                                     "<AND_NOT_RECYCLEBIN>"
                                     "ORDER BY 1";

constexpr const char* csz_tab_comment_sttm =
    "SELECT comments FROM sys.all_tab_comments WHERE owner = :owner AND table_name = :name";

constexpr int cn_col_owner = 0;
constexpr int cn_col_table_name = 1;
constexpr int cn_col_column_id = 2;
constexpr int cn_col_column_name = 3;
constexpr int cn_col_data_type = 4;
constexpr int cn_col_data_precision = 5;
constexpr int cn_col_data_scale = 6;
constexpr int cn_col_data_length = 7;
constexpr int cn_char_length = 8;
constexpr int cn_col_nullable = 9;
constexpr int cn_col_data_default = 10;
constexpr int cn_col_comments = 11;
constexpr int cn_col_char_used = 12;
constexpr int cn_col_virtual_column = 13;
constexpr int cn_col_identity_column = 14;

constexpr const char* csz_col_sttm = "SELECT <RULE> "
                                     "v1.owner,"
                                     "v1.table_name,"
                                     "v1.column_id,"
                                     "v1.column_name,"
                                     "v1.data_type,"
                                     "v1.data_precision,"
                                     "v1.data_scale,"
                                     "v1.data_length,"
                                     "<V1_CHAR_LENGTH>,"
                                     "v1.nullable,"
                                     "v1.data_default,"
                                     "v2.comments,"
                                     "<V1_CHAR_USED>,"
                                     "<VIRTUAL_COLUMN>, "
                                     "<IDENTITY_COLUMN> "
                                     "FROM <ALL_TAB_COL_VIEW> v1, sys.all_col_comments v2, sys.all_tables v3 "
                                     "WHERE v1.owner = :owner AND v1.table_name <EQUAL> :name "
                                     "AND v1.owner = v2.owner AND v1.table_name = v2.table_name "
                                     "AND v1.owner = v3.owner AND v1.table_name = v3.table_name "
                                     "AND v1.column_name = v2.column_name";

constexpr const char* csz_col_texts_sttm = "SELECT v2.comments, v1.data_default "
                                           "FROM sys.all_tab_columns v1, sys.all_col_comments v2 "
                                           "WHERE v1.owner = v2.owner "
                                           "AND v1.table_name = v2.table_name "
                                           "AND v1.column_name = v2.column_name "
                                           "AND v1.owner = :owner "
                                           "AND v1.table_name = :name "
                                           "AND v1.column_name = :col_name";

constexpr int cn_clu_tab_col_name = 0;
constexpr int cn_clu_column_id = 1;

// The columns of a cluster of the current schema are read from the USER_ views, those of another schema from
// the DBA_ views.
constexpr const char* csz_clu_col_sttm = "SELECT <RULE> "
                                         "c.tab_column_name,"
                                         "t.column_id "
                                         "FROM sys.<SRC>_tab_columns t, sys.<SRC>_clu_columns c "
                                         "WHERE t.table_name = c.cluster_name "
                                         "AND t.column_name = c.clu_column_name "
                                         "AND c.cluster_name = :clu_name "
                                         "AND c.table_name = :tab_name "
                                         "<OWNER_EXPRS>";

constexpr std::array<VersionedColumn, 32> TableColumns{{
    {"<RULE>", OCI8::esvServer9X, "", "/*+RULE*/"},
    {"<TEMPORARY>", OCI8::esvServer73X, "temporary", "NULL"},
    {"<IOT_TYPE>", OCI8::esvServer73X, "iot_type", "NULL"},
    {"<LOGGING>", OCI8::esvServer73X, "logging", "'YES'"},
    {"<PARTITIONED>", OCI8::esvServer73X, "partitioned", "'NO'"},
    {"<BUFFER_POOL>", OCI8::esvServer73X, "buffer_pool", "'DEFAULT'"},
    {"<DEGREE>", OCI8::esvServer73X, "degree", "NULL"},
    {"<INSTANCES>", OCI8::esvServer73X, "instances", "NULL"},
    {"<AND_IOT_NAME_IS_NULL>", OCI8::esvServer73X, "AND iot_name IS NULL ", ""},
    {"<DURATION>", OCI8::esvServer80X, "duration", "NULL"},
    {"<COMPOSITE>", OCI8::esvServer80X, "composite", "NULL"},
    {"<SUBPARTITIONING_TYPE>", OCI8::esvServer80X, "subpartitioning_type", "NULL"},
    {"<DEF_SUBPARTITION_COUNT>", OCI8::esvServer80X, "def_subpartition_count", "NULL"},
    {"<SUBPARTITIONING_KEY_COUNT>", OCI8::esvServer80X, "subpartitioning_key_count", "NULL"},
    {"<OBJECT_ID_TYPE>", OCI8::esvServer80X, "object_id_type", "NULL"},
    {"<TABLE_TYPE_OWNER>", OCI8::esvServer80X, "table_type_owner", "NULL"},
    {"<TABLE_TYPE>", OCI8::esvServer80X, "table_type", "NULL"},
    {"<ALL_TABLES>", OCI8::esvServer80X, "all_all_tables", "all_tables"},
    {"<BLOCK_SIZE>", OCI8::esvServer81X, "block_size", "NULL"},
    {"<DEF_COMPRESSION>", OCI8::esvServer81X, "def_compression", "NULL"},
    {"<ROW_MOVEMENT>", OCI8::esvServer81X, "row_movement", "'DISABLED'"},
    {"<PART_COMPRESSION>", OCI8::esvServer81X, "compression", "'DISABLED'"},
    {"<V1_CHAR_USED>", OCI8::esvServer81X, "v1.char_used", "NULL"},
    // B#1407225, the tables of the recycle bin are listed in all_tab_comments, by their BIN$ name only.
    {"<AND_NOT_RECYCLEBIN>", OCI8::esvServer9X, "AND table_name NOT LIKE 'BIN$%' ", ""},
    {"<INTERVAL>", OCI8::esvServer10X, "interval", "NULL"},
    {"<DEF_COMPRESS_FOR>", OCI8::esvServer10X, "def_compress_for", "NULL"},
    {"<PART_COMPRESS_FOR>", OCI8::esvServer10X, "compress_for", "NULL"},
    {"<TAB_COMPRESS_FOR>", OCI8::esvServer10X, "compress_for", "NULL"},
    {"<VIRTUAL_COLUMN>", OCI8::esvServer10X, "virtual_column", "NULL"},
    {"<ALL_TAB_COL_VIEW>", OCI8::esvServer10X, "(SELECT * FROM sys.all_tab_cols WHERE hidden_column = 'NO')",
     "sys.all_tab_columns"},
    {"<INTERVAL_FILTER_112>", OCI8::esvServer11X, "AND Nvl(interval, 'NO') <> 'YES'", ""},
    {"<IDENTITY_COLUMN>", OCI8::esvServer112, "identity_column", "NULL"},
}};

constexpr const char* CompressionCookie = "sys.all_tables.compression";

bool ProbeTableCompression(DictionarySession& session)
{
    try {
        DictionaryQuery cur(session, "SELECT compression FROM sys.all_tables where 1=2", 1);
        cur.Execute();
        session.SetSessionCookie(CompressionCookie, "1");
        return true;
    } catch (const std::exception& error) {
        if (!session.ServerErrorCode(error)) {
            throw;
        }
        session.SetSessionCookie(CompressionCookie, "0");
        return false;
    }
}

// Some releases of Oracle 9i have no COMPRESSION column in all_tables: the first query of the session finds
// out, and the session keeps the answer.
bool IsTableCompressionSupported(DictionarySession& session)
{
    const OCI8::EServerVersion version = session.GetVersion();
    if (version != OCI8::esvServer9X) {
        return version > OCI8::esvServer9X;
    }
    std::string known;
    if (session.GetSessionCookie(CompressionCookie, known)) {
        return known == "1";
    }
    return ProbeTableCompression(session);
}

const char* CharLengthColumn(OCI8::EServerVersion version)
{
    if (version >= OCI8::esvServer9X) {
        return "v1.char_length";
    }
    return version > OCI8::esvServer73X ? "v1.char_col_decl_length" : "NULL";
}

std::string TableStatement(DictionarySession& session, const char* statement, bool useLike)
{
    const OCI8::EServerVersion version = session.GetVersion();
    const bool oracle81 = version == OCI8::esvServer81X;

    Text::Substitutor subst;
    subst.AddPair("<EQUAL>", useLike ? "like" : "=");
    AddVersionedColumns(subst, version, TableColumns);
    subst.AddPair("<V1_CHAR_LENGTH>", CharLengthColumn(version));
    subst.AddPair("<TAB_COMPRESSION>", IsTableCompressionSupported(session) ? "compression" : "NULL");
    subst.AddPair("<SUBPART_HIGH_VALUE_DUMMY>",
                  oracle81 ? ",(SELECT data_default high_value FROM all_tab_columns WHERE owner = 'SYS' AND "
                             "table_name = 'DUAL' AND column_name = 'DUMMY')"
                           : "");
    subst.AddPair("<OBJECT_TYPE_EQ_TABLE>",
                  oracle81 ? "Trim(object_type) = 'TABLE'" : "object_type = 'TABLE'");
    subst << statement;
    return subst.GetResultStr();
}

void PrepareTableCursor(DictionaryQuery& cur, const std::string& statement, const ObjectName& object,
                        bool useLike)
{
    cur.Prepare(TableStatement(cur.Session(), statement.c_str(), useLike));
    cur.Bind(":owner", std::string(object.owner));
    cur.Bind(":name", std::string(object.name));
}

// BASIC and OLTP are the values the DDL writer knows; another one (QUERY LOW, ARCHIVE HIGH...) is written as
// read, marked for the user to check.
void ReadCompressFor(const DictionaryQuery& cur, int col, Variable<std::string>& compressFor)
{
    if (cur.IsNull(col)) {
        return;
    }
    const std::string text = cur.ToString(col);
    if (text == "BASIC") {
        compressFor.Set(text);
    } else if (text == "OLTP") {
        compressFor.Set("FOR OLTP");
    } else {
        compressFor.Set(text + " /*NOT TESTED*/");
    }
}

////////////////////////////////////////////////////////////////////////////////
// Clusters
////////////////////////////////////////////////////////////////////////////////

std::string ClusterColumnStatement(OCI8::EServerVersion version, bool useDba)
{
    Text::Substitutor subst;
    subst.AddPair("<RULE>", version < OCI8::esvServer10X ? "/*+RULE*/" : "");
    subst.AddPair("<SRC>", useDba ? "dba" : "user");
    subst.AddPair("<OWNER_EXPRS>", useDba ? "AND t.owner = c.owner AND c.owner = :owner" : "");
    subst << csz_clu_col_sttm;
    return subst.GetResultStr();
}

void ReadClusterColumns(DictionarySession& session, Table& table, bool useDba)
{
    DictionaryQuery cur(session, ClusterColumnStatement(session.GetVersion(), useDba), ClusterColumnPrefetch);
    if (useDba) {
        cur.Bind(":owner", table.Owner());
    }
    cur.Bind(":clu_name", table.m_strClusterName);
    cur.Bind(":tab_name", table.Name());
    cur.Execute();
    while (cur.Fetch()) {
        table.m_clusterColumns[cur.ToInt(cn_clu_column_id) - 1] = cur.ToString(cn_clu_tab_col_name);
    }
}

void LoadClusterColumns(DictionarySession& session, Table& table, bool useDba)
{
    try {
        ReadClusterColumns(session, table, useDba);
    } catch (const std::exception& error) {
        // Without the grant on the DBA_ views (ORA-00942) the user is told how to load the table instead. Any
        // other error goes up unchanged.
        if (useDba && session.ServerErrorCode(error) == NoSuchTable) {
            throw std::runtime_error("DBA_TAB_COLUMNS or DBA_CLU_COLUMNS is not accessble! "
                                     "Can't capture claster table definition. "
                                     "Reconnect as schema owner and repeat");
        }
        throw;
    }
}

////////////////////////////////////////////////////////////////////////////////
// Tables
////////////////////////////////////////////////////////////////////////////////

constexpr StorageColumns HeapTableStorageColumns{
    cn_tbl_tablespace,  cn_tbl_initial_extent, cn_tbl_next_extent, cn_tbl_min_extents,
    cn_tbl_max_extents, cn_tbl_pct_increase,   cn_tbl_freelists,   cn_tbl_freelist_groups,
    cn_tbl_pct_free,    cn_tbl_pct_used,       cn_tbl_ini_trans,   cn_tbl_max_trans,
    cn_tbl_buffer_pool};

TemporaryTableDuration ToDuration(const std::string& text)
{
    if (text == "SYS$TRANSACTION") {
        return TemporaryTableDuration::Transaction;
    }
    if (text == "SYS$SESSION") {
        return TemporaryTableDuration::Session;
    }
    throw std::runtime_error("Table loading error:\nunknown temporary table duration!");
}

void ReadHeapTable(const DictionaryQuery& cur, Table& table, bool useDba)
{
    ReadStorage(cur, HeapTableStorageColumns, table);
    Loader::Read(cur, cn_tbl_compression, table.m_bCompression, "ENABLED");
    Loader::Read(cur, cn_tbl_row_movement, table.m_bRowMovement, "ENABLED");
    Loader::Read(cur, cn_tbl_degree, table.m_nDegree);
    Loader::Read(cur, cn_tbl_instances, table.m_nInstances);
    ReadCompressFor(cur, cn_tbl_compress_for, table.m_strCompressFor);

    table.m_strClusterName = cur.ToString(cn_tbl_cluster);
    if (!table.m_strClusterName.empty()) {
        LoadClusterColumns(cur.Session(), table, useDba);
    }
}

void ReadTableType(const DictionaryQuery& cur, Table& table, bool useDba)
{
    if (Loader::IsYes(cur.ToString(cn_tbl_temporary))) {
        table.m_TableType = TableType::Temporary;
        table.m_TemporaryTableDuration = ToDuration(cur.ToString(cn_tbl_duration));
        return;
    }
    if (cur.IsNull(cn_tbl_iot_type)) {
        table.m_TableType = TableType::Normal;
        ReadHeapTable(cur, table, useDba);
        return;
    }
    if (cur.ToString(cn_tbl_iot_type) != "IOT") {
        throw std::runtime_error("Table loading error:\nunknown table type!");
    }
    table.m_TableType = TableType::Iot;
}

void LoadTableBody(const DictionaryQuery& cur, Dictionary& dictionary, bool useDba)
{
    const std::string owner = cur.ToString(cn_tbl_owner);
    const std::string name = cur.ToString(cn_tbl_table_name);
    Table& table = dictionary.CreateTable(owner, name);
    table.SetOwner(owner);
    table.SetName(name);

    ReadTableType(cur, table, useDba);
    Loader::ReadYes(cur, cn_tbl_cache, table.m_bCache);
    Loader::ReadYes(cur, cn_tbl_logging, table.m_bLogging);
    if (Loader::IsYes(cur.ToString(cn_tbl_partitioned))) {
        LoadTablePartitioning(cur.Session(), table);
    }
}

std::string ReadLongTableComment(DictionarySession& session, const Table& table)
{
    DictionaryQuery cur(session, csz_tab_comment_sttm, 1, LongTextLimit);
    cur.Bind(":owner", table.Owner());
    cur.Bind(":name", table.Name());
    cur.Execute();
    if (!cur.Fetch() || !cur.IsGood(0)) {
        throw std::runtime_error("Table comments loading error:\nsize exceed 4K!");
    }
    return cur.ToString(0);
}

// The comments (record type 2) come after the tables (1).
void LoadTableComment(const DictionaryQuery& cur, Dictionary& dictionary)
{
    Table& table = dictionary.LookupTable(cur.ToString(cn_cmt_owner), cur.ToString(cn_cmt_table_name));
    table.m_strComments = cur.IsGood(cn_cmt_comments) ? cur.ToString(cn_cmt_comments)
                                                      : ReadLongTableComment(cur.Session(), table);
}

void LoadTableRows(DictionarySession& session, Dictionary& dictionary, const ObjectName& object, bool useLike,
                   bool useDba)
{
    DictionaryQuery cur(session, TablePrefetch, TableStringLimit);
    PrepareTableCursor(cur, csz_tab_sttm, object, useLike);
    cur.Execute();
    while (cur.Fetch()) {
        if (cur.ToInt(cn_rec_type) == TableRecord) {
            LoadTableBody(cur, dictionary, useDba);
        } else {
            LoadTableComment(cur, dictionary);
        }
    }
}

////////////////////////////////////////////////////////////////////////////////
// Columns
////////////////////////////////////////////////////////////////////////////////

CharLengthSemantics DefaultCharLengthSemantics(const DictionarySession& session)
{
    return session.GetNlsLengthSemantics() == "CHAR" ? CharLengthSemantics::Char : CharLengthSemantics::Byte;
}

std::shared_ptr<TabColumn> ReadColumn(const DictionaryQuery& cur, CharLengthSemantics defaultSemantics)
{
    auto column = std::make_shared<TabColumn>();
    column->m_strColumnName = cur.ToString(cn_col_column_name);
    column->m_strDataType = cur.ToString(cn_col_data_type);
    column->m_nDataPrecision = cur.ToInt(cn_col_data_precision, -1);
    column->m_nDataScale = cur.ToInt(cn_col_data_scale, -1);

    // The length of a character column in characters when the dictionary has it: in a multibyte character
    // set, the length in bytes is larger than the declared one.
    const int charLength = cur.ToInt(cn_char_length, 0);
    column->m_nDataLength = charLength != 0 ? charLength : cur.ToInt(cn_col_data_length);
    column->m_defCharLengthSemantics = defaultSemantics;
    if (cur.ToString(cn_col_char_used) == "C") {
        column->m_charLengthSemantics = CharLengthSemantics::Char;
    }

    column->m_bNullable = Loader::IsYes(cur.ToString(cn_col_nullable));
    column->m_bVirtual =
        column->m_strDataType != "XMLTYPE" && Loader::IsYes(cur.ToString(cn_col_virtual_column));
    column->m_bIdentity = Loader::IsYes(cur.ToString(cn_col_identity_column));
    return column;
}

void ReadLongColumnTexts(DictionarySession& session, const ObjectName& table, TabColumn& column)
{
    DictionaryQuery cur(session, csz_col_texts_sttm, 1, LongTextLimit);
    cur.Bind(":owner", std::string(table.owner));
    cur.Bind(":name", std::string(table.name));
    cur.Bind(":col_name", column.m_strColumnName);
    cur.Execute();
    if (!cur.Fetch() || !cur.IsGood(0)) {
        throw std::runtime_error("Column comments loading error:\nsize exceed 4K!");
    }
    if (!cur.IsGood(1)) {
        throw std::runtime_error("Column default data value loading error:\nsize exceed 4K!");
    }
    column.m_strComments = cur.ToString(0);
    column.m_strDataDefault = cur.ToString(1);
}

// Returns true for an identity column.
bool LoadTableColumn(const DictionaryQuery& cur, Dictionary& dictionary, CharLengthSemantics defaultSemantics)
{
    const std::string owner = cur.ToString(cn_col_owner);
    const std::string tableName = cur.ToString(cn_col_table_name);
    const std::shared_ptr<TabColumn> column = ReadColumn(cur, defaultSemantics);
    if (cur.IsGood(cn_col_comments) && cur.IsGood(cn_col_data_default)) {
        column->m_strComments = cur.ToString(cn_col_comments);
        column->m_strDataDefault = cur.ToString(cn_col_data_default);
    } else {
        ReadLongColumnTexts(cur.Session(), ObjectName{owner, tableName}, *column);
    }
    Text::trim_symmetric(column->m_strDataDefault);

    Table& table = dictionary.LookupTable(owner, tableName);
    table.m_Columns[cur.ToInt(cn_col_column_id) - 1] = column;
    return column->m_bIdentity;
}

// Returns true when a table has an identity column.
bool LoadTableColumns(DictionarySession& session, Dictionary& dictionary, const ObjectName& object,
                      bool useLike)
{
    const CharLengthSemantics defaultSemantics = DefaultCharLengthSemantics(session);
    DictionaryQuery cur(session, TablePrefetch, TableStringLimit);
    PrepareTableCursor(cur, csz_col_sttm, object, useLike);
    cur.Execute();
    bool identity = false;
    while (cur.Fetch()) {
        identity = LoadTableColumn(cur, dictionary, defaultSemantics) || identity;
    }
    return identity;
}

////////////////////////////////////////////////////////////////////////////////
// Partitioning
////////////////////////////////////////////////////////////////////////////////

constexpr int cn_part_col_name = 0;
constexpr int cn_part_col_type = 1;

constexpr const char* csz_part_col_sttm = "SELECT column_name, 'P' key_type, column_position "
                                          "FROM sys.all_part_key_columns "
                                          "WHERE <OBJECT_TYPE_EQ_TABLE>"
                                          "AND owner = :owner "
                                          "AND name = :name ";

constexpr const char* csz_part_col_order_by_sttm = "ORDER BY column_position";

constexpr const char* csz_subpart_col_sttm = "UNION ALL SELECT column_name, 'S' key_type, column_position "
                                             "FROM sys.all_subpart_key_columns "
                                             "WHERE <OBJECT_TYPE_EQ_TABLE>"
                                             "AND owner = :owner "
                                             "AND name = :name "
                                             "ORDER BY key_type, column_position";

constexpr int cn_part_info_type = 0;
constexpr int cn_part_info_subpart_type = 1;
constexpr int cn_part_info_def_tablespace_name = 5;
constexpr int cn_part_info_def_pct_free = 6;
constexpr int cn_part_info_def_pct_used = 7;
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
constexpr int cn_part_info_def_compression = 18;
constexpr int cn_part_info_def_buffer_pool = 19;
constexpr int cn_part_info_block_size = 20;
constexpr int cn_part_info_interval = 21;
constexpr int cn_part_info_def_compress_for = 22;

constexpr const char* csz_part_info_sttm = "SELECT "
                                           "v1.partitioning_type, "
                                           "<SUBPARTITIONING_TYPE>,"
                                           "<DEF_SUBPARTITION_COUNT>,"
                                           "v1.partitioning_key_count,"
                                           "<SUBPARTITIONING_KEY_COUNT>,"
                                           "v1.def_tablespace_name,"
                                           "v1.def_pct_free,"
                                           "v1.def_pct_used,"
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
                                           "<DEF_COMPRESSION>,"
                                           "v1.def_buffer_pool,"
                                           "<BLOCK_SIZE>,"
                                           "<INTERVAL>,"
                                           "<DEF_COMPRESS_FOR> "
                                           "FROM sys.all_part_tables v1, sys.user_tablespaces v2 "
                                           "WHERE v1.owner = :owner "
                                           "AND v1.table_name = :name "
                                           "AND v1.def_tablespace_name = v2.tablespace_name(+)";

constexpr PartitionDefaultColumns TablePartitionDefaults{
    cn_part_info_def_initial_extent,  cn_part_info_def_next_extent,  cn_part_info_def_min_extents,
    cn_part_info_def_max_extents,     cn_part_info_def_pct_increase, cn_part_info_def_freelists,
    cn_part_info_def_freelist_groups, cn_part_info_def_logging,      cn_part_info_def_buffer_pool,
    cn_part_info_block_size};

constexpr int cn_part_partition_name = 0;
constexpr int cn_part_subpartition_name = 2;
constexpr int cn_part_high_value = 4;
constexpr int cn_part_tablespace_name = 6;
constexpr int cn_part_pct_free = 7;
constexpr int cn_part_pct_used = 8;
constexpr int cn_part_ini_trans = 9;
constexpr int cn_part_max_trans = 10;
constexpr int cn_part_initial_extent = 11;
constexpr int cn_part_next_extent = 12;
constexpr int cn_part_min_extent = 13;
constexpr int cn_part_max_extent = 14;
constexpr int cn_part_pct_increase = 15;
constexpr int cn_part_freelists = 16;
constexpr int cn_part_freelist_groups = 17;
constexpr int cn_part_logging = 18;
constexpr int cn_part_compression = 19;
constexpr int cn_part_compress_for = 20;
constexpr int cn_part_buffer_pool = 21;
constexpr int cn_part_record_type = 22;
constexpr int cn_part_block_size = 23;

constexpr StorageColumns PartitionStorageColumns{
    cn_part_tablespace_name, cn_part_initial_extent, cn_part_next_extent, cn_part_min_extent,
    cn_part_max_extent,      cn_part_pct_increase,   cn_part_freelists,   cn_part_freelist_groups,
    cn_part_pct_free,        cn_part_pct_used,       cn_part_ini_trans,   cn_part_max_trans,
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
                                      "<PART_COMPRESSION>,"
                                      "<PART_COMPRESS_FOR>,"
                                      "buffer_pool,"
                                      "'P' record_type,"
                                      "<BLOCK_SIZE> "
                                      "FROM sys.all_tab_partitions, "
                                      "(SELECT tablespace_name tbs_tablespace_name, <BLOCK_SIZE> FROM "
                                      "sys.user_tablespaces) "
                                      "WHERE table_owner = :owner "
                                      "AND table_name = :name "
                                      "AND tablespace_name = tbs_tablespace_name(+) "
                                      "<INTERVAL_FILTER_112> ";

constexpr const char* csz_part_order_by_sttm = "ORDER BY partition_position";

constexpr const char* csz_subpart_sttm = "UNION ALL SELECT <RULE>"
                                         "partition_name,"
                                         "To_Number(NULL) partition_position,"
                                         "subpartition_name,"
                                         "subpartition_position,"
                                         "high_value,"
                                         "NULL,"
                                         "tablespace_name,"
                                         "To_Number(NULL) pct_free,"
                                         "To_Number(NULL) pct_used,"
                                         "To_Number(NULL) ini_trans,"
                                         "To_Number(NULL) max_trans,"
                                         "To_Number(NULL) initial_extent,"
                                         "To_Number(NULL) next_extent,"
                                         "To_Number(NULL) min_extent,"
                                         "To_Number(NULL) max_extent,"
                                         "To_Number(NULL) pct_increase,"
                                         "To_Number(NULL) freelists,"
                                         "To_Number(NULL) freelist_groups,"
                                         "NULL logging,"
                                         "NULL,"
                                         "NULL,"
                                         "NULL buffer_pool,"
                                         "'S' record_type,"
                                         "NULL block_size "
                                         "FROM sys.all_tab_subpartitions <SUBPART_HIGH_VALUE_DUMMY> "
                                         "WHERE table_owner = :owner "
                                         "AND table_name = :name "
                                         "<INTERVAL_FILTER_112> ";

constexpr const char* csz_subpart_templ_sttm = "UNION ALL SELECT <RULE>"
                                               "NULL partition_name,"
                                               "NULL partition_position,"
                                               "subpartition_name,"
                                               "subpartition_position,"
                                               "high_bound high_value,"
                                               "NULL,"
                                               "tablespace_name,"
                                               "NULL,"
                                               "NULL,"
                                               "NULL,"
                                               "NULL,"
                                               "NULL,"
                                               "NULL,"
                                               "NULL,"
                                               "NULL,"
                                               "NULL,"
                                               "NULL,"
                                               "NULL,"
                                               "NULL,"
                                               "NULL,"
                                               "NULL,"
                                               "NULL,"
                                               "'T' record_type,"
                                               "NULL block_size "
                                               "FROM sys.all_subpartition_templates "
                                               "WHERE user_name = :owner "
                                               "AND table_name = :name ";

constexpr const char* csz_part_with_sub_order_by_sttm =
    "ORDER BY record_type, partition_position, subpartition_position";

ObjectName NameOf(const Table& table)
{
    return ObjectName{table.Owner(), table.Name()};
}

// 'NONE', 'YES', 'NO', 'UNKNOWN'; 'NONE', 'ENABLED', 'DISABLED', 'UNKNOWN' for 10g and 11g.
void ReadPartitionCompressionDefaults(const DictionaryQuery& cur, Table& table)
{
    const std::string compression = cur.ToString(cn_part_info_def_compression);
    if (Loader::IsYes(compression) || compression == "ENABLED") {
        table.m_bCompression.Set(true);
    }
    ReadCompressFor(cur, cn_part_info_def_compress_for, table.m_strCompressFor);
}

void LoadPartitioningInfo(DictionarySession& session, Table& table)
{
    DictionaryQuery cur(session);
    PrepareTableCursor(cur, csz_part_info_sttm, NameOf(table), false);
    cur.Execute();
    if (!cur.Fetch()) {
        return;
    }
    table.m_PartitioningType = ToPartitioningType(cur.ToString(cn_part_info_type));
    table.m_subpartitioningType = ToPartitioningType(cur.ToString(cn_part_info_subpart_type));

    Loader::Read(cur, cn_part_info_def_tablespace_name, table.m_strTablespaceName);
    Loader::Read(cur, cn_part_info_def_pct_free, table.m_nPctFree);
    Loader::Read(cur, cn_part_info_def_pct_used, table.m_nPctUsed);
    Loader::Read(cur, cn_part_info_def_ini_trans, table.m_nIniTrans);
    Loader::Read(cur, cn_part_info_def_max_trans, table.m_nMaxTrans);
    ReadPartitionDefaults(cur, TablePartitionDefaults, table);
    ReadPartitionCompressionDefaults(cur, table);

    if (!cur.IsNull(cn_part_info_interval)) {
        table.m_interval = cur.ToString(cn_part_info_interval);
    }
}

bool IsSubpartitioned(const Table& table)
{
    return table.m_subpartitioningType != PartitioningType::None;
}

// The partitioning key columns (key type P) come first, the subpartitioning ones (S) then.
void LoadPartitionKeyColumns(DictionarySession& session, Table& table)
{
    std::string statement = csz_part_col_sttm;
    statement += IsSubpartitioned(table) ? csz_subpart_col_sttm : csz_part_col_order_by_sttm;
    DictionaryQuery cur(session);
    PrepareTableCursor(cur, statement, NameOf(table), false);
    cur.Execute();
    while (cur.Fetch()) {
        auto& columns =
            cur.ToString(cn_part_col_type) == "P" ? table.m_PartKeyColumns : table.m_subpartKeyColumns;
        columns.push_back(cur.ToString(cn_part_col_name));
    }
}

std::string PartitionStatement(OCI8::EServerVersion version, bool subpartitioned)
{
    std::string statement = csz_part_sttm;
    if (!subpartitioned) {
        return statement + csz_part_order_by_sttm;
    }
    statement += csz_subpart_sttm;
    if (version > OCI8::esvServer81X) {
        statement += csz_subpart_templ_sttm;
    }
    return statement + csz_part_with_sub_order_by_sttm;
}

Table::PartitionPtr ReadPartition(const DictionaryQuery& cur)
{
    auto partition = std::make_shared<Partition>();
    partition->m_strHighValue = cur.ToString(cn_part_high_value);
    ReadStorage(cur, PartitionStorageColumns, *partition);
    ReadPartitionLogging(cur, cn_part_logging, partition->m_bLogging);
    Loader::Read(cur, cn_part_compression, partition->m_bCompression, "ENABLED");
    ReadCompressFor(cur, cn_part_compress_for, partition->m_strCompressFor);
    return partition;
}

void ScaleToBlockSize(Variable<int>& extent, int blockSize)
{
    if (!extent.IsNull()) {
        extent.Set(extent.GetValue() * blockSize);
    }
}

// The extents of a partition that has subpartitions are counted in blocks of its tablespace; without the
// block size, they are left out.
void ReadCompositePartitionExtents(const DictionaryQuery& cur, Partition& partition)
{
    if (cur.IsNull(cn_part_block_size)) {
        partition.m_nInitialExtent.SetNull();
        partition.m_nNextExtent.SetNull();
        return;
    }
    const int blockSize = cur.ToInt(cn_part_block_size);
    ScaleToBlockSize(partition.m_nInitialExtent, blockSize);
    ScaleToBlockSize(partition.m_nNextExtent, blockSize);
}

// The subpartitions come grouped by partition, after all the partitions.
void AttachSubpartition(const Table& table, Table::PartitionPtr& parent, const std::string& partitionName,
                        const Table::PartitionPtr& subpartition)
{
    if (!parent || parent->m_strName != partitionName) {
        parent = FindPartition(table.m_Partitions, partitionName);
    }
    if (parent) {
        parent->m_subpartitions.push_back(subpartition);
        return;
    }
    // The query leaves out the partitions an interval created (11.2 and later): under an interval, a
    // subpartition may miss its parent.
    if (table.m_interval.empty()) {
        throw std::runtime_error("Table subpartition loading error:\nParent partition not found!");
    }
}

// The partitions (record type P) come first, the subpartitions (S) then, and the subpartition template (T)
// last.
void LoadPartitions(DictionarySession& session, Table& table)
{
    const bool subpartitioned = IsSubpartitioned(table);
    DictionaryQuery cur(session);
    PrepareTableCursor(cur, PartitionStatement(session.GetVersion(), subpartitioned), NameOf(table), false);

    Table::PartitionPtr parent;
    cur.Execute();
    while (cur.Fetch()) {
        const std::string recordType = cur.ToString(cn_part_record_type);
        const Table::PartitionPtr partition = ReadPartition(cur);
        if (recordType == "P") {
            partition->m_strName = cur.ToString(cn_part_partition_name);
            if (subpartitioned) {
                ReadCompositePartitionExtents(cur, *partition);
            }
            table.m_Partitions.push_back(partition);
        } else if (recordType == "S") {
            partition->m_strName = cur.ToString(cn_part_subpartition_name);
            AttachSubpartition(table, parent, cur.ToString(cn_part_partition_name), partition);
        } else if (recordType == "T") {
            partition->m_strName = cur.ToString(cn_part_subpartition_name);
            table.m_subpartTemplates.push_back(partition);
        }
    }
}

} // namespace

void LoadTablePartitioning(DictionarySession& session, Table& table)
{
    table.m_PartitioningType = PartitioningType::None;
    table.m_subpartitioningType = PartitioningType::None;
    LoadPartitioningInfo(session, table);
    LoadPartitionKeyColumns(session, table);
    LoadPartitions(session, table);
}

void Loader::LoadTables(const ObjectName& object, bool useLike)
{
    LoadTableRows(*m_session, *m_dictionary, object, useLike, m_strCurSchema != object.owner);
    const bool hasIdentity = LoadTableColumns(*m_session, *m_dictionary, object, useLike);

    loadIndexes(object, true /*byTable*/, false /*isCluster*/, useLike);
    loadConstraints(object, true /*byTable*/, useLike);
    if (hasIdentity) {
        loadSequences(object, true /*byTable*/, useLike);
    }
}

} // namespace OraMetaDict
