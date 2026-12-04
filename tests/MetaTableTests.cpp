// MetaTable: the CREATE TABLE statement of a table (heap, global temporary, index-organized, clustered,
// partitioned), with its indexes, constraints, triggers and comments.
#include "MetaDictionary/MetaColumn.h"
#include "MetaDictionary/MetaConstraint.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaObjects.h"
#include "MetaDictionary/MetaSequence.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/MetaTable.h"
#include "MetaDictionary/TextOutput.h"
#include "ShippedLanguages.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using OraMetaDict::Constraint;
using OraMetaDict::Dictionary;
using OraMetaDict::Index;
using OraMetaDict::Partition;
using OraMetaDict::TabColumn;
using OraMetaDict::Table;
using OraMetaDict::TextOutputInMEM;
using OraMetaDict::Trigger;
using OraMetaDict::WriteSettings;

namespace {

std::shared_ptr<Partition> MakePartition(const char* name, const char* highValue)
{
    auto partition = std::make_shared<Partition>();
    partition->m_strName = name;
    partition->m_strHighValue = highValue;
    return partition;
}

class TableFixture {
public:
    TableFixture() { m_settings.m_GeneratePrompts = false; }

    WriteSettings& Settings() { return m_settings; }
    Dictionary& Dict() { return m_dict; }

    Table& AddTable(const char* name)
    {
        Table& table = m_dict.CreateTable("SCOTT", name);
        table.SetOwner("SCOTT");
        table.SetName(name);
        return table;
    }

    static TabColumn& AddColumn(Table& table, const char* name, const char* type, bool nullable)
    {
        auto column = std::make_shared<TabColumn>();
        column->m_strColumnName = name;
        column->m_strDataType = type;
        column->m_bNullable = nullable;
        const int rank = static_cast<int>(table.m_Columns.size());
        table.m_Columns[rank] = column;
        return *column;
    }

    Constraint& AddConstraint(Table& table, const char* name, char type, const char* column)
    {
        Constraint& constraint = m_dict.CreateConstraint("SCOTT", name);
        constraint.SetOwner("SCOTT");
        constraint.SetName(name);
        constraint.m_strTableName = table.Name();
        constraint.m_strType = std::string(1, type);
        constraint.m_strStatus = "ENABLED";
        constraint.m_Columns[0] = column;
        table.m_setConstraints.insert(name);
        return constraint;
    }

    Index& AddIndex(Table& table, const char* name, const std::vector<std::string>& columns)
    {
        Index& index = m_dict.CreateIndex("SCOTT", name);
        index.SetOwner("SCOTT");
        index.SetName(name);
        index.m_strTableOwner = "SCOTT";
        index.m_strTableName = table.Name();
        for (const std::string& column : columns) {
            index.m_Columns[static_cast<int>(index.m_Columns.size())] = column;
        }
        table.m_setIndexes.insert(std::string("SCOTT.") + name);
        return index;
    }

    Trigger& AddTrigger(Table& table, const char* name)
    {
        Trigger& trigger = m_dict.CreateTrigger("SCOTT", name);
        trigger.SetOwner("SCOTT");
        trigger.SetName(name);
        trigger.m_strTableOwner = "SCOTT";
        trigger.m_strTableName = table.Name();
        trigger.m_strDescription = std::string(name) + "\nBEFORE INSERT ON " + table.Name();
        trigger.m_strTriggerBody = "BEGIN NULL; END;";
        trigger.m_strStatus = "ENABLED";
        table.m_setTriggers.insert(std::string("SCOTT.") + name);
        return trigger;
    }

    std::string Text(const Table& table)
    {
        m_out.Erase();
        table.Write(m_out, m_settings);
        return Read();
    }

    std::string DefinitionText(const Table& table)
    {
        m_out.Erase();
        table.WriteDefinition(m_out, m_settings);
        return Read();
    }

    std::string CommentsText(const Table& table)
    {
        m_out.Erase();
        table.WriteComments(m_out, m_settings);
        return Read();
    }

    std::string IndexesText(const Table& table)
    {
        m_out.Erase();
        table.WriteIndexes(m_out, m_settings);
        return Read();
    }

    std::string ConstraintsText(const Table& table, char type)
    {
        m_out.Erase();
        table.WriteConstraints(m_out, m_settings, type);
        return Read();
    }

    std::string TriggersText(const Table& table)
    {
        m_out.Erase();
        table.WriteTriggers(m_out, m_settings);
        return Read();
    }

    std::string ObjectText(const OraMetaDict::DbObject& object)
    {
        m_out.Erase();
        object.Write(m_out, m_settings);
        return Read();
    }

    bool DefinitionThrowsRuntimeError(const Table& table, const std::string& message)
    {
        try {
            DefinitionText(table);
        } catch (const std::runtime_error& error) {
            return message == error.what();
        }
        return false;
    }

private:
    [[nodiscard]] std::string Read() const
    {
        return {m_out.GetData(), static_cast<std::size_t>(m_out.GetLength())};
    }

