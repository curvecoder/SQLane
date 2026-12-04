// MetaCluster: the CREATE CLUSTER statement of an index or hash cluster, its key columns, size, hash
// keys, storage and cache, followed by its cluster indexes.
#include "MetaDictionary/MetaCluster.h"
#include "MetaDictionary/MetaColumn.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/TextOutput.h"
#include "ShippedLanguages.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
#include <string>

using OraMetaDict::Cluster;
using OraMetaDict::Column;
using OraMetaDict::Dictionary;
using OraMetaDict::Index;
using OraMetaDict::TextOutputInMEM;
using OraMetaDict::WriteSettings;

namespace {

class ClusterFixture {
public:
    ClusterFixture()
    {
        m_settings.m_GeneratePrompts = false;
        m_settings.m_SQLPlusCompatibility = false;
    }

    WriteSettings& Settings() { return m_settings; }
    Dictionary& Dict() { return m_dict; }

    Cluster& AddCluster(const char* name)
    {
        Cluster& cluster = m_dict.CreateCluster("SCOTT", name);
        cluster.SetOwner("SCOTT");
        cluster.SetName(name);
        AddColumn(cluster, "DEPTNO", "NUMBER").m_nDataPrecision = 2;
        AddColumn(cluster, "LOC", "VARCHAR2").m_nDataLength = 13;
        return cluster;
    }

    static Column& AddColumn(Cluster& cluster, const char* name, const char* type)
    {
        auto column = std::make_shared<Column>();
        column->m_strColumnName = name;
        column->m_strDataType = type;
        const int rank = static_cast<int>(cluster.m_Columns.size());
        cluster.m_Columns[rank] = column;
        return *column;
    }

    Index& AddIndex(Cluster& cluster, const char* name)
    {
        Index& index = m_dict.CreateIndex("SCOTT", name);
        index.SetOwner("SCOTT");
        index.SetName(name);
        index.m_Type = OraMetaDict::IndexType::Cluster;
        index.m_strTableOwner = "SCOTT";
        index.m_strTableName = cluster.Name();
        cluster.m_setIndexes.insert(std::string("SCOTT.") + name);
        return index;
    }

    std::string Text(const Cluster& cluster)
    {
        m_out.Erase();
        const int headerLines = cluster.Write(m_out, m_settings);
        CHECK(headerLines == 0);
        return {m_out.GetData(), static_cast<std::size_t>(m_out.GetLength())};
    }

private:
    ShippedLanguages m_languages;
    TextOutputInMEM m_out{false};
    WriteSettings m_settings;
    Dictionary m_dict;
};

} // namespace

TEST_CASE("Cluster_GetTypeStr_WhenCalled_ReturnsGrantableCluster")
{
    ClusterFixture fixture;
    const Cluster& cluster = fixture.AddCluster("EMP_DEPT");

    CHECK(std::string(cluster.GetTypeStr()) == "CLUSTER");
    CHECK(cluster.IsGrantable());
    CHECK_FALSE(cluster.IsCode());
}

TEST_CASE("Cluster_Write_WhenIndexCluster_WritesKeyColumnsAndSize")
{
    ClusterFixture fixture;
    Cluster& cluster = fixture.AddCluster("EMP_DEPT");
    cluster.m_strSize = "512";

    CHECK(fixture.Text(cluster) == "CREATE\n"
                                   "CLUSTER EMP_DEPT (\n"
                                   "  DEPTNO NUMBER(2,0),\n"
                                   "  LOC VARCHAR2(13)\n"
                                   ")\n"
                                   "  SIZE 512\n"
                                   "/\n"
                                   "\n");
}

