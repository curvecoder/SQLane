// Loader::LoadTables: the queries it sends to the data dictionary for the server release, and the tables,
// columns and partitions it builds from the rows. Characterization tests of the original loader, written when
// it went strict (lot 5 of A.1, 2026-12-06).
#include "FakeDictionarySession.h"
#include "MetaDictionary/Loader.h"
#include "MetaDictionary/MetaColumn.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/MetaTable.h"
#include "OCI8/ServerVersion.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using OraMetaDict::CharLengthSemantics;
using OraMetaDict::Dictionary;
using OraMetaDict::Loader;
using OraMetaDict::PartitioningType;
using OraMetaDict::Table;
using OraMetaDict::TableType;
using OraMetaDict::TemporaryTableDuration;

namespace {

bool Contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

std::size_t CountQueries(const FakeDictionarySession& session, const std::string& part)
{
    std::size_t count = 0;
    for (const FakeQuery& query : session.Queries()) {
        count += Contains(query.sql, part) ? 1U : 0U;
    }
    return count;
}

// The SQL of the first query that contains the part, or an empty text.
std::string QueryWith(const FakeDictionarySession& session, const std::string& part)
{
    for (const FakeQuery& query : session.Queries()) {
        if (Contains(query.sql, part)) {
            return query.sql;
        }
    }
    return {};
}

constexpr const char* Tables = "FROM sys.all_all_tables";
constexpr const char* Columns = "sys.all_tab_cols";
constexpr const char* PartitionInfo = "FROM sys.all_part_tables";
constexpr const char* PartitionKeys = "FROM sys.all_part_key_columns";
constexpr const char* Partitions = "FROM sys.all_tab_partitions,";

// The columns of a row of ALL_ALL_TABLES (record type 1) that the tests change.
constexpr std::size_t TableCluster = 4;
constexpr std::size_t TableCache = 16;
constexpr std::size_t TableTemporary = 17;
constexpr std::size_t TableDuration = 18;
constexpr std::size_t TableIotType = 19;
constexpr std::size_t TablePartitioned = 21;
constexpr std::size_t TableRowMovement = 23;
constexpr std::size_t TableCompression = 24;
constexpr std::size_t TableCompressFor = 27;

// A heap table of SCOTT: record type, owner, name, tablespace, cluster, initial and next extents, min and max
// extents, pct increase, freelists and freelist groups, pct free and used, ini and max trans, cache,
// temporary, duration, IOT type, logging, partitioned, buffer pool, row movement, compression, degree,
// instances, compress for, object type columns.
FakeRow TableRow(const char* name)
{
    return {"1",          "SCOTT", name, "USERS", {},    "65536", "131072",  "1",
            "2147483645", {},      "1",  "1",     "10",  "40",    "2",       "255",
            "N",          "N",     {},   {},      "YES", "NO",    "DEFAULT", "DISABLED",
            "DISABLED",   "1",     "1",  {},      {},    {},      {}};
}

// A row of ALL_TAB_COMMENTS (record type 2) in the same query.
FakeRow CommentRow(const char* table, const std::string& comment)
{
    FakeRow row(31);
    row.at(0) = "2";
    row.at(1) = "SCOTT";
    row.at(2) = table;
    row.at(3) = comment;
    return row;
}

// The columns of a row of ALL_TAB_COLS that the tests change.
constexpr std::size_t ColumnPrecision = 5;
constexpr std::size_t ColumnScale = 6;
constexpr std::size_t ColumnLength = 7;
constexpr std::size_t ColumnCharLength = 8;
constexpr std::size_t ColumnNullable = 9;
constexpr std::size_t ColumnDefault = 10;
constexpr std::size_t ColumnComments = 11;
constexpr std::size_t ColumnCharUsed = 12;
constexpr std::size_t ColumnVirtual = 13;
constexpr std::size_t ColumnIdentity = 14;

// A column of SCOTT.EMP: owner, table, column id and name, type, precision, scale, length, length in
// characters, nullable, default, comments, char used, virtual, identity.
FakeRow ColumnRow(const char* id, const char* name, const char* type)
{
    return {"SCOTT", "EMP", id, name, type, {}, {}, "22", {}, "Y", {}, {}, {}, "NO", "NO"};
}

// A row of ALL_PART_TABLES: partitioning and subpartitioning types, counts, defaults of the partitions, block
// size, interval, compress for.
FakeRow PartitionInfoRow(const char* type, const char* subpartitionType, FakeValue interval)
{
    return {type,   subpartitionType,    "0",    "1",       "0", "DATA", "20", "50", "3",       "200",
            "16",   "DEFAULT",           "2",    "DEFAULT", "5", "0",    "3",  "NO", "ENABLED", "KEEP",
            "8192", std::move(interval), "BASIC"};
}

// A row of ALL_TAB_PARTITIONS (P), ALL_TAB_SUBPARTITIONS (S) or ALL_SUBPARTITION_TEMPLATES (T): extents of 8
// and 16, in blocks for a partition that has subpartitions.
FakeRow PartitionRow(const char* recordType, FakeValue partition, FakeValue subpartition, FakeValue blockSize)
{
    return {std::move(partition),
            "1",
            std::move(subpartition),
            {},
            "MAXVALUE",
            "NO",
            "USERS",
            "10",
            "40",
            "1",
            "255",
            "8",
            "16",
            "1",
            "2147483645",
            "0",
            "1",
            "1",
            "NO",
            "ENABLED",
            "OLTP",
            "DEFAULT",
            recordType,
            std::move(blockSize)};
}

FakeRow UserRow(const char* name, bool isCurrentSchema)
{
    return {"1", name, "USERS", isCurrentSchema ? "1" : "0", {}, {}, {}, {}, {}, {}};
}

const Table& LoadEmp(FakeDictionarySession& session, Dictionary& dictionary)
{
    Loader loader(session, dictionary);
    loader.LoadTables({"SCOTT", "EMP"}, false);
    return dictionary.LookupTable("SCOTT", "EMP");
}

FakeRow TableRowWith(std::size_t column, FakeValue value)
{
    FakeRow row = TableRow("EMP");
    row.at(column) = std::move(value);
    return row;
}

FakeRow PartitionedTableRow()
{
    return TableRowWith(TablePartitioned, "YES");
}

} // namespace