    ShippedLanguages m_languages;
    TextOutputInMEM m_out{false};
    WriteSettings m_settings;
    Dictionary m_dict;
};

} // namespace

TEST_CASE("Table_WriteDefinition_WhenHeapTable_WritesAlignedColumnsWithPrompt")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    TableFixture::AddColumn(table, "EMPNO", "DATE", false);
    TableFixture::AddColumn(table, "ENAME", "VARCHAR2", true).m_nDataLength = 10;
    fixture.Settings().m_GeneratePrompts = true;

    CHECK(fixture.DefinitionText(table) == "PROMPT CREATE TABLE EMP\n"
                                           "CREATE TABLE EMP (\n"
                                           "  EMPNO DATE         NOT NULL,\n"
                                           "  ENAME VARCHAR2(10) NULL\n"
                                           ")\n"
                                           "/\n"
                                           "\n");
}

TEST_CASE("Table_WriteDefinition_WhenSchemaNameAndNoSqlPlusCompatibility_PutsCreateAloneWithTheComment")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    table.m_strComments = "Employees";
    TableFixture::AddColumn(table, "EMPNO", "DATE", false);
    fixture.Settings().m_ShemaName = true;
    fixture.Settings().m_SQLPlusCompatibility = false;
    fixture.Settings().m_CommentsAfterColumn = true;

    CHECK(fixture.DefinitionText(table) == "CREATE\n"
                                           "TABLE SCOTT.EMP ( -- Employees\n"
                                           "  EMPNO DATE NOT NULL\n"
                                           ")\n"
                                           "/\n"
                                           "\n");

    fixture.Settings().m_SQLPlusCompatibility = true;
    CHECK(fixture.DefinitionText(table).rfind("CREATE TABLE SCOTT.EMP (\n", 0) == 0);
}

TEST_CASE("Table_WriteDefinition_WhenDefaultVirtualAndIdentityColumns_AlignsTheClauses")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    TabColumn& id = TableFixture::AddColumn(table, "ID", "DATE", false);
    id.m_bIdentity = true;
    id.m_strSequenceName = "ISEQ$$_1";
    id.m_strIndentityGenerationType = "ALWAYS";
    OraMetaDict::Sequence& sequence = fixture.Dict().CreateSequence("SCOTT", "ISEQ$$_1");
    sequence.m_strMinValue = "1";
    sequence.m_strMaxValue = "9999999999999999999999999999";
    sequence.m_strIncrementBy = "1";
    sequence.m_strCacheSize = "20";
    sequence.m_strLastNumber = "1";
    TableFixture::AddColumn(table, "HIRED", "DATE", true).m_strDataDefault = "sysdate";
    TabColumn& year = TableFixture::AddColumn(table, "YEAR", "DATE", true);
    year.m_bVirtual = true;
    year.m_strDataDefault = "TRUNC(hired, 'YYYY')";

    CHECK(fixture.DefinitionText(table) == "CREATE TABLE EMP (\n"
                                           "  ID    DATE GENERATED ALWAYS AS IDENTITY,\n"
                                           "  HIRED DATE DEFAULT sysdate NULL,\n"
                                           "  YEAR  DATE AS (TRUNC(hired, 'YYYY')) NULL\n"
                                           ")\n"
                                           "/\n"
                                           "\n");
}

TEST_CASE("Table_WriteDefinition_WhenCommentsAfterColumn_AlignsThemAtTheCommentPosition")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    TableFixture::AddColumn(table, "EMPNO", "DATE", false).m_strComments = "Number";
    TableFixture::AddColumn(table, "ENAME", "DATE", true);
    TableFixture::AddColumn(table, "JOB", "DATE", true).m_strComments = "Job";
    fixture.Settings().m_CommentsAfterColumn = true;
    fixture.Settings().m_CommentsPos = 24;

    CHECK(fixture.DefinitionText(table) == "CREATE TABLE EMP (\n"
                                           "  EMPNO DATE NOT NULL,    -- Number\n"
                                           "  ENAME DATE NULL,\n"
                                           "  JOB   DATE NULL         -- Job\n"
                                           ")\n"
                                           "/\n"
                                           "\n");

    fixture.Settings().m_CommentsPos = 0;
    CHECK(fixture.DefinitionText(table).find("  EMPNO DATE NOT NULL, -- Number\n") != std::string::npos);
}

TEST_CASE("Table_WriteDefinition_WhenColumnNameIsQuoted_AlignsOnTheWrittenLength")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    TableFixture::AddColumn(table, "Mixed", "DATE", false).m_strComments = "First";
    TableFixture::AddColumn(table, "ENAME", "DATE", true).m_strComments = "Second";
    fixture.Settings().m_CommentsAfterColumn = true;
    fixture.Settings().m_CommentsPos = 0;

    CHECK(fixture.DefinitionText(table) == "CREATE TABLE EMP (\n"
                                           "  \"Mixed\" DATE NOT NULL, -- First\n"
                                           "  ENAME   DATE NULL      -- Second\n"
                                           ")\n"
                                           "/\n"
                                           "\n");
}

