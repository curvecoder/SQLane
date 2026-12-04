// MetaIndex: the CREATE INDEX statement of an index (normal, bitmap, cluster, function-based, domain), its
// storage, compression and partitions, and the storage clauses of an index-organized table.
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/TextOutput.h"
#include "ShippedLanguages.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <initializer_list>
#include <memory>
#include <string>

using OraMetaDict::Dictionary;
using OraMetaDict::Index;
using OraMetaDict::IndexPartition;
using OraMetaDict::TableStorage;
using OraMetaDict::TextOutputInMEM;
using OraMetaDict::WriteSettings;

namespace {

std::shared_ptr<IndexPartition> MakePartition(const char* name, const char* highValue)
{
    auto partition = std::make_shared<IndexPartition>();
    partition->m_strName = name;
    partition->m_strHighValue = highValue;
    return partition;
}

class IndexFixture {
public:
    WriteSettings& Settings() { return m_settings; }
    Dictionary& Dict() { return m_dict; }

    Index& AddIndex(const char* name, std::initializer_list<const char*> columns)
    {
        Index& index = m_dict.CreateIndex("SCOTT", name);
        index.SetOwner("SCOTT");
        index.SetName(name);
        index.m_strTableOwner = "SCOTT";
        index.m_strTableName = "EMP";
        int rank = 0;
        for (const char* column : columns) {
            index.m_Columns[rank++] = column;
        }
        return index;
    }

    std::string Text(const Index& index)
    {
        m_out.Erase();
        index.Write(m_out, m_settings);
        return Read();
    }

    std::string IotText(const Index& index, bool overflow)
    {
        m_out.Erase();
        index.WriteIOTClause(m_out, m_settings, overflow);
        return Read();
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

TEST_CASE("Index_Write_WhenUniqueWithDefaultStorage_WritesColumnsWithPrompt")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_UK", {"ENAME"});
    index.m_bUniqueness = true;
    index.m_Columns[1] = "JOB";

    CHECK(fixture.Text(index) == "PROMPT CREATE INDEX EMP_UK\n"
                                 "CREATE UNIQUE INDEX EMP_UK\n"
                                 "  ON EMP (\n"
                                 "    ENAME,\n"
                                 "    JOB\n"
                                 "  )\n"
                                 "/\n"
                                 "\n");
}

TEST_CASE("Index_Write_WhenTableHasAnotherOwner_QualifiesTheIndex")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_IX", {"ENAME"});
    index.m_strTableOwner = "HR";
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(index) == "CREATE INDEX SCOTT.EMP_IX\n"
                                 "  ON EMP (\n"
                                 "    ENAME\n"
                                 "  )\n"
                                 "/\n"
                                 "\n");

    fixture.Settings().m_ShemaName = true;
    CHECK(fixture.Text(index) == "CREATE INDEX SCOTT.EMP_IX\n"
                                 "  ON HR.EMP (\n"
                                 "    ENAME\n"
                                 "  )\n"
                                 "/\n"
                                 "\n");
}

TEST_CASE("Index_Write_WhenBitmap_WritesBitmapEvenIfUnique")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_JOB_BX", {"JOB"});
    index.m_Type = OraMetaDict::IndexType::Bitmap;
    index.m_bUniqueness = true;
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(index) == "CREATE BITMAP INDEX EMP_JOB_BX\n"
                                 "  ON EMP (\n"
                                 "    JOB\n"
                                 "  )\n"
                                 "/\n"
                                 "\n");

    index.m_Type = OraMetaDict::IndexType::FunctionBasedBitmap;
    CHECK(fixture.Text(index).rfind("CREATE BITMAP INDEX EMP_JOB_BX\n", 0) == 0);
}

TEST_CASE("Index_Write_WhenCluster_WritesOnClusterWithoutColumns")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_CLU_IX", {"DEPTNO"});
    index.m_Type = OraMetaDict::IndexType::Cluster;
    index.m_bUniqueness = true;
    index.m_strTableName = "EMP_CLU";
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(index) == "CREATE INDEX EMP_CLU_IX\n"
                                 "  ON CLUSTER EMP_CLU\n"
                                 "/\n"
                                 "\n");
}