TEST_CASE("LoadTables_WhenHeapTable_ReadsItsStorageAndFlags")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    FakeRow row = TableRow("EMP");
    row.at(TableRowMovement) = "ENABLED";
    row.at(TableCompression) = "ENABLED";
    row.at(TableCompressFor) = "OLTP";
    row.at(TableCache) = "Y";
    session.AddRows(Tables, {row});
    Dictionary dictionary;

    const Table& table = LoadEmp(session, dictionary);

    CHECK(table.m_TableType == TableType::Normal);
    CHECK(table.m_strTablespaceName.GetValue() == "USERS");
    CHECK(table.m_nInitialExtent.GetValue() == 65536);
    CHECK(table.m_nPctIncrease.IsNull());
    CHECK(table.m_nPctUsed.GetValue() == 40);
    CHECK(table.m_nMaxTrans.GetValue() == 255);
    CHECK(table.m_strBufferPool.GetValue() == "DEFAULT");
    CHECK(table.m_bRowMovement.GetValue());
    CHECK(table.m_bCompression.GetValue());
    CHECK(table.m_strCompressFor.GetValue() == "FOR OLTP");
    CHECK(table.m_bCache.GetValue());
    CHECK(table.m_bLogging.GetValue());
    CHECK(table.m_nDegree.GetValue() == 1);
    CHECK(table.m_PartitioningType == PartitioningType::None);
    CHECK(session.Queries().at(0).binds.at(":name") == "EMP");
}

TEST_CASE("LoadTables_WhenUseLike_MatchesTheTablesAndTheirColumnsWithLike")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadTables({"SCOTT", "E%"}, true);

    CHECK(Contains(QueryWith(session, Tables), "table_name like :name"));
    CHECK(Contains(QueryWith(session, Columns), "v1.table_name like :name"));
}

TEST_CASE("LoadTables_WhenCompressForIsNotBasicNorOltp_MarksItNotTested")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(Tables, {TableRowWith(TableCompressFor, "QUERY HIGH")});
    Dictionary dictionary;

    const Table& table = LoadEmp(session, dictionary);

    CHECK(table.m_strCompressFor.GetValue() == "QUERY HIGH /*NOT TESTED*/");
}