TEST_CASE("Table_WriteDefinition_WhenCommentSpansLines_WritesItOnTheRemarkLine")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    table.m_strComments = "Employees\nof the company";
    TableFixture::AddColumn(table, "EMPNO", "DATE", false).m_strComments = "Number\r\nunique\rkey";
    fixture.Settings().m_SQLPlusCompatibility = false;
    fixture.Settings().m_CommentsAfterColumn = true;
    fixture.Settings().m_CommentsPos = 0;

    CHECK(fixture.DefinitionText(table) == "CREATE\n"
                                           "TABLE EMP ( -- Employees of the company\n"
                                           "  EMPNO DATE NOT NULL -- Number unique key\n"
                                           ")\n"
                                           "/\n"
                                           "\n");
}

TEST_CASE("Table_WriteDefinition_WhenGlobalTemporary_WritesOnCommitClause")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("TMP");
    table.m_TableType = OraMetaDict::TableType::Temporary;
    table.m_TemporaryTableDuration = OraMetaDict::TemporaryTableDuration::Transaction;
    table.m_strTablespaceName.Set("TEMP");
    TableFixture::AddColumn(table, "ID", "DATE", true);

    CHECK(fixture.DefinitionText(table) == "CREATE GLOBAL TEMPORARY TABLE TMP (\n"
                                           "  ID DATE NULL\n"
                                           ")\n"
                                           "  ON COMMIT DELETE ROWS\n"
                                           "/\n"
                                           "\n");

    table.m_TemporaryTableDuration = OraMetaDict::TemporaryTableDuration::Session;
    fixture.Settings().m_StorageSubstitutedClause = true;
    CHECK(fixture.DefinitionText(table).find(")\n  ON COMMIT PRESERVE ROWS\n/\n") != std::string::npos);
}

TEST_CASE("Table_WriteDefinition_WhenTemporaryDurationIsUnknown_ThrowsRuntimeError")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("TMP");
    table.m_TableType = OraMetaDict::TableType::Temporary;
    TableFixture::AddColumn(table, "ID", "DATE", true);

    CHECK(fixture.DefinitionThrowsRuntimeError(table, "Temporary table error:\ninvalid duration!"));
}

TEST_CASE("Table_WriteDefinition_WhenStorageDiffersAndCache_WritesStorageAndCache")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    table.m_strTablespaceName.Set("USERS");
    table.m_bCache.Set(true);
    TableFixture::AddColumn(table, "ID", "DATE", true);

    CHECK(fixture.DefinitionText(table) == "CREATE TABLE EMP (\n"
                                           "  ID DATE NULL\n"
                                           ")\n"
                                           "  TABLESPACE USERS\n"
                                           "  CACHE\n"
                                           "/\n"
                                           "\n");

    table.m_bCache.Set(false);
    CHECK(fixture.DefinitionText(table).find("CACHE") == std::string::npos);
}

TEST_CASE("Table_WriteDefinition_WhenStorageIsSubstituted_WritesTheSubstitutionInsteadOfStorage")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    table.m_strTablespaceName.Set("USERS");
    table.m_bCache.Set(true);
    TableFixture::AddColumn(table, "ID", "DATE", true);
    fixture.Settings().m_StorageSubstitutedClause = true;

    CHECK(fixture.DefinitionText(table) == "CREATE TABLE EMP (\n"
                                           "  ID DATE NULL\n"
                                           ")\n"
                                           "  &emp_st\n"
                                           "  CACHE\n"
                                           "/\n"
                                           "\n");
}

TEST_CASE("Table_WriteDefinition_WhenStorageIsSubstitutedAndPartitioned_KeepsThePartitions")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("SALES");
    table.m_PartitioningType = OraMetaDict::PartitioningType::Hash;
    table.m_PartKeyColumns.emplace_back("ID");
    table.m_Partitions.push_back(MakePartition("P1", ""));
    TableFixture::AddColumn(table, "ID", "DATE", true);
    fixture.Settings().m_StorageSubstitutedClause = true;

    CHECK(fixture.DefinitionText(table) == "CREATE TABLE SALES (\n"
                                           "  ID DATE NULL\n"
                                           ")\n"
                                           "  &sales_st\n"
                                           "  PARTITION BY HASH (\n"
                                           "    ID\n"
                                           "  )\n"
                                           "  (\n"
                                           "    PARTITION P1\n"
                                           "  )\n"
                                           "/\n"
                                           "\n");
}

