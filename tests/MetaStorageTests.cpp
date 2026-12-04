// MetaStorage: the base of the schema objects (owner, name, dictionary, grants), the users and tablespaces,
// and the storage clauses of tablespaces, tables, indexes and partitions, written only where they differ from
// the defaults.
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaGrant.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/TextOutput.h"
#include "ShippedLanguages.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <string>

using OraMetaDict::Dictionary;
using OraMetaDict::IndexStorage;
using OraMetaDict::Storage;
using OraMetaDict::TableStorage;
using OraMetaDict::TextOutputInMEM;
using OraMetaDict::Variable;
using OraMetaDict::WriteSettings;

namespace {

constexpr int unlimitedExtents = 2147483645;

void SetOwnerAndName(OraMetaDict::DbObject& object, OraMetaDict::ObjectName name)
{
    object.SetOwner(std::string(name.owner));
    object.SetName(std::string(name.name));
}

class StorageFixture {
public:
    TextOutputInMEM& Out() { return m_out; }
    WriteSettings& Settings() { return m_settings; }
    Dictionary& Dict() { return m_dict; }

    [[nodiscard]] std::string Text() const
    {
        return {m_out.GetData(), static_cast<std::size_t>(m_out.GetLength())};
    }

    std::string StorageText(const Storage& storage, const Storage& defaults)
    {
        m_out.Erase();
        storage.WriteStorage(m_out, defaults, m_settings);
        return Text();
    }

    std::string TableStorageText(const TableStorage& storage, const TableStorage& defaults)
    {
        m_out.Erase();
        storage.WriteStorage(m_out, defaults, m_settings);
        return Text();
    }

    std::string ParallelText(const TableStorage& storage, const TableStorage& defaults)
    {
        m_out.Erase();
        storage.WriteParallel(m_out, defaults, m_settings);
        return Text();
    }

    std::string TablespaceText(const Storage& storage)
    {
        m_out.Erase();
        storage.WriteTablespace(m_out);
        return Text();
    }

private:
    ShippedLanguages m_languages;
    TextOutputInMEM m_out{false};
    WriteSettings m_settings;
    Dictionary m_dict;
};

Storage ExtentStorage()
{
    Storage storage;
    storage.m_nInitialExtent.Set(65536);
    storage.m_nNextExtent.Set(131072);
    storage.m_nMinExtents.Set(1);
    storage.m_nMaxExtents.Set(unlimitedExtents);
    storage.m_nPctIncrease.Set(0);
    return storage;
}

TableStorage SampleTableStorage()
{
    TableStorage storage;
    storage.m_strTablespaceName.Set("DATA_TS");
    storage.m_nPctFree.Set(10);
    storage.m_nIniTrans.Set(2);
    storage.m_nInitialExtent.Set(65536);
    storage.m_nFreeLists.Set(1);
    storage.m_strBufferPool.Set("KEEP");
    storage.m_bLogging.Set(false);
    storage.m_bCompression.Set(true);
    storage.m_strCompressFor.Set("BASIC");
    storage.m_nDegree.Set(4);
    return storage;
}

} // namespace

TEST_CASE("Variable_WhenCreated_IsNull")
{
    const Variable<int> value;

    CHECK(value.IsNull());
    CHECK_FALSE(value.IsDefault());
    CHECK(value.GetValue() == 0);
}

TEST_CASE("Variable_WhenSet_HoldsValueAndIsNotDefault")
{
    Variable<int> value;
    value.Set(7);

    CHECK_FALSE(value.IsNull());
    CHECK_FALSE(value.IsDefault());
    CHECK(value.GetValue() == 7);
}

TEST_CASE("Variable_WhenSetAsDefault_IsDefault")
{
    Variable<int> value;
    value.SetDefault(7);

    CHECK(value.IsDefault());
    CHECK(value.GetValue() == 7);
}

TEST_CASE("Variable_WhenNullMarkedDefault_IsNoLongerNull")
{
    Variable<int> value;
    value.SetDefault();

    CHECK_FALSE(value.IsNull());
    CHECK(value.IsDefault());
}

TEST_CASE("Variable_WhenSetNull_IsNull")
{
    Variable<int> value;
    value.Set(7);
    value.SetNull();

    CHECK(value.IsNull());
}