TEST_CASE("LoadTables_WhenTemporaryTable_ReadsItsDurationAndNoStorage")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    FakeRow row = TableRowWith(TableTemporary, "Y");
    row.at(TableDuration) = "SYS$SESSION";
    session.AddRows(Tables, {row});
    Dictionary dictionary;

    const Table& table = LoadEmp(session, dictionary);

    CHECK(table.m_TableType == TableType::Temporary);
    CHECK(table.m_TemporaryTableDuration == TemporaryTableDuration::Session);
    CHECK(table.m_strTablespaceName.IsNull());
}

TEST_CASE("LoadTables_WhenTemporaryDurationIsUnknown_Throws")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    FakeRow row = TableRowWith(TableTemporary, "Y");
    row.at(TableDuration) = "SYS$STATEMENT";
    session.AddRows(Tables, {row});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_WITH_AS(loader.LoadTables({"SCOTT", "EMP"}, false),
                         "Table loading error:\nunknown temporary table duration!", std::runtime_error);
}

TEST_CASE("LoadTables_WhenIndexOrganized_ReadsNoStorage")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(Tables, {TableRowWith(TableIotType, "IOT")});
    Dictionary dictionary;

    const Table& table = LoadEmp(session, dictionary);

    CHECK(table.m_TableType == TableType::Iot);
    CHECK(table.m_strTablespaceName.IsNull());
    CHECK(table.m_bLogging.GetValue());
}

TEST_CASE("LoadTables_WhenIotTypeIsUnknown_Throws")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(Tables, {TableRowWith(TableIotType, "IOT_MAPPING")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_WITH_AS(loader.LoadTables({"SCOTT", "EMP"}, false),
                         "Table loading error:\nunknown table type!", std::runtime_error);
}

TEST_CASE("LoadTables_WhenCommentFitsTheBuffer_ReadsItFromTheTableQuery")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(Tables, {TableRow("EMP"), CommentRow("EMP", "Employees")});
    Dictionary dictionary;

    const Table& table = LoadEmp(session, dictionary);

    CHECK(table.m_strComments == "Employees");
    CHECK(CountQueries(session, "SELECT comments FROM") == 0);
}

TEST_CASE("LoadTables_WhenCommentExceedsTheBuffer_ReadsItAlone")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    const std::string comment(300, 'c');
    session.AddRows("SELECT comments FROM", {{comment}});
    session.AddRows(Tables, {TableRow("EMP"), CommentRow("EMP", comment)});
    Dictionary dictionary;

    const Table& table = LoadEmp(session, dictionary);

    CHECK(table.m_strComments == comment);
}

TEST_CASE("LoadTables_WhenTheCommentReadAloneIsGone_Throws")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(Tables, {TableRow("EMP"), CommentRow("EMP", std::string(300, 'c'))});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_WITH_AS(loader.LoadTables({"SCOTT", "EMP"}, false),
                         "Table comments loading error:\nsize exceed 4K!", std::runtime_error);
}

TEST_CASE("LoadTables_WhenColumns_ReadsTheirTypesLengthsAndTexts")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.SetNlsLengthSemantics("CHAR");
    FakeRow name = ColumnRow("1", "ENAME", "VARCHAR2");
    name.at(ColumnLength) = "40";
    name.at(ColumnCharLength) = "10";
    name.at(ColumnCharUsed) = "C";
    name.at(ColumnNullable) = "N";
    name.at(ColumnDefault) = "  'X'\n";
    name.at(ColumnComments) = "Name";
    FakeRow salary = ColumnRow("2", "SAL", "NUMBER");
    salary.at(ColumnPrecision) = "7";
    salary.at(ColumnScale) = "2";
    salary.at(ColumnCharLength) = "0";
    session.AddRows(Columns, {name, salary});
    session.AddRows(Tables, {TableRow("EMP")});
    Dictionary dictionary;

    const Table& table = LoadEmp(session, dictionary);

    REQUIRE(table.m_Columns.size() == 2);
    const auto& ename = *table.m_Columns.at(0);
    CHECK(ename.m_strColumnName == "ENAME");
    CHECK(ename.m_nDataLength == 10);
    CHECK(ename.m_nDataPrecision == -1);
    CHECK(ename.m_charLengthSemantics == CharLengthSemantics::Char);
    CHECK(ename.m_defCharLengthSemantics == CharLengthSemantics::Char);
    CHECK_FALSE(ename.m_bNullable);
    CHECK(ename.m_strDataDefault == "'X'");
    CHECK(ename.m_strComments == "Name");
    const auto& sal = *table.m_Columns.at(1);
    CHECK(sal.m_nDataLength == 22);
    CHECK(sal.m_nDataPrecision == 7);
    CHECK(sal.m_nDataScale == 2);
    CHECK(sal.m_charLengthSemantics == CharLengthSemantics::Byte);
    CHECK(sal.m_bNullable);
}