TEST_CASE("Table_WriteDefinition_WhenStorageIsSubstitutedAndClustered_KeepsTheClusterClause")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    table.m_strClusterName = "EMP_CLU";
    table.m_clusterColumns[0] = "DEPTNO";
    TableFixture::AddColumn(table, "DEPTNO", "DATE", true);
    fixture.Settings().m_StorageSubstitutedClause = true;

    CHECK(fixture.DefinitionText(table) == "CREATE TABLE EMP (\n"
                                           "  DEPTNO DATE NULL\n"
                                           ")\n"
                                           "  CLUSTER EMP_CLU (\n"
                                           "    DEPTNO\n"
                                           "  )\n"
                                           "/\n"
                                           "\n");
}

TEST_CASE("Table_WriteDefinition_WhenStorageIsSubstitutedAndIndexOrganized_KeepsOrganizationIndex")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    table.m_TableType = OraMetaDict::TableType::Iot;
    table.m_IOTOverflow_includeColumn = 2;
    TableFixture::AddColumn(table, "EMPNO", "DATE", false);
    TableFixture::AddColumn(table, "ENAME", "DATE", true);
    fixture.AddConstraint(table, "EMP_PK", 'P', "EMPNO");
    Index& index = fixture.AddIndex(table, "EMP_PK", {"EMPNO"});
    index.m_Type = OraMetaDict::IndexType::IotTop;
    index.m_strTablespaceName.Set("INDX");
    index.m_IOTOverflow_PCTThreshold = 50;
    fixture.Settings().m_StorageSubstitutedClause = true;

    CHECK(fixture.DefinitionText(table) == "CREATE TABLE EMP (\n"
                                           "  EMPNO DATE NOT NULL,\n"
                                           "  ENAME DATE NULL,\n"
                                           "  CONSTRAINT EMP_PK PRIMARY KEY (\n"
                                           "    EMPNO\n"
                                           "  )\n"
                                           ")\n"
                                           "  ORGANIZATION INDEX INCLUDING ENAME\n"
                                           "    &emp_st\n"
                                           "  OVERFLOW \n"
                                           "/\n"
                                           "\n");
}

TEST_CASE("Table_WriteDefinition_WhenClustered_WritesClusterColumns")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    table.m_strClusterName = "EMP_CLU";
    table.m_clusterColumns[0] = "DEPTNO";
    table.m_clusterColumns[1] = "Job";
    table.m_strTablespaceName.Set("USERS");
    TableFixture::AddColumn(table, "DEPTNO", "DATE", true);

    CHECK(fixture.DefinitionText(table) == "CREATE TABLE EMP (\n"
                                           "  DEPTNO DATE NULL\n"
                                           ")\n"
                                           "  CLUSTER EMP_CLU (\n"
                                           "    DEPTNO,\n"
                                           "    \"Job\"\n"
                                           "  )\n"
                                           "/\n"
                                           "\n");
}

TEST_CASE("Table_WriteDefinition_WhenIndexOrganized_WritesPrimaryKeyInlineAndOrganizationIndex")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    table.m_TableType = OraMetaDict::TableType::Iot;
    table.m_IOTOverflow_includeColumn = 2;
    TableFixture::AddColumn(table, "EMPNO", "DATE", false);
    TableFixture::AddColumn(table, "ENAME", "DATE", true);
    fixture.AddConstraint(table, "EMP_PK", 'P', "EMPNO");
    Index& index = fixture.AddIndex(table, "EMP_PK", {"EMPNO"});
    index.m_Type = OraMetaDict::IndexType::IotTop;
    index.m_strTablespaceName.Set("INDX");
    index.m_IOTOverflow_PCTThreshold = 50;

    CHECK(fixture.DefinitionText(table) == "CREATE TABLE EMP (\n"
                                           "  EMPNO DATE NOT NULL,\n"
                                           "  ENAME DATE NULL,\n"
                                           "  CONSTRAINT EMP_PK PRIMARY KEY (\n"
                                           "    EMPNO\n"
                                           "  )\n"
                                           ")\n"
                                           "  ORGANIZATION INDEX INCLUDING ENAME\n"
                                           "    TABLESPACE INDX\n"
                                           "  OVERFLOW \n"
                                           "/\n"
                                           "\n");
}

TEST_CASE("Table_WriteDefinition_WhenIndexOrganizedWithoutPrimaryKey_ThrowsRuntimeError")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    table.m_TableType = OraMetaDict::TableType::Iot;
    TableFixture::AddColumn(table, "EMPNO", "DATE", false);

    CHECK(fixture.DefinitionThrowsRuntimeError(table, "IOT error:\nPK not found!"));
}

TEST_CASE("Table_WriteDefinition_WhenIncludeColumnIsMissing_ThrowsRuntimeError")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    table.m_TableType = OraMetaDict::TableType::Iot;
    table.m_IOTOverflow_includeColumn = 5;
    TableFixture::AddColumn(table, "EMPNO", "DATE", false);
    fixture.AddConstraint(table, "EMP_PK", 'P', "EMPNO");
    fixture.AddIndex(table, "EMP_PK", {"EMPNO"}).m_Type = OraMetaDict::IndexType::IotTop;

    CHECK(fixture.DefinitionThrowsRuntimeError(table, "IOT error:\ninvalide include column!"));
}