TEST_CASE("Variable_SetIfNotNull_WhenOtherIsNull_KeepsValue")
{
    Variable<int> value;
    value.Set(7);
    const Variable<int> other;
    value.SetIfNotNull(other);

    CHECK(value.GetValue() == 7);
}

TEST_CASE("Variable_SetIfNotNull_WhenOtherHasValue_CopiesValueAndStatus")
{
    Variable<int> value;
    value.Set(7);
    Variable<int> other;
    other.SetDefault(3);
    value.SetIfNotNull(other);

    CHECK(value.GetValue() == 3);
    CHECK(value.IsDefault());
}

TEST_CASE("Variable_IsPrintable_WhenNull_ReturnsFalseEvenIfForced")
{
    const Variable<int> value;

    CHECK_FALSE(value.IsPrintable(true, nullptr));
}

TEST_CASE("Variable_IsPrintable_WhenEqualToOther_ReturnsFalseUnlessForced")
{
    Variable<int> value;
    value.Set(7);
    Variable<int> other;
    other.Set(7);

    CHECK_FALSE(value.IsPrintable(false, &other));
    CHECK(value.IsPrintable(true, &other));
}

TEST_CASE("Variable_IsPrintable_WhenOtherDiffersOrIsMissing_ReturnsTrue")
{
    Variable<int> value;
    value.Set(7);
    Variable<int> other;
    other.Set(8);
    const Variable<int> nullOther;

    CHECK(value.IsPrintable(false, &other));
    CHECK(value.IsPrintable(false, &nullOther));
    CHECK(value.IsPrintable(false, nullptr));
}

TEST_CASE("Variable_NotEqual_ComparesNullityThenValue")
{
    Variable<int> seven;
    seven.Set(7);
    Variable<int> otherSeven;
    otherSeven.Set(7);
    Variable<int> eight;
    eight.Set(8);
    const Variable<int> null;
    const Variable<int> otherNull;

    CHECK_FALSE(seven != otherSeven);
    CHECK(seven != eight);
    CHECK(seven != null);
    CHECK(null != seven);
    CHECK_FALSE(null != otherNull);
}

TEST_CASE("WriteTablespace_WhenTablespaceIsSet_WritesTablespaceLine")
{
    StorageFixture fixture;
    Storage storage;
    storage.m_strTablespaceName.Set("DATA_TS");

    CHECK(fixture.TablespaceText(storage) == "TABLESPACE DATA_TS\n");
}

TEST_CASE("WriteTablespace_WhenTablespaceIsNull_WritesNothing")
{
    StorageFixture fixture;
    const Storage storage;

    CHECK(fixture.TablespaceText(storage).empty());
}

TEST_CASE("Storage_WriteStorage_WhenValuesDifferFromDefaults_WritesExtentLines")
{
    StorageFixture fixture;
    const Storage defaults;

    CHECK(fixture.StorageText(ExtentStorage(), defaults) == "INITIAL      64 K\n"
                                                            "NEXT        128 K\n"
                                                            "MINEXTENTS    1\n"
                                                            "MAXEXTENTS    UNLIMITED\n"
                                                            "PCTINCREASE   0\n");
}

TEST_CASE("Storage_WriteStorage_WhenMaxExtentsIsBelowUnlimited_WritesItsValue")
{
    StorageFixture fixture;
    Storage storage;
    storage.m_nMaxExtents.Set(121);
    const Storage defaults;

    CHECK(fixture.StorageText(storage, defaults) == "MAXEXTENTS  121\n");
}

TEST_CASE("Storage_WriteStorage_WhenValuesEqualDefaults_WritesNothingUnlessAlways")
{
    StorageFixture fixture;
    const Storage storage = ExtentStorage();
    const Storage defaults = ExtentStorage();

    CHECK(fixture.StorageText(storage, defaults).empty());
    fixture.Settings().m_StorageClause = 2;
    CHECK(fixture.StorageText(storage, defaults).size() > 1);
}

TEST_CASE("Storage_WriteStorage_WhenStorageClauseIsDisabled_WritesNothing")
{
    StorageFixture fixture;
    fixture.Settings().m_StorageClause = 0;
    const Storage defaults;

    CHECK(fixture.StorageText(ExtentStorage(), defaults).empty());
}