TEST_CASE("Index_Write_WhenFunctionBasedAndReverse_WritesExpressionUnquoted")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_FX", {"UPPER(\"ENAME\")"});
    index.m_Type = OraMetaDict::IndexType::FunctionBased;
    index.m_isExpression[0] = true;
    index.m_Columns[1] = "job";
    index.m_bReverse = true;
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(index) == "CREATE INDEX EMP_FX\n"
                                 "  ON EMP (\n"
                                 "    UPPER(\"ENAME\"),\n"
                                 "    \"job\"\n"
                                 "  )\n"
                                 "  REVERSE\n"
                                 "/\n"
                                 "\n");
}

TEST_CASE("Index_Write_WhenDomain_WritesIndexTypeAndParameters")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_TEXT_IX", {"NOTES"});
    index.m_Type = OraMetaDict::IndexType::Domain;
    index.m_strDomainOwner = "CTXSYS";
    index.m_strDomain = "CONTEXT";
    index.m_strDomainParams = "sync (on commit)";
    index.m_strTablespaceName.Set("INDX");
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(index) == "CREATE INDEX EMP_TEXT_IX\n"
                                 "  ON EMP (\n"
                                 "    NOTES\n"
                                 "  )\n"
                                 "  INDEXTYPE IS CTXSYS.CONTEXT\n"
                                 "    PARAMETERS('sync (on commit)')\n"
                                 "/\n"
                                 "\n");

    index.m_strDomainParams.clear();
    index.m_strDomainOwner = "SCOTT";
    CHECK(fixture.Text(index) == "CREATE INDEX EMP_TEXT_IX\n"
                                 "  ON EMP (\n"
                                 "    NOTES\n"
                                 "  )\n"
                                 "  INDEXTYPE IS CONTEXT\n"
                                 "/\n"
                                 "\n");
}

TEST_CASE("Index_Write_WhenStorageDiffers_WritesStorageAndParallel")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_IX", {"ENAME"});
    index.m_strTablespaceName.Set("INDX");
    index.m_nIniTrans.Set(2);
    index.m_nPctFree.Set(5);
    index.m_nDegree.Set(4);
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(index) == "CREATE INDEX EMP_IX\n"
                                 "  ON EMP (\n"
                                 "    ENAME\n"
                                 "  )\n"
                                 "  TABLESPACE INDX\n"
                                 "  PCTFREE    5\n"
                                 "  PARALLEL (DEGREE 4)\n"
                                 "/\n"
                                 "\n");
}

TEST_CASE("Index_Write_WhenTemporary_LeavesStorageOutButKeepsSubstitution")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_IX", {"ENAME"});
    index.m_bTemporary = true;
    index.m_strTablespaceName.Set("INDX");
    index.m_bIndexCompression = true;
    index.m_nCompressionPrefixLength = 1;
    fixture.Settings().m_GeneratePrompts = false;
    fixture.Settings().m_StorageSubstitutedClause = true;

    CHECK(fixture.Text(index) == "CREATE INDEX EMP_IX\n"
                                 "  ON EMP (\n"
                                 "    ENAME\n"
                                 "  )\n"
                                 "  &emp_ix_st\n"
                                 "/\n"
                                 "\n");
}

TEST_CASE("Index_Write_WhenCompressionPrefixIsTheDefault_WritesCompressAlone")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_IX", {"ENAME"});
    index.m_Columns[1] = "JOB";
    index.m_bIndexCompression = true;
    index.m_nCompressionPrefixLength = 2;
    fixture.Settings().m_GeneratePrompts = false;
    const std::string compressAlone = "CREATE INDEX EMP_IX\n"
                                      "  ON EMP (\n"
                                      "    ENAME,\n"
                                      "    JOB\n"
                                      "  )\n"
                                      "  COMPRESS\n"
                                      "/\n"
                                      "\n";

    CHECK(fixture.Text(index) == compressAlone);

    index.m_bUniqueness = true;
    index.m_nCompressionPrefixLength = 1;
    CHECK(fixture.Text(index) == "CREATE UNIQUE INDEX EMP_IX\n"
                                 "  ON EMP (\n"
                                 "    ENAME,\n"
                                 "    JOB\n"
                                 "  )\n"
                                 "  COMPRESS\n"
                                 "/\n"
                                 "\n");
}