TEST_CASE("Table_WriteDefinition_WhenRangePartitioned_WritesAlignedPartitionsIntervalAndRowMovement")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("SALES");
    table.m_PartitioningType = OraMetaDict::PartitioningType::Range;
    table.m_PartKeyColumns.emplace_back("SOLD");
    table.m_interval = "NUMTOYMINTERVAL(1, 'MONTH')";
    table.m_bRowMovement.Set(true);
    auto first = MakePartition("P1", "10");
    first->m_strTablespaceName.Set("TS1");
    table.m_Partitions.push_back(first);
    table.m_Partitions.push_back(MakePartition("P_MAX", "MAXVALUE"));
    TableFixture::AddColumn(table, "SOLD", "DATE", true);

    CHECK(fixture.DefinitionText(table) == "CREATE TABLE SALES (\n"
                                           "  SOLD DATE NULL\n"
                                           ")\n"
                                           "  PARTITION BY RANGE (\n"
                                           "    SOLD\n"
                                           "  )\n"
                                           "  INTERVAL (NUMTOYMINTERVAL(1, 'MONTH'))\n"
                                           "  (\n"
                                           "    PARTITION P1    VALUES LESS THAN (10)\n"
                                           "      TABLESPACE TS1,\n"
                                           "    PARTITION P_MAX VALUES LESS THAN (MAXVALUE)\n"
                                           "  )\n"
                                           "  ENABLE ROW MOVEMENT\n"
                                           "/\n"
                                           "\n");
}

TEST_CASE("Table_WriteDefinition_WhenHashPartitioned_WritesTablespaceUnlessTheOwnerDefault")
{
    TableFixture fixture;
    fixture.Dict().CreateUser("SCOTT").m_strDefTablespace = "USERS";
    Table& table = fixture.AddTable("SALES");
    table.m_PartitioningType = OraMetaDict::PartitioningType::Hash;
    table.m_PartKeyColumns.emplace_back("ID");
    auto first = MakePartition("P1", "");
    first->m_strTablespaceName.Set("USERS");
    auto second = MakePartition("P2", "");
    second->m_strTablespaceName.Set("TS2");
    table.m_Partitions.push_back(first);
    table.m_Partitions.push_back(second);
    TableFixture::AddColumn(table, "ID", "DATE", true);

    CHECK(fixture.DefinitionText(table) == "CREATE TABLE SALES (\n"
                                           "  ID DATE NULL\n"
                                           ")\n"
                                           "  PARTITION BY HASH (\n"
                                           "    ID\n"
                                           "  )\n"
                                           "  (\n"
                                           "    PARTITION P1,\n"
                                           "    PARTITION P2 TABLESPACE TS2\n"
                                           "  )\n"
                                           "/\n"
                                           "\n");

    fixture.Settings().m_AlwaysPutTablespace = true;
    CHECK(fixture.DefinitionText(table).find("    PARTITION P1 TABLESPACE USERS,\n") != std::string::npos);
}

TEST_CASE("Table_WriteDefinition_WhenListWithSubpartitionTemplate_"
          "WritesTheTemplateAndLeavesMatchingSubpartitionsOut")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("SALES");
    table.m_PartitioningType = OraMetaDict::PartitioningType::List;
    table.m_PartKeyColumns.emplace_back("REGION");
    table.m_subpartitioningType = OraMetaDict::PartitioningType::List;
    table.m_subpartKeyColumns.emplace_back("Kind");
    auto east = MakePartition("SP_EAST", "'E'");
    east->m_strTablespaceName.Set("TS1");
    table.m_subpartTemplates.push_back(east);
    table.m_subpartTemplates.push_back(MakePartition("SP_W", "'W'"));
    auto partition = MakePartition("P1", "1, 2");
    auto subEast = MakePartition("P1_SP_EAST", "'E'");
    subEast->m_strTablespaceName.Set("TS1");
    partition->m_subpartitions.push_back(subEast);
    partition->m_subpartitions.push_back(MakePartition("P1_SP_W", "'W'"));
    table.m_Partitions.push_back(partition);
    TableFixture::AddColumn(table, "REGION", "DATE", true);

    CHECK(fixture.DefinitionText(table) == "CREATE TABLE SALES (\n"
                                           "  REGION DATE NULL\n"
                                           ")\n"
                                           "  PARTITION BY LIST (REGION)\n"
                                           "  SUBPARTITION BY LIST (\"Kind\")\n"
                                           "  SUBPARTITION TEMPLATE\n"
                                           "  (\n"
                                           "    SUBPARTITION SP_EAST VALUES ('E') TABLESPACE TS1,\n"
                                           "    SUBPARTITION SP_W    VALUES ('W')\n"
                                           "  )\n"
                                           "  (\n"
                                           "    PARTITION P1 VALUES (1, 2)\n"
                                           "  )\n"
                                           "/\n"
                                           "\n");

    fixture.Settings().m_AlwaysPutTablespace = true;
    CHECK(fixture.DefinitionText(table).find("    PARTITION P1 VALUES (1, 2)\n"
                                             "      (\n"
                                             "        SUBPARTITION P1_SP_EAST VALUES ('E') TABLESPACE TS1,\n"
                                             "        SUBPARTITION P1_SP_W    VALUES ('W')\n"
                                             "      )\n") != std::string::npos);
}