TEST_CASE("LoadTables_WhenXmlTypeColumnIsListedVirtual_KeepsItStored")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    FakeRow document = ColumnRow("1", "DOC", "XMLTYPE");
    document.at(ColumnVirtual) = "YES";
    FakeRow total = ColumnRow("2", "TOTAL", "NUMBER");
    total.at(ColumnVirtual) = "YES";
    session.AddRows(Columns, {document, total});
    session.AddRows(Tables, {TableRow("EMP")});
    Dictionary dictionary;

    const Table& table = LoadEmp(session, dictionary);

    CHECK_FALSE(table.m_Columns.at(0)->m_bVirtual);
    CHECK(table.m_Columns.at(1)->m_bVirtual);
}

TEST_CASE("LoadTables_WhenColumnTextsExceedTheBuffer_ReadsThemAlone")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    const std::string comment(300, 'c');
    FakeRow name = ColumnRow("1", "ENAME", "VARCHAR2");
    name.at(ColumnComments) = comment;
    session.AddRows("FROM sys.all_tab_columns v1", {{comment, " 0 "}});
    session.AddRows(Columns, {name});
    session.AddRows(Tables, {TableRow("EMP")});
    Dictionary dictionary;

    const Table& table = LoadEmp(session, dictionary);

    CHECK(table.m_Columns.at(0)->m_strComments == comment);
    CHECK(table.m_Columns.at(0)->m_strDataDefault == "0");
    const FakeQuery& reread = session.Queries().at(2);
    CHECK(reread.binds.at(":col_name") == "ENAME");
    CHECK(reread.binds.at(":name") == "EMP");
}

TEST_CASE("LoadTables_WhenTheColumnTextsReadAloneAreGone_Throws")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    FakeRow name = ColumnRow("1", "ENAME", "VARCHAR2");
    name.at(ColumnComments) = std::string(300, 'c');
    session.AddRows(Columns, {name});
    session.AddRows(Tables, {TableRow("EMP")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_WITH_AS(loader.LoadTables({"SCOTT", "EMP"}, false),
                         "Column comments loading error:\nsize exceed 4K!", std::runtime_error);
}

TEST_CASE("LoadTables_WhenColumnDefaultExceeds4K_Throws")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    FakeRow name = ColumnRow("1", "ENAME", "VARCHAR2");
    name.at(ColumnDefault) = std::string(300, 'd');
    session.AddRows("FROM sys.all_tab_columns v1", {{"c", std::string(5000, 'd')}});
    session.AddRows(Columns, {name});
    session.AddRows(Tables, {TableRow("EMP")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_WITH_AS(loader.LoadTables({"SCOTT", "EMP"}, false),
                         "Column default data value loading error:\nsize exceed 4K!", std::runtime_error);
}

TEST_CASE("LoadTables_WhenIdentityColumn_LoadsTheSequencesOfTheTable")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    FakeRow id = ColumnRow("1", "ID", "NUMBER");
    id.at(ColumnIdentity) = "YES";
    session.AddRows(Columns, {id});
    session.AddRows(Tables, {TableRow("EMP")});
    Dictionary dictionary;

    const Table& table = LoadEmp(session, dictionary);

    CHECK(table.m_Columns.at(0)->m_bIdentity);
    CHECK(CountQueries(session, "sys.all_tab_identity_cols") == 1);
}

TEST_CASE("LoadTables_WhenNoIdentityColumn_LoadsNoSequence")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(Columns, {ColumnRow("1", "ID", "NUMBER")});
    session.AddRows(Tables, {TableRow("EMP")});
    Dictionary dictionary;

    LoadEmp(session, dictionary);

    CHECK(CountQueries(session, "sys.all_tab_identity_cols") == 0);
}