TEST_CASE("Cluster_Write_WhenHashCluster_WritesHashKeysAndExpression")
{
    ClusterFixture fixture;
    Cluster& cluster = fixture.AddCluster("EMP_DEPT");
    cluster.m_bIsHash = true;
    cluster.m_strHashKeys = "100";
    cluster.m_strHashExpression = "MOD(deptno, 100)";

    CHECK(fixture.Text(cluster) == "CREATE\n"
                                   "CLUSTER EMP_DEPT (\n"
                                   "  DEPTNO NUMBER(2,0),\n"
                                   "  LOC VARCHAR2(13)\n"
                                   ")\n"
                                   "  HASHKEYS 100\n"
                                   "  HASH IS MOD(deptno, 100)\n"
                                   "/\n"
                                   "\n");
}

TEST_CASE("Cluster_Write_WhenHashClusterHasNoExpression_WritesHashKeysOnly")
{
    ClusterFixture fixture;
    Cluster& cluster = fixture.AddCluster("EMP_DEPT");
    cluster.m_bIsHash = true;
    cluster.m_strHashKeys = "100";

    CHECK(fixture.Text(cluster).find("  HASHKEYS 100\n/\n") != std::string::npos);
}

TEST_CASE("Cluster_Write_WhenPromptsSQLPlusAndSchema_WritesOneHeaderLine")
{
    ClusterFixture fixture;
    fixture.Settings().m_GeneratePrompts = true;
    fixture.Settings().m_SQLPlusCompatibility = true;
    fixture.Settings().m_ShemaName = true;
    const Cluster& cluster = fixture.AddCluster("EMP_DEPT");

    CHECK(fixture.Text(cluster) == "PROMPT CREATE CLUSTER SCOTT.EMP_DEPT\n"
                                   "CREATE CLUSTER SCOTT.EMP_DEPT (\n"
                                   "  DEPTNO NUMBER(2,0),\n"
                                   "  LOC VARCHAR2(13)\n"
                                   ")\n"
                                   "/\n"
                                   "\n");
}

TEST_CASE("Cluster_Write_WhenStorageDiffersAndCache_WritesStorageThenCache")
{
    ClusterFixture fixture;
    Cluster& cluster = fixture.AddCluster("EMP_DEPT");
    cluster.m_strTablespaceName.Set("USERS");
    cluster.m_nPctFree.Set(20);
    cluster.m_bCache = true;

    CHECK(fixture.Text(cluster) == "CREATE\n"
                                   "CLUSTER EMP_DEPT (\n"
                                   "  DEPTNO NUMBER(2,0),\n"
                                   "  LOC VARCHAR2(13)\n"
                                   ")\n"
                                   "  TABLESPACE USERS\n"
                                   "  PCTFREE   20\n"
                                   "  CACHE\n"
                                   "/\n"
                                   "\n");
}

TEST_CASE("Cluster_Write_WhenStorageIsDisabled_LeavesTheStorageOut")
{
    ClusterFixture fixture;
    fixture.Settings().m_StorageClause = 0;
    Cluster& cluster = fixture.AddCluster("EMP_DEPT");
    cluster.m_strTablespaceName.Set("USERS");
    cluster.m_nPctFree.Set(20);

    CHECK(fixture.Text(cluster) == "CREATE\n"
                                   "CLUSTER EMP_DEPT (\n"
                                   "  DEPTNO NUMBER(2,0),\n"
                                   "  LOC VARCHAR2(13)\n"
                                   ")\n"
                                   "/\n"
                                   "\n");
}

TEST_CASE("Cluster_Write_WhenClusterHasIndexes_WritesThemAfterTheCluster")
{
    ClusterFixture fixture;
    Cluster& cluster = fixture.AddCluster("EMP_DEPT");
    fixture.AddIndex(cluster, "EMP_DEPT_IX");

    CHECK(fixture.Text(cluster) == "CREATE\n"
                                   "CLUSTER EMP_DEPT (\n"
                                   "  DEPTNO NUMBER(2,0),\n"
                                   "  LOC VARCHAR2(13)\n"
                                   ")\n"
                                   "/\n"
                                   "\n"
                                   "CREATE INDEX EMP_DEPT_IX\n"
                                   "  ON CLUSTER EMP_DEPT\n"
                                   "/\n"
                                   "\n");
}