TEST_CASE("Table_WriteDefinition_WhenPartitionNamesAreQuoted_AlignsValuesOnTheWrittenLength")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("SALES");
    table.m_PartitioningType = OraMetaDict::PartitioningType::List;
    table.m_PartKeyColumns.emplace_back("REGION");
    table.m_subpartitioningType = OraMetaDict::PartitioningType::List;
    table.m_subpartKeyColumns.emplace_back("KIND");
    table.m_subpartTemplates.push_back(MakePartition("sp_A", "'A'"));
    table.m_subpartTemplates.push_back(MakePartition("SP_BB", "'B'"));
    auto east = MakePartition("p_East", "'E'");
    east->m_subpartitions.push_back(MakePartition("e_A", "'X'"));
    east->m_subpartitions.push_back(MakePartition("E_BB", "'B'"));
    table.m_Partitions.push_back(east);
    table.m_Partitions.push_back(MakePartition("P2", "'W'"));
    TableFixture::AddColumn(table, "REGION", "DATE", true);

    CHECK(fixture.DefinitionText(table) == "CREATE TABLE SALES (\n"
                                           "  REGION DATE NULL\n"
                                           ")\n"
                                           "  PARTITION BY LIST (REGION)\n"
                                           "  SUBPARTITION BY LIST (KIND)\n"
                                           "  SUBPARTITION TEMPLATE\n"
                                           "  (\n"
                                           "    SUBPARTITION \"sp_A\" VALUES ('A'),\n"
                                           "    SUBPARTITION SP_BB  VALUES ('B')\n"
                                           "  )\n"
                                           "  (\n"
                                           "    PARTITION \"p_East\" VALUES ('E')\n"
                                           "      (\n"
                                           "        SUBPARTITION \"e_A\" VALUES ('X'),\n"
                                           "        SUBPARTITION E_BB  VALUES ('B')\n"
                                           "      ),\n"
                                           "    PARTITION P2       VALUES ('W')\n"
                                           "  )\n"
                                           "/\n"
                                           "\n");
}

TEST_CASE("Table_WriteDefinition_WhenSubpartitionsDifferFromTheTemplate_WritesThem")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("SALES");
    table.m_PartitioningType = OraMetaDict::PartitioningType::Range;
    table.m_PartKeyColumns.emplace_back("SOLD");
    table.m_subpartitioningType = OraMetaDict::PartitioningType::Hash;
    table.m_subpartKeyColumns.emplace_back("ID");
    table.m_subpartTemplates.push_back(MakePartition("SP1", ""));
    auto partition = MakePartition("P1", "10");
    partition->m_subpartitions.push_back(MakePartition("P1_SP1", ""));
    partition->m_subpartitions.push_back(MakePartition("P1_SP2", ""));
    table.m_Partitions.push_back(partition);
    TableFixture::AddColumn(table, "SOLD", "DATE", true);

    CHECK(fixture.DefinitionText(table) == "CREATE TABLE SALES (\n"
                                           "  SOLD DATE NULL\n"
                                           ")\n"
                                           "  PARTITION BY RANGE (\n"
                                           "    SOLD\n"
                                           "  )\n"
                                           "  SUBPARTITION BY HASH (\n"
                                           "    ID\n"
                                           "  )\n"
                                           "  SUBPARTITION TEMPLATE\n"
                                           "  (\n"
                                           "    SUBPARTITION SP1\n"
                                           "  )\n"
                                           "  (\n"
                                           "    PARTITION P1 VALUES LESS THAN (10)\n"
                                           "      (\n"
                                           "        SUBPARTITION P1_SP1,\n"
                                           "        SUBPARTITION P1_SP2\n"
                                           "      )\n"
                                           "  )\n"
                                           "/\n"
                                           "\n");
}

TEST_CASE("Table_WriteComments_WhenTableAndColumnComments_WritesCommentStatements")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    table.m_strComments = "Staff's list";
    TableFixture::AddColumn(table, "EMPNO", "DATE", false).m_strComments = "Number";
    TableFixture::AddColumn(table, "ENAME", "DATE", true);

    CHECK(fixture.CommentsText(table) == "COMMENT ON TABLE EMP IS 'Staff''s list';\n"
                                         "\n"
                                         "COMMENT ON COLUMN EMP.EMPNO IS 'Number';\n"
                                         "\n");
}

TEST_CASE("Table_WriteComments_WhenNoColumnComment_WritesNoBlankLine")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");

    CHECK(fixture.CommentsText(table).empty());

    TableFixture::AddColumn(table, "EMPNO", "DATE", false);
    CHECK(fixture.CommentsText(table).empty());

    table.m_strComments = "Staff";
    CHECK(fixture.CommentsText(table) == "COMMENT ON TABLE EMP IS 'Staff';\n"
                                         "\n");
}