TEST_CASE("LoadTables_WhenServerIsOracle7_QueriesWithoutTheLaterColumns")
{
    FakeDictionarySession session(OCI8::esvServer7X);
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadTables({"SCOTT", "EMP"}, false);

    const std::string tables = session.Queries().at(0).sql;
    CHECK(Contains(tables, "SELECT /*+RULE*/ 1,"));
    CHECK(Contains(
        tables, "cache,NULL,NULL,NULL,'YES','NO','DEFAULT','DISABLED',NULL,NULL,NULL,NULL,NULL,NULL,NULL "));
    CHECK(Contains(tables, "FROM sys.all_tables WHERE owner = :owner AND table_name = :name UNION ALL"));
    CHECK_FALSE(Contains(tables, "BIN$"));
    const std::string columns = session.Queries().at(1).sql;
    CHECK(Contains(columns, "v1.data_length,NULL,v1.nullable"));
    CHECK(Contains(columns, "FROM sys.all_tab_columns v1"));
}

TEST_CASE("LoadTables_WhenServerIs8i_ReadsTheDeclaredCharLength")
{
    FakeDictionarySession session(OCI8::esvServer81X);
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadTables({"SCOTT", "EMP"}, false);

    CHECK(Contains(session.Queries().at(0).sql, "FROM sys.all_all_tables"));
    const std::string columns = session.Queries().at(1).sql;
    CHECK(Contains(columns, "v1.char_col_decl_length,"));
    CHECK(Contains(columns, "v2.comments,NULL,NULL, NULL "));
}

TEST_CASE("LoadTables_WhenServerIs19c_ReadsTheVisibleColumnsAndTheIdentity")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadTables({"SCOTT", "EMP"}, false);

    const std::string tables = session.Queries().at(0).sql;
    CHECK(Contains(tables, "SELECT  1,"));
    CHECK(Contains(tables, "row_movement,compression,degree,instances,compress_for,object_id_type"));
    CHECK(Contains(tables, "AND iot_name IS NULL UNION ALL"));
    CHECK(Contains(tables, "AND table_name NOT LIKE 'BIN$%' ORDER BY 1"));
    const std::string columns = session.Queries().at(1).sql;
    CHECK(Contains(columns, "FROM (SELECT * FROM sys.all_tab_cols WHERE hidden_column = 'NO') v1"));
    CHECK(Contains(columns, "v1.char_length,"));
    CHECK(Contains(columns, "v1.char_used,virtual_column, identity_column "));
}

TEST_CASE("LoadTables_WhenServerIs9iWithoutTableCompression_AsksOnceAndReadsNull")
{
    FakeDictionarySession session(OCI8::esvServer9X);
    session.FailOn("where 1=2", 904);
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadTables({"SCOTT", "EMP"}, false);

    CHECK(CountQueries(session, "where 1=2") == 1);
    CHECK(Contains(QueryWith(session, Tables), "row_movement,NULL,degree"));
    std::string known;
    REQUIRE(session.GetSessionCookie("sys.all_tables.compression", known));
    CHECK(known == "0");
}

TEST_CASE("LoadTables_WhenServerIs9iWithTableCompression_ReadsIt")
{
    FakeDictionarySession session(OCI8::esvServer9X);
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadTables({"SCOTT", "EMP"}, false);

    CHECK(CountQueries(session, "where 1=2") == 1);
    CHECK(Contains(QueryWith(session, Tables), "row_movement,compression,degree"));
}

TEST_CASE("LoadTables_WhenClusteredTableOfAnotherSchema_ReadsTheClusterKeyFromTheDbaViews")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("_clu_columns c", {{"DEPTNO", "1"}});
    session.AddRows(Tables, {TableRowWith(TableCluster, "EMP_CLU")});
    Dictionary dictionary;

    const Table& table = LoadEmp(session, dictionary);

    CHECK(table.m_strClusterName == "EMP_CLU");
    CHECK(table.m_clusterColumns.at(0) == "DEPTNO");
    const FakeQuery& clusterQuery = session.Queries().at(1);
    CHECK(Contains(clusterQuery.sql, "FROM sys.dba_tab_columns t, sys.dba_clu_columns c"));
    CHECK(clusterQuery.binds.at(":owner") == "SCOTT");
    CHECK(clusterQuery.binds.at(":clu_name") == "EMP_CLU");
}