TEST_CASE("Index_Write_WhenCompressionPrefixDiffersOrStorageAlways_WritesThePrefix")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_IX", {"ENAME"});
    index.m_Columns[1] = "JOB";
    index.m_bIndexCompression = true;
    index.m_nCompressionPrefixLength = 1;
    fixture.Settings().m_GeneratePrompts = false;
    const std::string withPrefix = "CREATE INDEX EMP_IX\n"
                                   "  ON EMP (\n"
                                   "    ENAME,\n"
                                   "    JOB\n"
                                   "  )\n"
                                   "  COMPRESS 1\n"
                                   "/\n"
                                   "\n";

    CHECK(fixture.Text(index) == withPrefix);

    index.m_nCompressionPrefixLength = 2;
    fixture.Settings().m_StorageClause = 2;
    CHECK(fixture.Text(index) == "CREATE INDEX EMP_IX\n"
                                 "  ON EMP (\n"
                                 "    ENAME,\n"
                                 "    JOB\n"
                                 "  )\n"
                                 "  COMPRESS 2\n"
                                 "/\n"
                                 "\n");
}

TEST_CASE("Index_Write_WhenLocalPartitions_WritesLocalWithPartitionStorage")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_LX", {"HIREDATE"});
    index.m_PartitioningType = OraMetaDict::PartitioningType::Range;
    index.m_bLocal = true;
    auto first = MakePartition("P2020", "2021");
    first->m_strTablespaceName.Set("TS2020");
    first->m_nPctFree.Set(5);
    index.m_Partitions.push_back(first);
    index.m_Partitions.push_back(MakePartition("PMAX", "MAXVALUE"));
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(index) == "CREATE INDEX EMP_LX\n"
                                 "  ON EMP (\n"
                                 "    HIREDATE\n"
                                 "  )\n"
                                 "  LOCAL (\n"
                                 "    PARTITION P2020\n"
                                 "      TABLESPACE TS2020\n"
                                 "      PCTFREE    5,\n"
                                 "    PARTITION PMAX\n"
                                 "  )\n"
                                 "/\n"
                                 "\n");
}

TEST_CASE("Index_Write_WhenPartitionStorageMatchesTheIndex_LeavesItOut")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_LX", {"HIREDATE"});
    index.m_PartitioningType = OraMetaDict::PartitioningType::Hash;
    index.m_bLocal = true;
    index.m_nPctFree.Set(5);
    auto first = MakePartition("P1", "");
    first->m_nPctFree.Set(5);
    index.m_Partitions.push_back(first);
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(index) == "CREATE INDEX EMP_LX\n"
                                 "  ON EMP (\n"
                                 "    HIREDATE\n"
                                 "  )\n"
                                 "  PCTFREE    5\n"
                                 "  LOCAL (\n"
                                 "    PARTITION P1\n"
                                 "  )\n"
                                 "/\n"
                                 "\n");
}

TEST_CASE("Index_Write_WhenGlobalRange_WritesAlignedHighValues")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_GX", {"SAL"});
    index.m_PartitioningType = OraMetaDict::PartitioningType::Range;
    index.m_PartKeyColumns.emplace_back("SAL");
    index.m_Partitions.push_back(MakePartition("P1", "1000"));
    index.m_Partitions.push_back(MakePartition("PMAX", "MAXVALUE"));
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(index) == "CREATE INDEX EMP_GX\n"
                                 "  ON EMP (\n"
                                 "    SAL\n"
                                 "  )\n"
                                 "  GLOBAL PARTITION BY RANGE (\n"
                                 "    SAL\n"
                                 "  )\n"
                                 "  (\n"
                                 "    PARTITION P1   VALUES LESS THAN (1000),\n"
                                 "    PARTITION PMAX VALUES LESS THAN (MAXVALUE)\n"
                                 "  )\n"
                                 "/\n"
                                 "\n");
}

