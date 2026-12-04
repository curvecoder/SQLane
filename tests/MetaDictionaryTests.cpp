// Dictionary: the in-memory store of the schema objects read from the database, keyed by "OWNER.NAME" (or by
// the name alone for users, tablespaces, grantors and grantees), and looked up by the Oracle object type.
#include "MetaDictionary/MetaCluster.h"
#include "MetaDictionary/MetaConstraint.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaPlsCode.h"
#include "MetaDictionary/MetaSnapshotLog.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/MetaTable.h"
#include "MetaDictionary/MetaTrigger.h"
#include "MetaDictionary/MetaView.h"

#include <doctest/doctest.h>

#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

using OraMetaDict::DbObject;
using OraMetaDict::Dictionary;
using OraMetaDict::XAlreadyExists;
using OraMetaDict::XNotFound;

namespace {

std::string NotFoundMessage(const std::string& key)
{
    return "Object \"" + key + "\" is not found in the dictionary.";
}

std::string AlreadyExistsMessage(const std::string& key)
{
    return "Object \"" + key + "\" already exists in the dictionary.";
}

// The Enum* callbacks receive the objects through a pointer to this list.
void CollectObject(DbObject& object, void* param)
{
    static_cast<std::vector<const DbObject*>*>(param)->push_back(&object);
}

class DictionaryFixture {
public:
    Dictionary& Dict() { return m_dict; }

    const DbObject* LookupByType(const OraMetaDict::ObjectName& object, const char* type)
    {
        return &m_dict.LookupObject(object, type);
    }

    std::string NotFoundMessageOf(const OraMetaDict::ObjectName& object, const char* type)
    {
        try {
            m_dict.LookupObject(object, type);
        } catch (const XNotFound& error) {
            return error.what();
        }
        return {};
    }

private:
    Dictionary m_dict;
};

} // namespace

TEST_CASE_FIXTURE(DictionaryFixture, "GetRewriteSharedDuplicate_WhenDictionaryIsNew_ReturnsFalse")
{
    CHECK_FALSE(Dict().GetRewriteSharedDuplicate());
}

TEST_CASE_FIXTURE(DictionaryFixture, "LookupTable_WhenOwnerAndNameWereCreated_ReturnsCreatedTable")
{
    const OraMetaDict::Table& table = Dict().CreateTable("SCOTT", "EMP");

    CHECK(&Dict().LookupTable("SCOTT", "EMP") == &table);
    CHECK(&table.GetDictionary() == &Dict());
}

TEST_CASE_FIXTURE(DictionaryFixture, "LookupIndex_WhenGivenTheWholeKey_ReturnsCreatedObject")
{
    const OraMetaDict::Index& index = Dict().CreateIndex("SCOTT", "EMP_PK");
    const OraMetaDict::Constraint& constraint = Dict().CreateConstraint("SCOTT", "EMP_PK");
    const OraMetaDict::Trigger& trigger = Dict().CreateTrigger("SCOTT", "EMP_BIU");

    CHECK(&Dict().LookupIndex("SCOTT.EMP_PK") == &index);
    CHECK(&Dict().LookupConstraint("SCOTT.EMP_PK") == &constraint);
    CHECK(&Dict().LookupTrigger("SCOTT.EMP_BIU") == &trigger);
    CHECK(&Dict().LookupIndex("SCOTT", "EMP_PK") == &index);
    CHECK(&Dict().LookupConstraint("SCOTT", "EMP_PK") == &constraint);
    CHECK(&Dict().LookupTrigger("SCOTT", "EMP_BIU") == &trigger);
}

TEST_CASE_FIXTURE(DictionaryFixture, "LookupIndex_WhenNameIsEmpty_FindsKeyEndingWithDot")
{
    const OraMetaDict::Index& index = Dict().CreateIndex("SCOTT", "");

    CHECK(&Dict().LookupIndex("SCOTT.") == &index);
}

TEST_CASE_FIXTURE(DictionaryFixture, "LookupTable_WhenOwnerAndNameAreMissing_ThrowsXNotFoundWithKey")
{
    CHECK_THROWS_WITH_AS(Dict().LookupTable("SCOTT", "EMP"), NotFoundMessage("SCOTT.EMP").c_str(), XNotFound);
}