TEST_CASE("LoadTables_WhenClusteredTableOfTheCurrentSchema_ReadsTheClusterKeyFromTheUserViews")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM user_users", {UserRow("SCOTT", true)});
    session.AddRows("_clu_columns c", {{"DEPTNO", "1"}});
    session.AddRows(Tables, {TableRowWith(TableCluster, "EMP_CLU")});
    Dictionary dictionary;
    Loader loader(session, dictionary);
    loader.Init();

    loader.LoadTables({"SCOTT", "EMP"}, false);

    const std::string clusterQuery = QueryWith(session, "_clu_columns c");
    CHECK(Contains(clusterQuery, "FROM sys.user_tab_columns t, sys.user_clu_columns c"));
    CHECK_FALSE(Contains(clusterQuery, ":owner"));
}

TEST_CASE("LoadTables_WhenTheDbaViewsAreNotGranted_TellsToReconnectAsTheOwner")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.FailOn("_clu_columns c", 942);
    session.AddRows(Tables, {TableRowWith(TableCluster, "EMP_CLU")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_WITH_AS(loader.LoadTables({"SCOTT", "EMP"}, false),
                         "DBA_TAB_COLUMNS or DBA_CLU_COLUMNS is not accessble! Can't capture claster table "
                         "definition. Reconnect as schema owner and repeat",
                         std::runtime_error);
}

TEST_CASE("LoadTables_WhenTheClusterKeyFailsOtherwise_LetsTheErrorGoUp")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.FailOn("_clu_columns c", 1017);
    session.AddRows(Tables, {TableRowWith(TableCluster, "EMP_CLU")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_AS(loader.LoadTables({"SCOTT", "EMP"}, false), FakeServerError);
}

TEST_CASE("LoadTables_WhenPartitionedTable_ReadsTheDefaultsTheKeyAndThePartitions")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(PartitionInfo, {PartitionInfoRow("RANGE", "NONE", {})});
    session.AddRows(PartitionKeys, {{"HIREDATE", "P", "1"}});
    session.AddRows(Partitions, {PartitionRow("P", "P1", {}, "8192")});
    session.AddRows(Tables, {PartitionedTableRow()});
    Dictionary dictionary;

    const Table& table = LoadEmp(session, dictionary);

    CHECK(table.m_PartitioningType == PartitioningType::Range);
    CHECK(table.m_subpartitioningType == PartitioningType::None);
    CHECK(table.m_strTablespaceName.GetValue() == "DATA");
    CHECK(table.m_nPctFree.GetValue() == 20);
    CHECK(table.m_nPctUsed.GetValue() == 50);
    CHECK(table.m_nInitialExtent.GetValue() == 16 * 8192);
    CHECK(table.m_nMinExtents.GetValue() == 2);
    CHECK(table.m_nPctIncrease.GetValue() == 5);
    CHECK(table.m_nFreeLists.GetValue() == 1);
    CHECK(table.m_nFreeListGroups.GetValue() == 3);
    CHECK_FALSE(table.m_bLogging.GetValue());
    CHECK(table.m_bCompression.GetValue());
    CHECK(table.m_strCompressFor.GetValue() == "BASIC");
    CHECK(table.m_strBufferPool.GetValue() == "KEEP");
    CHECK(table.m_interval.empty());
    CHECK(table.m_PartKeyColumns == std::vector<std::string>{"HIREDATE"});
    REQUIRE(table.m_Partitions.size() == 1);
    const auto& partition = *table.m_Partitions.at(0);
    CHECK(partition.m_strName == "P1");
    CHECK(partition.m_strHighValue == "MAXVALUE");
    CHECK(partition.m_nInitialExtent.GetValue() == 8);
    CHECK(partition.m_nPctUsed.GetValue() == 40);
    CHECK_FALSE(partition.m_bLogging.GetValue());
    CHECK(partition.m_bCompression.GetValue());
    CHECK(partition.m_strCompressFor.GetValue() == "FOR OLTP");
    CHECK_FALSE(Contains(QueryWith(session, Partitions), "all_tab_subpartitions"));
}

TEST_CASE("LoadTables_WhenCompositePartitioning_AttachesTheSubpartitionsAndReadsTheTemplate")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(PartitionInfo, {PartitionInfoRow("RANGE", "HASH", {})});
    session.AddRows(PartitionKeys, {{"HIREDATE", "P", "1"}, {"EMPNO", "S", "1"}});
    session.AddRows(Partitions, {PartitionRow("P", "P1", {}, "8192"), PartitionRow("P", "P2", {}, {}),
                                 PartitionRow("S", "P1", "SP1", {}), PartitionRow("S", "P2", "SP2", {}),
                                 PartitionRow("T", {}, "SPT", {})});
    session.AddRows(Tables, {PartitionedTableRow()});
    Dictionary dictionary;

    const Table& table = LoadEmp(session, dictionary);

    CHECK(table.m_subpartitioningType == PartitioningType::Hash);
    CHECK(table.m_subpartKeyColumns == std::vector<std::string>{"EMPNO"});
    REQUIRE(table.m_Partitions.size() == 2);
    const auto& first = *table.m_Partitions.at(0);
    CHECK(first.m_nInitialExtent.GetValue() == 8 * 8192);
    CHECK(first.m_nNextExtent.GetValue() == 16 * 8192);
    REQUIRE(first.m_subpartitions.size() == 1);
    CHECK(first.m_subpartitions.at(0)->m_strName == "SP1");
    const auto& second = *table.m_Partitions.at(1);
    CHECK(second.m_nInitialExtent.IsNull());
    CHECK(second.m_nNextExtent.IsNull());
    REQUIRE(second.m_subpartitions.size() == 1);
    CHECK(second.m_subpartitions.at(0)->m_strName == "SP2");
    REQUIRE(table.m_subpartTemplates.size() == 1);
    CHECK(table.m_subpartTemplates.at(0)->m_strName == "SPT");
    CHECK(Contains(QueryWith(session, Partitions), "FROM sys.all_subpartition_templates"));
}