TEST_CASE("Storage_CopyNotNulls_WhenOtherHasValues_CopiesOnlyThose")
{
    Storage storage;
    storage.m_nInitialExtent.Set(1024);
    storage.m_nNextExtent.Set(2048);
    Storage other;
    other.m_nNextExtent.Set(4096);
    other.m_strTablespaceName.Set("DATA_TS");
    other.m_bLogging.Set(true);
    other.m_bCompression.Set(false);
    other.m_strCompressFor.Set("BASIC");
    storage.CopyNotNulls(other);

    CHECK(storage.m_nInitialExtent.GetValue() == 1024);
    CHECK(storage.m_nNextExtent.GetValue() == 4096);
    CHECK(storage.m_strTablespaceName.GetValue() == "DATA_TS");
    CHECK(storage.m_bLogging.GetValue());
    CHECK_FALSE(storage.m_bCompression.IsNull());
    CHECK(storage.m_strCompressFor.GetValue() == "BASIC");
    CHECK(storage.m_nMinExtents.IsNull());
}

TEST_CASE("WriteParallel_WhenDegreeOnly_WritesDegree")
{
    StorageFixture fixture;
    TableStorage storage;
    storage.m_nDegree.Set(4);
    const TableStorage defaults;

    CHECK(fixture.ParallelText(storage, defaults) == "PARALLEL (DEGREE 4)\n");
}

TEST_CASE("WriteParallel_WhenDegreeAndInstances_WritesBoth")
{
    StorageFixture fixture;
    TableStorage storage;
    storage.m_nDegree.Set(4);
    storage.m_nInstances.Set(2);
    const TableStorage defaults;

    CHECK(fixture.ParallelText(storage, defaults) == "PARALLEL (DEGREE 4 INSTANCES 2)\n");
}

TEST_CASE("WriteParallel_WhenInstancesOnly_WritesInstances")
{
    StorageFixture fixture;
    TableStorage storage;
    storage.m_nInstances.Set(2);
    const TableStorage defaults;

    CHECK(fixture.ParallelText(storage, defaults) == "PARALLEL (INSTANCES 2)\n");
}

TEST_CASE("WriteParallel_WhenEqualToDefaults_WritesNothing")
{
    StorageFixture fixture;
    TableStorage storage;
    storage.m_nDegree.Set(1);
    TableStorage defaults;
    defaults.m_nDegree.Set(1);

    CHECK(fixture.ParallelText(storage, defaults).empty());
}

TEST_CASE("TableStorage_WriteStorage_WhenValuesDifferFromDefaults_WritesFullClause")
{
    StorageFixture fixture;
    const TableStorage defaults;

    CHECK(fixture.TableStorageText(SampleTableStorage(), defaults) == "TABLESPACE DATA_TS\n"
                                                                      "PCTFREE   10\n"
                                                                      "INITRANS   2\n"
                                                                      "STORAGE (\n"
                                                                      "  INITIAL      64 K\n"
                                                                      "  FREELISTS     1\n"
                                                                      "  BUFFER_POOL   KEEP\n"
                                                                      ")\n"
                                                                      "NOLOGGING\n"
                                                                      "COMPRESS BASIC\n"
                                                                      "PARALLEL (DEGREE 4)\n");
}

TEST_CASE("TableStorage_WriteStorage_WhenOtherValuesDiffer_WritesTheirLines")
{
    StorageFixture fixture;
    TableStorage storage;
    storage.m_nPctUsed.Set(40);
    storage.m_nMaxTrans.Set(255);
    storage.m_nFreeListGroups.Set(2);
    storage.m_bLogging.Set(true);
    storage.m_bCompression.Set(false);
    const TableStorage defaults;

    CHECK(fixture.TableStorageText(storage, defaults) == "PCTUSED   40\n"
                                                         "MAXTRANS 255\n"
                                                         "STORAGE (\n"
                                                         "  FREELIST GROUPS 2\n"
                                                         ")\n"
                                                         "LOGGING\n"
                                                         "NOCOMPRESS\n");
}

TEST_CASE("TableStorage_WriteStorage_WhenIndented_IndentsEveryLine")
{
    StorageFixture fixture;
    TableStorage storage;
    storage.m_nPctFree.Set(5);
    storage.m_nInitialExtent.Set(65536);
    const TableStorage defaults;
    fixture.Out().SetIndent(4);

    CHECK(fixture.TableStorageText(storage, defaults) == "    PCTFREE    5\n"
                                                         "    STORAGE (\n"
                                                         "      INITIAL      64 K\n"
                                                         "    )\n");
}