TEST_CASE("Table_WriteIndexes_WhenIndexBacksAConstraint_LeavesItOutUnlessNoStorageForConstraint")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    fixture.AddConstraint(table, "EMP_PK", 'P', "EMPNO");
    fixture.AddIndex(table, "EMP_PK", {"EMPNO"});
    fixture.AddIndex(table, "EMP_ENAME_IX", {"ENAME"});
    fixture.AddIndex(table, "EMP_IOT_TOP", {"EMPNO"}).m_Type = OraMetaDict::IndexType::IotTop;

    CHECK(fixture.IndexesText(table) == "CREATE INDEX EMP_ENAME_IX\n"
                                        "  ON EMP (\n"
                                        "    ENAME\n"
                                        "  )\n"
                                        "/\n"
                                        "\n");

    fixture.Settings().m_NoStorageForConstraint = true;
    CHECK(fixture.IndexesText(table) == "CREATE INDEX EMP_ENAME_IX\n"
                                        "  ON EMP (\n"
                                        "    ENAME\n"
                                        "  )\n"
                                        "/\n"
                                        "\n"
                                        "CREATE INDEX EMP_PK\n"
                                        "  ON EMP (\n"
                                        "    EMPNO\n"
                                        "  )\n"
                                        "/\n"
                                        "\n");
}

TEST_CASE("Table_WriteConstraints_WhenSeveralOfTheType_WritesGeneratedFirstThenByName")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    fixture.AddConstraint(table, "EMP_SAL_CK", 'C', "SAL").m_strSearchCondition = "SAL > 0";
    fixture.AddConstraint(table, "EMP_COMM_CK", 'C', "COMM").m_strSearchCondition = "COMM >= 0";
    Constraint& generated = fixture.AddConstraint(table, "SYS_C002", 'C', "JOB");
    generated.m_bGenerated = true;
    generated.m_strSearchCondition = "JOB <> 'X'";
    Constraint& notNull = fixture.AddConstraint(table, "SYS_C001", 'C', "ENAME");
    notNull.m_bGenerated = true;
    notNull.m_strSearchCondition = "\"ENAME\" IS NOT NULL";
    fixture.AddConstraint(table, "EMP_UK", 'U', "ENAME");
    fixture.Settings().m_NoStorageForConstraint = true;

    CHECK(fixture.ConstraintsText(table, 'C') == "ALTER TABLE EMP\n"
                                                 "  ADD CHECK (\n"
                                                 "    JOB <> 'X'\n"
                                                 "  )\n"
                                                 "/\n"
                                                 "\n"
                                                 "ALTER TABLE EMP\n"
                                                 "  ADD CONSTRAINT EMP_COMM_CK CHECK (\n"
                                                 "    COMM >= 0\n"
                                                 "  )\n"
                                                 "/\n"
                                                 "\n"
                                                 "ALTER TABLE EMP\n"
                                                 "  ADD CONSTRAINT EMP_SAL_CK CHECK (\n"
                                                 "    SAL > 0\n"
                                                 "  )\n"
                                                 "/\n"
                                                 "\n");
    CHECK(fixture.ConstraintsText(table, 'R').empty());
}

TEST_CASE("Table_WriteConstraints_WhenBothGenerated_OrdersByConditionOrColumns")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    Constraint& second = fixture.AddConstraint(table, "SYS_C001", 'C', "SAL");
    second.m_bGenerated = true;
    second.m_strSearchCondition = "SAL > 0";
    Constraint& first = fixture.AddConstraint(table, "SYS_C002", 'C', "COMM");
    first.m_bGenerated = true;
    first.m_strSearchCondition = "COMM > 0";
    fixture.AddConstraint(table, "SYS_C003", 'U', "JOB").m_bGenerated = true;
    fixture.AddConstraint(table, "SYS_C004", 'U', "ENAME").m_bGenerated = true;
    fixture.Settings().m_NoStorageForConstraint = true;

    const std::string checks = fixture.ConstraintsText(table, 'C');
    CHECK(checks.find("COMM > 0") < checks.find("SAL > 0"));
    const std::string uniques = fixture.ConstraintsText(table, 'U');
    CHECK(uniques.find("ENAME") < uniques.find("JOB"));
}

TEST_CASE("Table_WriteTriggers_WhenTableHasTriggers_WritesEachTrigger")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    const Trigger& trigger = fixture.AddTrigger(table, "EMP_BI");

    const std::string expected = fixture.ObjectText(trigger);
    CHECK_FALSE(expected.empty());
    CHECK(fixture.TriggersText(table) == expected);
}