TEST_CASE("Index_Write_WhenGlobalHash_WritesPartitionsWithoutValues")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_GX", {"EMPNO"});
    index.m_PartitioningType = OraMetaDict::PartitioningType::Hash;
    index.m_PartKeyColumns.emplace_back("EMPNO");
    index.m_Partitions.push_back(MakePartition("H1", ""));
    index.m_Partitions.push_back(MakePartition("H2", ""));
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(index) == "CREATE INDEX EMP_GX\n"
                                 "  ON EMP (\n"
                                 "    EMPNO\n"
                                 "  )\n"
                                 "  GLOBAL PARTITION BY HASH (\n"
                                 "    EMPNO\n"
                                 "  )\n"
                                 "  (\n"
                                 "    PARTITION H1,\n"
                                 "    PARTITION H2\n"
                                 "  )\n"
                                 "/\n"
                                 "\n");
}

TEST_CASE("Index_Write_WhenGlobalList_WritesValues")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_GX", {"DEPTNO"});
    index.m_PartitioningType = OraMetaDict::PartitioningType::List;
    index.m_PartKeyColumns.emplace_back("DEPTNO");
    index.m_Partitions.push_back(MakePartition("P10", "10"));
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(index) == "CREATE INDEX EMP_GX\n"
                                 "  ON EMP (\n"
                                 "    DEPTNO\n"
                                 "  )\n"
                                 "  GLOBAL PARTITION BY LIST (DEPTNO)\n"
                                 "  (\n"
                                 "    PARTITION P10 VALUES (10)\n"
                                 "  )\n"
                                 "/\n"
                                 "\n");

    index.m_PartKeyColumns.clear();
    CHECK(fixture.Text(index) == "CREATE INDEX EMP_GX\n"
                                 "  ON EMP (\n"
                                 "    DEPTNO\n"
                                 "  )\n"
                                 "  GLOBAL PARTITION BY LIST (\"\")\n"
                                 "  (\n"
                                 "    PARTITION P10 VALUES (10)\n"
                                 "  )\n"
                                 "/\n"
                                 "\n");
}

TEST_CASE("Index_Write_WhenPartitionNameIsQuoted_AlignsValuesOnTheWrittenLength")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_GX", {"SAL"});
    index.m_PartitioningType = OraMetaDict::PartitioningType::Range;
    index.m_PartKeyColumns.emplace_back("SAL");
    index.m_Partitions.push_back(MakePartition("p_Low", "1000"));
    index.m_Partitions.push_back(MakePartition("PMAX", "MAXVALUE"));
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(index) == "CREATE INDEX EMP_GX\n"
                                 "  ON EMP (\n"
                                 "    SAL\n"
                                 "  )\n"
                                 "  GLOBAL PARTITION BY RANGE (\n"
                                 "    SAL\n"
                                 "  )\n"
                                 "  (\n"
                                 "    PARTITION \"p_Low\" VALUES LESS THAN (1000),\n"
                                 "    PARTITION PMAX    VALUES LESS THAN (MAXVALUE)\n"
                                 "  )\n"
                                 "/\n"
                                 "\n");
}

TEST_CASE("Index_Write_WhenSubpartitionNameIsQuoted_AlignsValuesOnTheWrittenLength")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_GX", {"SAL"});
    index.m_PartitioningType = OraMetaDict::PartitioningType::Range;
    index.m_subpartitioningType = OraMetaDict::PartitioningType::List;
    index.m_PartKeyColumns.emplace_back("SAL");
    auto partition = MakePartition("P1", "1000");
    partition->m_subpartitions.push_back(MakePartition("s_East", "'E'"));
    partition->m_subpartitions.push_back(MakePartition("SP2", "'W'"));
    index.m_Partitions.push_back(partition);
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(index) == "CREATE INDEX EMP_GX\n"
                                 "  ON EMP (\n"
                                 "    SAL\n"
                                 "  )\n"
                                 "  GLOBAL PARTITION BY RANGE (\n"
                                 "    SAL\n"
                                 "  )\n"
                                 "  (\n"
                                 "    PARTITION P1 VALUES LESS THAN (1000)\n"
                                 "      (\n"
                                 "        SUBPARTITION \"s_East\" VALUES ('E'),\n"
                                 "        SUBPARTITION SP2      VALUES ('W')\n"
                                 "      )\n"
                                 "  )\n"
                                 "/\n"
                                 "\n");
}