TEST_CASE_FIXTURE(DictionaryFixture, "LookupIndex_WhenWholeKeyIsMissing_ThrowsXNotFoundWithKey")
{
    CHECK_THROWS_WITH_AS(Dict().LookupIndex("SCOTT.EMP_PK"), NotFoundMessage("SCOTT.EMP_PK").c_str(),
                         XNotFound);
    CHECK_THROWS_WITH_AS(Dict().LookupConstraint("SCOTT.EMP_PK"), NotFoundMessage("SCOTT.EMP_PK").c_str(),
                         XNotFound);
    CHECK_THROWS_WITH_AS(Dict().LookupTrigger("SCOTT.EMP_BIU"), NotFoundMessage("SCOTT.EMP_BIU").c_str(),
                         XNotFound);
}

TEST_CASE("make_key_WhenGivenOwnerAndName_JoinsThemWithADot")
{
    CHECK(OraMetaDict::make_key("SCOTT", "EMP") == "SCOTT.EMP");
    CHECK(OraMetaDict::make_key("", "") == ".");
}

TEST_CASE("make_key_WhenPartsExceed128Characters_KeepsTheFirst128OfEach")
{
    CHECK(OraMetaDict::make_key(std::string(130, 'O'), std::string(129, 'N')) ==
          std::string(128, 'O') + "." + std::string(128, 'N'));
}

TEST_CASE_FIXTURE(DictionaryFixture, "LookupUser_WhenMissing_ThrowsXNotFoundWithName")
{
    CHECK_THROWS_WITH_AS(Dict().LookupUser("SCOTT"), NotFoundMessage("SCOTT").c_str(), XNotFound);
}

TEST_CASE_FIXTURE(DictionaryFixture, "LookupUser_WhenCalledOnConstDictionary_ReturnsCreatedUser")
{
    const OraMetaDict::User& user = Dict().CreateUser("SCOTT");
    const Dictionary& dict = Dict();

    CHECK(&dict.LookupUser("SCOTT") == &user);
    CHECK_THROWS_WITH_AS(static_cast<void>(dict.LookupUser("HR")), NotFoundMessage("HR").c_str(), XNotFound);
}

TEST_CASE_FIXTURE(DictionaryFixture, "LookupTablespace_WhenCalledOnConstDictionary_ReturnsCreatedTablespace")
{
    const OraMetaDict::Tablespace& tablespace = Dict().CreateTablespace("USERS");
    const Dictionary& dict = Dict();

    CHECK(&dict.LookupTablespace("USERS") == &tablespace);
    CHECK_THROWS_WITH_AS(static_cast<void>(dict.LookupTablespace("TEMP")), NotFoundMessage("TEMP").c_str(),
                         XNotFound);
}

TEST_CASE_FIXTURE(DictionaryFixture, "CreateTable_WhenKeyExists_ThrowsXAlreadyExistsWithKey")
{
    Dict().CreateTable("SCOTT", "EMP");

    CHECK_THROWS_WITH_AS(Dict().CreateTable("SCOTT", "EMP"), AlreadyExistsMessage("SCOTT.EMP").c_str(),
                         XAlreadyExists);
}

TEST_CASE_FIXTURE(DictionaryFixture, "CreateUser_WhenNameExists_ThrowsXAlreadyExistsWithName")
{
    Dict().CreateUser("SCOTT");

    CHECK_THROWS_WITH_AS(Dict().CreateUser("SCOTT"), AlreadyExistsMessage("SCOTT").c_str(), XAlreadyExists);
}

TEST_CASE_FIXTURE(DictionaryFixture, "CreateTable_WhenKeyExistsAndRewriteIsAllowed_ReplacesTable")
{
    const OraMetaDict::Table& first = Dict().CreateTable("SCOTT", "EMP");
    Dict().SetRewriteSharedDuplicate(true);

    const OraMetaDict::Table& second = Dict().CreateTable("SCOTT", "EMP");

    CHECK(Dict().GetRewriteSharedDuplicate());
    CHECK(&second != &first);
    CHECK(&Dict().LookupTable("SCOTT", "EMP") == &second);
}