TEST_CASE("TableStorage_WriteStorage_WhenStorageIsDisabled_WritesTablespaceOnlyIfAlwaysPut")
{
    StorageFixture fixture;
    fixture.Settings().m_StorageClause = 0;
    const TableStorage defaults;

    CHECK(fixture.TableStorageText(SampleTableStorage(), defaults).empty());
    fixture.Settings().m_AlwaysPutTablespace = true;
    CHECK(fixture.TableStorageText(SampleTableStorage(), defaults) == "TABLESPACE DATA_TS\n");
}

TEST_CASE("TableStorage_WriteStorage_WhenTablespaceIsDefaultButAlwaysPut_WritesIt")
{
    StorageFixture fixture;
    TableStorage storage;
    storage.m_strTablespaceName.Set("DATA_TS");
    TableStorage defaults;
    defaults.m_strTablespaceName.Set("DATA_TS");

    CHECK(fixture.TableStorageText(storage, defaults).empty());
    fixture.Settings().m_AlwaysPutTablespace = true;
    CHECK(fixture.TableStorageText(storage, defaults) == "TABLESPACE DATA_TS\n");
}

TEST_CASE("TableStorage_CopyNotNulls_WhenOtherHasValues_CopiesOnlyThose")
{
    TableStorage storage;
    storage.m_nPctFree.Set(5);
    storage.m_nPctUsed.Set(50);
    TableStorage other;
    other.m_nPctUsed.Set(60);
    other.m_nInitialExtent.Set(1024);
    other.m_nFreeLists.Set(2);
    other.m_nFreeListGroups.Set(3);
    other.m_nIniTrans.Set(4);
    other.m_nMaxTrans.Set(5);
    other.m_nDegree.Set(6);
    other.m_nInstances.Set(7);
    other.m_strBufferPool.Set("KEEP");
    storage.CopyNotNulls(other);

    CHECK(storage.m_nPctFree.GetValue() == 5);
    CHECK(storage.m_nPctUsed.GetValue() == 60);
    CHECK(storage.m_nInitialExtent.GetValue() == 1024);
    CHECK(storage.m_nFreeLists.GetValue() == 2);
    CHECK(storage.m_nFreeListGroups.GetValue() == 3);
    CHECK(storage.m_nIniTrans.GetValue() == 4);
    CHECK(storage.m_nMaxTrans.GetValue() == 5);
    CHECK(storage.m_nDegree.GetValue() == 6);
    CHECK(storage.m_nInstances.GetValue() == 7);
    CHECK(storage.m_strBufferPool.GetValue() == "KEEP");
}

TEST_CASE("BuildDefault_WhenUserAndTablespaceAreLoaded_TakesTheirStorageAndDefaultTablespace")
{
    Dictionary dict;
    dict.CreateTablespace("DATA_TS").m_nInitialExtent.Set(65536);
    dict.CreateUser("SCOTT").m_strDefTablespace = "USERS_TS";
    OraMetaDict::User object(dict);
    SetOwnerAndName(object, {"SCOTT", "EMP"});

    const TableStorage storage = TableStorage::BuildDefault(object, "DATA_TS");

    CHECK(storage.m_nPctFree.GetValue() == 10);
    CHECK(storage.m_nPctFree.IsDefault());
    CHECK(storage.m_nPctUsed.GetValue() == 40);
    CHECK(storage.m_nFreeLists.GetValue() == 1);
    CHECK(storage.m_nFreeListGroups.GetValue() == 1);
    CHECK(storage.m_nIniTrans.GetValue() == 1);
    CHECK(storage.m_nMaxTrans.GetValue() == 255);
    CHECK(storage.m_nDegree.GetValue() == 1);
    CHECK(storage.m_nInstances.GetValue() == 1);
    CHECK(storage.m_strBufferPool.GetValue() == "DEFAULT");
    CHECK(storage.m_nInitialExtent.GetValue() == 65536);
    CHECK(storage.m_strTablespaceName.GetValue() == "USERS_TS");
}

TEST_CASE("BuildDefault_WhenUserAndTablespaceAreMissing_KeepsOnlyTheFixedDefaults")
{
    Dictionary dict;
    OraMetaDict::User object(dict);
    SetOwnerAndName(object, {"SCOTT", "EMP"});

    const TableStorage storage = TableStorage::BuildDefault(object, "DATA_TS");

    CHECK(storage.m_nPctFree.GetValue() == 10);
    CHECK(storage.m_nInitialExtent.IsNull());
    CHECK(storage.m_strTablespaceName.IsNull());
}