TEST_CASE("Table_Write_WhenEverythingIsAsked_WritesDefinitionIndexesConstraintsTriggersThenComments")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    table.m_strComments = "Employees";
    TableFixture::AddColumn(table, "EMPNO", "DATE", false);
    fixture.AddConstraint(table, "EMP_PK", 'P', "EMPNO");
    fixture.AddConstraint(table, "EMP_UK", 'U', "EMPNO");
    Constraint& foreignKey = fixture.AddConstraint(table, "EMP_FK", 'R', "EMPNO");
    foreignKey.m_strROwner = "SCOTT";
    foreignKey.m_strRConstraintName = "DEPT_PK";
    Constraint& referenced = fixture.Dict().CreateConstraint("SCOTT", "DEPT_PK");
    referenced.SetOwner("SCOTT");
    referenced.SetName("DEPT_PK");
    referenced.m_strTableName = "DEPT";
    referenced.m_strType = "P";
    referenced.m_Columns[0] = "DEPTNO";
    fixture.AddConstraint(table, "EMP_CK", 'C', "EMPNO").m_strSearchCondition = "EMPNO > 0";
    fixture.AddIndex(table, "EMP_IX", {"EMPNO"});
    fixture.AddTrigger(table, "EMP_BI");
    fixture.Settings().m_NoStorageForConstraint = true;

    const std::string text = fixture.Text(table);
    const std::size_t definition = text.find("CREATE TABLE EMP");
    const std::size_t index = text.find("CREATE INDEX EMP_IX");
    const std::size_t check = text.find("EMP_CK CHECK");
    const std::size_t primary = text.find("EMP_PK PRIMARY KEY");
    const std::size_t unique = text.find("EMP_UK UNIQUE");
    const std::size_t foreign = text.find("EMP_FK FOREIGN KEY");
    const std::size_t trigger = text.find("TRIGGER");
    const std::size_t comment = text.find("COMMENT ON TABLE");
    CHECK(definition < index);
    CHECK(index < check);
    CHECK(check < primary);
    CHECK(primary < unique);
    CHECK(unique < foreign);
    CHECK(foreign < trigger);
    CHECK(trigger < comment);
    CHECK(comment != std::string::npos);

    fixture.Settings().m_TableDefinition = false;
    fixture.Settings().m_Indexes = false;
    fixture.Settings().m_Constraints = false;
    fixture.Settings().m_Triggers = false;
    fixture.Settings().m_Comments = false;
    CHECK(fixture.Text(table).empty());
}

TEST_CASE("Table_Write_WhenIndexOrganized_LeavesThePrimaryKeyConstraintOut")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    table.m_TableType = OraMetaDict::TableType::Iot;
    TableFixture::AddColumn(table, "EMPNO", "DATE", false);
    fixture.AddConstraint(table, "EMP_PK", 'P', "EMPNO");
    fixture.AddIndex(table, "EMP_PK", {"EMPNO"}).m_Type = OraMetaDict::IndexType::IotTop;
    fixture.Settings().m_Comments = false;

    const std::string text = fixture.Text(table);
    CHECK(text.find("CONSTRAINT EMP_PK PRIMARY KEY") != std::string::npos);
    CHECK(text.find("ALTER TABLE") == std::string::npos);
    CHECK(text.find("CREATE UNIQUE INDEX") == std::string::npos);
}

TEST_CASE("Table_FindPrimaryKey_WhenNoPrimaryKey_ReturnsNull")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");
    fixture.AddConstraint(table, "EMP_UK", 'U', "ENAME");

    CHECK(table.FindPrimaryKey() == nullptr);

    const Constraint& primary = fixture.AddConstraint(table, "EMP_PK", 'P', "EMPNO");
    CHECK(table.FindPrimaryKey() == &primary);
}

TEST_CASE("Table_WritePrimaryKeyForIOT_WhenNoPrimaryKey_WritesNothing")
{
    TableFixture fixture;
    const Table& table = fixture.AddTable("EMP");
    TextOutputInMEM out(false);

    table.WritePrimaryKeyForIOT(out, fixture.Settings());

    CHECK(out.GetLength() == 0);
}

TEST_CASE("Table_Properties_WhenCreated_IsAGrantableHeapTable")
{
    TableFixture fixture;
    Table& table = fixture.AddTable("EMP");

    CHECK(table.IsGrantable());
    CHECK(std::string(table.GetTypeStr()) == "TABLE");
    CHECK_FALSE(table.IsGenerated());
    CHECK(table.m_TableType == OraMetaDict::TableType::Normal);
    CHECK(table.m_TemporaryTableDuration == OraMetaDict::TemporaryTableDuration::Unknown);
    CHECK(table.m_PartitioningType == OraMetaDict::PartitioningType::None);
    CHECK(table.m_subpartitioningType == OraMetaDict::PartitioningType::None);
    CHECK(table.m_IOTOverflow_includeColumn == 0);
    CHECK(table.m_bCache.IsNull());
    CHECK(table.m_bRowMovement.IsNull());

    table.m_TableType = OraMetaDict::TableType::IotOverflow;
    CHECK(table.IsGenerated());
}