TEST_CASE_FIXTURE(DictionaryFixture, "CreateUser_WhenNameExistsAndRewriteIsAllowed_ReplacesUser")
{
    const OraMetaDict::User& first = Dict().CreateUser("SCOTT");
    Dict().SetRewriteSharedDuplicate(true);

    const OraMetaDict::User& second = Dict().CreateUser("SCOTT");

    CHECK(&second != &first);
    CHECK(&Dict().LookupUser("SCOTT") == &second);
}

TEST_CASE_FIXTURE(DictionaryFixture, "CreateTable_WhenOwnerAndNameExceed128Characters_KeepsTheFirst128OfEach")
{
    const std::string longOwner = std::string(128, 'O') + "X";
    const std::string longName = std::string(128, 'N') + "Y";
    const std::string key = std::string(128, 'O') + "." + std::string(128, 'N');
    const OraMetaDict::Table& table = Dict().CreateTable(longOwner, longName);

    CHECK(&Dict().LookupTable(std::string(128, 'O'), std::string(128, 'N')) == &table);
    CHECK_THROWS_WITH_AS(Dict().CreateTable(longOwner, longName), AlreadyExistsMessage(key).c_str(),
                         XAlreadyExists);
}

TEST_CASE_FIXTURE(DictionaryFixture, "LookupObject_WhenTypeTakesOwnerAndName_ReturnsObjectOfThatType")
{
    const DbObject& cluster = Dict().CreateCluster("S", "CLU");
    const DbObject& table = Dict().CreateTable("S", "TAB");
    const DbObject& index = Dict().CreateIndex("S", "IDX");
    const DbObject& constraint = Dict().CreateConstraint("S", "CON");
    const DbObject& trigger = Dict().CreateTrigger("S", "TRG");
    const DbObject& view = Dict().CreateView("S", "VW");
    const DbObject& sequence = Dict().CreateSequence("S", "SEQ");
    const DbObject& function = Dict().CreateFunction("S", "FN");
    const DbObject& procedure = Dict().CreateProcedure("S", "PRC");
    const DbObject& package = Dict().CreatePackage("S", "PKG");
    const DbObject& packageBody = Dict().CreatePackageBody("S", "PKG");
    const DbObject& type = Dict().CreateType("S", "TYP");
    const DbObject& typeBody = Dict().CreateTypeBody("S", "TYP");
    const DbObject& javaSource = Dict().CreateJavaSource("S", "JS");
    const DbObject& synonym = Dict().CreateSynonym("S", "SYN");
    const DbObject& dbLink = Dict().CreateDBLink("S", "LNK");
    const DbObject& snapshotLog = Dict().CreateSnapshotLog("S", "SNL");

    CHECK(LookupByType({"S", "CLU"}, "CLUSTER") == &cluster);
    CHECK(LookupByType({"S", "TAB"}, "TABLE") == &table);
    CHECK(LookupByType({"S", "IDX"}, "INDEX") == &index);
    CHECK(LookupByType({"S", "CON"}, "CONSTRAINT") == &constraint);
    CHECK(LookupByType({"S", "TRG"}, "TRIGGER") == &trigger);
    CHECK(LookupByType({"S", "VW"}, "VIEW") == &view);
    CHECK(LookupByType({"S", "SEQ"}, "SEQUENCE") == &sequence);
    CHECK(LookupByType({"S", "FN"}, "FUNCTION") == &function);
    CHECK(LookupByType({"S", "PRC"}, "PROCEDURE") == &procedure);
    CHECK(LookupByType({"S", "PKG"}, "PACKAGE") == &package);
    CHECK(LookupByType({"S", "PKG"}, "PACKAGE BODY") == &packageBody);
    CHECK(LookupByType({"S", "TYP"}, "TYPE") == &type);
    CHECK(LookupByType({"S", "TYP"}, "TYPE BODY") == &typeBody);
    CHECK(LookupByType({"S", "JS"}, "JAVA SOURCE") == &javaSource);
    CHECK(LookupByType({"S", "SYN"}, "SYNONYM") == &synonym);
    CHECK(LookupByType({"S", "LNK"}, "DATABASE LINK") == &dbLink);
    CHECK(LookupByType({"S", "SNL"}, "SNAPSHOT LOG") == &snapshotLog);
}