TEST_CASE("Index_Write_WhenLocalSubpartitions_WritesSubpartitionsWithTablespace")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_LX", {"HIREDATE"});
    index.m_PartitioningType = OraMetaDict::PartitioningType::Range;
    index.m_subpartitioningType = OraMetaDict::PartitioningType::Hash;
    index.m_bLocal = true;
    auto partition = MakePartition("P2020", "2021");
    auto first = MakePartition("SP1", "");
    first->m_strTablespaceName.Set("TS1");
    partition->m_subpartitions.push_back(first);
    partition->m_subpartitions.push_back(MakePartition("SP2", ""));
    index.m_Partitions.push_back(partition);
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(index) == "CREATE INDEX EMP_LX\n"
                                 "  ON EMP (\n"
                                 "    HIREDATE\n"
                                 "  )\n"
                                 "  LOCAL (\n"
                                 "    PARTITION P2020\n"
                                 "      (\n"
                                 "        SUBPARTITION SP1 TABLESPACE TS1,\n"
                                 "        SUBPARTITION SP2\n"
                                 "      )\n"
                                 "  )\n"
                                 "/\n"
                                 "\n");
}

TEST_CASE("Index_Write_WhenSubpartitionTablespaceIsTheOwnerDefault_LeavesItOutUnlessAsked")
{
    IndexFixture fixture;
    fixture.Dict().CreateUser("SCOTT").m_strDefTablespace = "USERS";
    Index& index = fixture.AddIndex("EMP_GX", {"HIREDATE"});
    index.m_PartitioningType = OraMetaDict::PartitioningType::Range;
    index.m_subpartitioningType = OraMetaDict::PartitioningType::List;
    index.m_PartKeyColumns.emplace_back("HIREDATE");
    auto partition = MakePartition("P1", "2021");
    auto first = MakePartition("SP10", "10");
    first->m_strTablespaceName.Set("USERS");
    partition->m_subpartitions.push_back(first);
    partition->m_subpartitions.push_back(MakePartition("SP2", "20"));
    index.m_Partitions.push_back(partition);
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(index) == "CREATE INDEX EMP_GX\n"
                                 "  ON EMP (\n"
                                 "    HIREDATE\n"
                                 "  )\n"
                                 "  GLOBAL PARTITION BY RANGE (\n"
                                 "    HIREDATE\n"
                                 "  )\n"
                                 "  (\n"
                                 "    PARTITION P1 VALUES LESS THAN (2021)\n"
                                 "      (\n"
                                 "        SUBPARTITION SP10 VALUES (10),\n"
                                 "        SUBPARTITION SP2  VALUES (20)\n"
                                 "      )\n"
                                 "  )\n"
                                 "/\n"
                                 "\n");

    fixture.Settings().m_AlwaysPutTablespace = true;
    CHECK(fixture.Text(index).find("SUBPARTITION SP10 VALUES (10) TABLESPACE USERS,\n") != std::string::npos);
}

TEST_CASE("Index_WriteIOTClause_WhenNotPartitionedWithOverflow_WritesThresholdAndOverflowStorage")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_PK", {"EMPNO"});
    index.m_Type = OraMetaDict::IndexType::IotTop;
    index.m_strTablespaceName.Set("INDX");
    index.m_IOTOverflow_PCTThreshold = 20;
    index.m_IOTOverflow_Storage.m_strTablespaceName.Set("OVF");

    CHECK(fixture.IotText(index, true) == "  TABLESPACE INDX\n"
                                          "PCTTHRESHOLD  20\n"
                                          "OVERFLOW \n"
                                          "  TABLESPACE OVF\n");
}