TEST_CASE("isDefaultTablespace_WhenTablespaceIsTheOwnersDefault_ReturnsTrue")
{
    Dictionary dict;
    dict.CreateUser("SCOTT").m_strDefTablespace = "USERS_TS";
    OraMetaDict::User object(dict);
    SetOwnerAndName(object, {"SCOTT", "EMP"});

    CHECK(OraMetaDict::isDefaultTablespace(object, "USERS_TS"));
    CHECK_FALSE(OraMetaDict::isDefaultTablespace(object, "DATA_TS"));
}

TEST_CASE("isDefaultTablespace_WhenOwnerIsNotLoaded_ReturnsFalse")
{
    Dictionary dict;
    OraMetaDict::User object(dict);
    SetOwnerAndName(object, {"SCOTT", "EMP"});

    CHECK_FALSE(OraMetaDict::isDefaultTablespace(object, "USERS_TS"));
}

TEST_CASE("IndexStorage_WhenCreated_HasNoCompressionPrefixLength")
{
    const IndexStorage storage;

    CHECK(storage.m_nCompressionPrefixLength == -1);
}

TEST_CASE("Partition_WhenCreated_HasNoNameNorSubpartitions")
{
    const OraMetaDict::Partition partition;

    CHECK(partition.m_strName.empty());
    CHECK(partition.m_strHighValue.empty());
    CHECK(partition.m_subpartitions.empty());
}

TEST_CASE("User_WhenCreated_IsTypedUserAndWritesNothing")
{
    StorageFixture fixture;
    const OraMetaDict::User& user = fixture.Dict().CreateUser("SCOTT");

    CHECK(std::string(user.GetTypeStr()) == "USER");
    CHECK(user.Write(fixture.Out(), fixture.Settings()) == 0);
    CHECK(fixture.Text().empty());
    CHECK(&user.GetDictionary() == &fixture.Dict());
}

TEST_CASE("Tablespace_WhenCreated_IsTypedTablespaceAndWritesNothing")
{
    StorageFixture fixture;
    const OraMetaDict::Tablespace& tablespace = fixture.Dict().CreateTablespace("DATA_TS");

    CHECK(std::string(tablespace.GetTypeStr()) == "TABLESPACE");
    CHECK(tablespace.Write(fixture.Out(), fixture.Settings()) == 0);
    CHECK(fixture.Text().empty());
}

TEST_CASE("DbObject_WhenCreated_HasDefaultTraits")
{
    StorageFixture fixture;
    OraMetaDict::User user(fixture.Dict());
    SetOwnerAndName(user, {"SCOTT", "EMP"});

    CHECK(std::string(user.GetOwner()) == "SCOTT");
    CHECK(std::string(user.GetName()) == "EMP");
    CHECK_FALSE(user.IsCode());
    CHECK_FALSE(user.IsLight());
    CHECK_FALSE(user.IsGrantable());
    CHECK_FALSE(user.IsGenerated());
    CHECK(std::string(user.GetDefExt()) == "sql");
}

TEST_CASE("WriteGrants_WhenOwnerHasGrantsOnObject_WritesThem")
{
    StorageFixture fixture;
    OraMetaDict::Grant& grant = fixture.Dict().CreateGrantor("SCOTT").CreateGrant("HR", "EMP");
    grant.m_strOwner = "SCOTT";
    grant.m_strName = "EMP";
    grant.m_strGrantee = "HR";
    grant.m_privileges.insert("SELECT");
    OraMetaDict::User object(fixture.Dict());
    SetOwnerAndName(object, {"SCOTT", "EMP"});

    object.WriteGrants(fixture.Out(), fixture.Settings());

    CHECK(fixture.Text() == "GRANT SELECT ON EMP TO HR;\n");
}

TEST_CASE("WriteGrants_WhenOwnerHasNoGrants_WritesNothing")
{
    StorageFixture fixture;
    OraMetaDict::User object(fixture.Dict());
    SetOwnerAndName(object, {"SCOTT", "EMP"});

    object.WriteGrants(fixture.Out(), fixture.Settings());

    CHECK(fixture.Text().empty());
}