TEST_CASE_FIXTURE(DictionaryFixture, "LookupObject_WhenTypeTakesNameOnly_IgnoresOwner")
{
    const DbObject& user = Dict().CreateUser("SCOTT");
    const DbObject& tablespace = Dict().CreateTablespace("USERS");
    const DbObject& grantor = Dict().CreateGrantor("HR");
    const DbObject& grantee = Dict().CreateGrantee("PUBLIC");

    CHECK(LookupByType({"ANY", "SCOTT"}, "USER") == &user);
    CHECK(LookupByType({"ANY", "USERS"}, "TABLESPACE") == &tablespace);
    CHECK(LookupByType({"ANY", "HR"}, "GRANTOR") == &grantor);
    CHECK(LookupByType({"ANY", "PUBLIC"}, "GRANTEE") == &grantee);
}

TEST_CASE_FIXTURE(DictionaryFixture, "LookupObject_WhenTypeIsLowerCase_MatchesIgnoringCase")
{
    const DbObject& packageBody = Dict().CreatePackageBody("S", "PKG");
    const DbObject& javaSource = Dict().CreateJavaSource("S", "JS");

    CHECK(LookupByType({"S", "PKG"}, "package body") == &packageBody);
    CHECK(LookupByType({"S", "JS"}, "Java Source") == &javaSource);
}

TEST_CASE_FIXTURE(DictionaryFixture, "LookupObject_WhenObjectIsMissing_ThrowsXNotFoundWithKey")
{
    CHECK(NotFoundMessageOf({"S", "TAB"}, "TABLE") == NotFoundMessage("S.TAB"));
    CHECK(NotFoundMessageOf({"S", "SCOTT"}, "USER") == NotFoundMessage("SCOTT"));
}

TEST_CASE_FIXTURE(DictionaryFixture, "LookupObject_WhenTypeIsSnapshot_ThrowsRuntimeErrorAsTheTypeIsGone")
{
    CHECK_THROWS_WITH_AS(Dict().LookupObject({"S", "SNP"}, "SNAPSHOT"), "Invalid object type",
                         std::runtime_error);
}

TEST_CASE_FIXTURE(DictionaryFixture, "LookupObject_WhenTypeIsUnknown_ThrowsRuntimeError")
{
    Dict().CreateTable("S", "TAB");

    CHECK_THROWS_WITH_AS(Dict().LookupObject({"S", "TAB"}, "MATERIALIZED VIEW"), "Invalid object type",
                         std::runtime_error);
    CHECK_THROWS_WITH_AS(Dict().LookupObject({"S", "TAB"}, "TAB"), "Invalid object type", std::runtime_error);
    CHECK_THROWS_WITH_AS(Dict().LookupObject({"S", "TAB"}, ""), "Invalid object type", std::runtime_error);
}

TEST_CASE_FIXTURE(DictionaryFixture, "LookupObject_WhenObjectHasAnotherType_ThrowsXNotFound")
{
    Dict().CreateView("S", "OBJ");

    CHECK(NotFoundMessageOf({"S", "OBJ"}, "TABLE") == NotFoundMessage("S.OBJ"));
}

TEST_CASE_FIXTURE(DictionaryFixture, "EnumTables_WhenTablesExist_CallsBackInKeyOrder")
{
    const DbObject& second = Dict().CreateTable("S", "B");
    const DbObject& first = Dict().CreateTable("S", "A");
    std::vector<const DbObject*> visited;

    Dict().EnumTables(CollectObject, &visited);

    CHECK(visited == std::vector<const DbObject*>{&first, &second});
}

TEST_CASE_FIXTURE(DictionaryFixture, "EnumTables_WhenDictionaryIsEmpty_NeverCallsBack")
{
    std::vector<const DbObject*> visited;

    Dict().EnumTables(CollectObject, &visited);

    CHECK(visited.empty());
}