TEST_CASE("Index_WriteIOTClause_WhenThresholdIsTheDefault_LeavesItOutUnlessStorageAlways")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_PK", {"EMPNO"});
    index.m_Type = OraMetaDict::IndexType::IotTop;
    index.m_IOTOverflow_PCTThreshold = 50;

    CHECK(fixture.IotText(index, true) == "OVERFLOW \n");
    CHECK(fixture.IotText(index, false).empty());

    fixture.Settings().m_StorageClause = 2;
    CHECK(fixture.IotText(index, true) == "PCTTHRESHOLD  50\n"
                                          "OVERFLOW \n");
}

TEST_CASE("Index_WriteIOTClause_WhenNotPartitionedAndCompressed_WritesCompressAfterStorage")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_PK", {"EMPNO"});
    index.m_Columns[1] = "ENAME";
    index.m_Type = OraMetaDict::IndexType::IotTop;
    index.m_strTablespaceName.Set("INDX");
    index.m_bIndexCompression = true;
    index.m_nCompressionPrefixLength = 1;
    index.m_IOTOverflow_PCTThreshold = 50;

    CHECK(fixture.IotText(index, true) == "  TABLESPACE INDX\n"
                                          "  COMPRESS 1\n"
                                          "OVERFLOW \n");
}

TEST_CASE("Index_WriteIOTClause_WhenPartitioned_WritesCompressOverflowAndPartitions")
{
    IndexFixture fixture;
    Index& index = fixture.AddIndex("EMP_PK", {"EMPNO"});
    index.m_Type = OraMetaDict::IndexType::IotTop;
    index.m_bLocal = true;
    index.m_bIndexCompression = true;
    index.m_nCompressionPrefixLength = 1;
    index.m_IOTOverflow_PCTThreshold = 50;
    index.m_IOTOverflowPartitionDefaultStrorage.m_strTablespaceName.Set("OVF");
    index.m_PartitioningType = OraMetaDict::PartitioningType::Range;
    index.m_PartKeyColumns.emplace_back("EMPNO");
    index.m_Partitions.push_back(MakePartition("P1", "1000"));
    index.m_Partitions.push_back(MakePartition("PMAX", "MAXVALUE"));
    auto firstOverflow = std::make_shared<TableStorage>();
    firstOverflow->m_strTablespaceName.Set("OVF1");
    index.m_IOTOverflowPartitions.push_back(firstOverflow);
    index.m_IOTOverflowPartitions.push_back(std::make_shared<TableStorage>());

    CHECK(fixture.IotText(index, true) == "  COMPRESS\n"
                                          "OVERFLOW \n"
                                          "  TABLESPACE OVF\n"
                                          "PARTITION BY RANGE (\n"
                                          "  EMPNO\n"
                                          ")\n"
                                          "(\n"
                                          "  PARTITION P1   VALUES LESS THAN (1000)\n"
                                          "  OVERFLOW\n"
                                          "    TABLESPACE OVF1,\n"
                                          "  PARTITION PMAX VALUES LESS THAN (MAXVALUE)\n"
                                          ")\n");
}

TEST_CASE("Index_Properties_WhenCreated_HasNormalTypeAndNoPartitioning")
{
    IndexFixture fixture;
    const Index& index = fixture.AddIndex("EMP_IX", {"ENAME"});

    CHECK(index.m_Type == OraMetaDict::IndexType::Normal);
    CHECK(index.m_PartitioningType == OraMetaDict::PartitioningType::None);
    CHECK(index.m_subpartitioningType == OraMetaDict::PartitioningType::None);
    CHECK(index.m_IOTOverflow_PCTThreshold == 0);
    CHECK(index.m_nCompressionPrefixLength == -1);
    CHECK_FALSE(index.IsGenerated());
    CHECK_FALSE(index.IsGrantable());
    CHECK(std::string(index.GetTypeStr()) == "INDEX");
}