TEST_CASE("LoadTables_WhenServerIs8iAndCompositePartitioning_ReadsNoTemplate")
{
    FakeDictionarySession session(OCI8::esvServer81X);
    session.AddRows(PartitionInfo, {PartitionInfoRow("RANGE", "HASH", {})});
    session.AddRows(Tables, {PartitionedTableRow()});
    Dictionary dictionary;

    LoadEmp(session, dictionary);

    const std::string partitions = QueryWith(session, Partitions);
    CHECK_FALSE(Contains(partitions, "all_subpartition_templates"));
    CHECK(Contains(partitions, "FROM sys.all_tab_subpartitions ,(SELECT data_default high_value"));
    CHECK(Contains(QueryWith(session, PartitionKeys), "WHERE Trim(object_type) = 'TABLE'AND owner"));
}

TEST_CASE("LoadTables_WhenSubpartitionHasNoParent_Throws")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(PartitionInfo, {PartitionInfoRow("RANGE", "HASH", {})});
    session.AddRows(Partitions, {PartitionRow("S", "PX", "SPX", {})});
    session.AddRows(Tables, {PartitionedTableRow()});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_WITH_AS(loader.LoadTables({"SCOTT", "EMP"}, false),
                         "Table subpartition loading error:\nParent partition not found!",
                         std::runtime_error);
}

TEST_CASE("LoadTables_WhenSubpartitionOfAnIntervalPartitionHasNoParent_DropsIt")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(PartitionInfo, {PartitionInfoRow("RANGE", "HASH", "NUMTOYMINTERVAL(1,'MONTH')")});
    session.AddRows(Partitions, {PartitionRow("P", "P1", {}, "8192"), PartitionRow("S", "P1", "SP1", {}),
                                 PartitionRow("S", "PX", "SPX", {})});
    session.AddRows(Tables, {PartitionedTableRow()});
    Dictionary dictionary;

    const Table& table = LoadEmp(session, dictionary);

    CHECK(table.m_interval == "NUMTOYMINTERVAL(1,'MONTH')");
    REQUIRE(table.m_Partitions.size() == 1);
    CHECK(table.m_Partitions.at(0)->m_subpartitions.size() == 1);
    CHECK(Contains(QueryWith(session, Partitions), "AND Nvl(interval, 'NO') <> 'YES'"));
}