TEST_CASE_FIXTURE(DictionaryFixture, "EnumObjects_WhenEachTypeHasOneObject_VisitsOnlyObjectsOfThatType")
{
    const DbObject& synonym = Dict().CreateSynonym("S", "SYN");
    const DbObject& type = Dict().CreateType("S", "TYP");
    const DbObject& sequence = Dict().CreateSequence("S", "SEQ");
    const DbObject& function = Dict().CreateFunction("S", "FN");
    const DbObject& procedure = Dict().CreateProcedure("S", "PRC");
    const DbObject& package = Dict().CreatePackage("S", "PKG");
    const DbObject& view = Dict().CreateView("S", "VW");
    const DbObject& typeBody = Dict().CreateTypeBody("S", "TYP");
    const DbObject& packageBody = Dict().CreatePackageBody("S", "PKG");
    const DbObject& trigger = Dict().CreateTrigger("S", "TRG");
    const DbObject& grantor = Dict().CreateGrantor("HR");
    std::vector<const DbObject*> visited;

    Dict().EnumSynonyms(CollectObject, &visited);
    Dict().EnumTypes(CollectObject, &visited);
    Dict().EnumSequences(CollectObject, &visited);
    Dict().EnumFunctions(CollectObject, &visited);
    Dict().EnumProcedures(CollectObject, &visited);
    Dict().EnumPackages(CollectObject, &visited);
    Dict().EnumViews(CollectObject, &visited);
    Dict().EnumTypeBodies(CollectObject, &visited);
    Dict().EnumPackageBodies(CollectObject, &visited);
    Dict().EnumTriggers(CollectObject, &visited);
    Dict().EnumGrantors(CollectObject, &visited);

    CHECK(visited == std::vector<const DbObject*>{&synonym, &type, &sequence, &function, &procedure, &package,
                                                  &view, &typeBody, &packageBody, &trigger, &grantor});
}

TEST_CASE_FIXTURE(DictionaryFixture, "InitIterators_WhenObjectsExist_SpansEachMapInKeyOrder")
{
    Dict().CreateTable("S", "T2");
    Dict().CreateTable("S", "T1");
    Dict().CreateCluster("S", "C");
    Dict().CreateIndex("S", "I");
    Dict().CreateView("S", "V");
    Dict().CreateConstraint("S", "K");
    Dict().CreateGrantor("G");
    const Dictionary& dict = Dict();
    OraMetaDict::TableMapConstIter tableIt;
    OraMetaDict::TableMapConstIter tableEnd;
    OraMetaDict::ClusterMapConstIter clusterIt;
    OraMetaDict::ClusterMapConstIter clusterEnd;
    OraMetaDict::IndexMapConstIter indexIt;
    OraMetaDict::IndexMapConstIter indexEnd;
    OraMetaDict::ViewMapConstIter viewIt;
    OraMetaDict::ViewMapConstIter viewEnd;
    OraMetaDict::ConstraintMapConstIter constraintIt;
    OraMetaDict::ConstraintMapConstIter constraintEnd;
    OraMetaDict::GrantorMapConstIter grantorIt;
    OraMetaDict::GrantorMapConstIter grantorEnd;

    dict.InitIterators(tableIt, tableEnd);
    dict.InitIterators(clusterIt, clusterEnd);
    dict.InitIterators(indexIt, indexEnd);
    dict.InitIterators(viewIt, viewEnd);
    dict.InitIterators(constraintIt, constraintEnd);
    dict.InitIterators(grantorIt, grantorEnd);

    REQUIRE(std::distance(tableIt, tableEnd) == 2);
    CHECK(tableIt->first == "S.T1");
    CHECK(std::next(tableIt)->first == "S.T2");
    CHECK(clusterIt->first == "S.C");
    CHECK(std::distance(clusterIt, clusterEnd) == 1);
    CHECK(indexIt->first == "S.I");
    CHECK(std::distance(indexIt, indexEnd) == 1);
    CHECK(viewIt->first == "S.V");
    CHECK(std::distance(viewIt, viewEnd) == 1);
    CHECK(constraintIt->first == "S.K");
    CHECK(std::distance(constraintIt, constraintEnd) == 1);
    CHECK(grantorIt->first == "G");
    CHECK(std::distance(grantorIt, grantorEnd) == 1);
}
