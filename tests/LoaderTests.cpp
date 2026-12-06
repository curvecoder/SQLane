// Loader: the queries it sends to the data dictionary for the server release, and the objects it builds from
// the rows. Characterization tests written when the loaders moved from OCI8 to DictionarySession
// (2026-12-06): they hold the behaviour of the original loaders.
#include "FakeDictionarySession.h"
#include "MetaDictionary/DictionarySession.h"
#include "MetaDictionary/Loader.h"
#include "MetaDictionary/MetaCluster.h"
#include "MetaDictionary/MetaColumn.h"
#include "MetaDictionary/MetaConstraint.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaGrant.h"
#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaPlsCode.h"
#include "MetaDictionary/MetaSequence.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaSnapshotLog.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/MetaSynonym.h"
#include "MetaDictionary/MetaTable.h"
#include "MetaDictionary/MetaTrigger.h"
#include "MetaDictionary/MetaView.h"
#include "OCI8/ServerVersion.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using OraMetaDict::Dictionary;
using OraMetaDict::DictionaryQuery;
using OraMetaDict::Loader;
using OraMetaDict::Variable;

namespace {

bool Contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

// The rows of Init: users (record type 1) then tablespaces (record type 2).
FakeRow UserRow(const char* name, const char* defaultTablespace, bool isCurrentSchema)
{
    return {"1", name, defaultTablespace, isCurrentSchema ? "1" : "0", {}, {}, {}, {}, {}, {}};
}

FakeRow TablespaceRow(const char* name, const char* initialExtent, const char* logging)
{
    return {"2", name, {}, initialExtent, "1048576", "1", "2147483645", {}, logging, "DISABLED"};
}

// A snapshot log of SCOTT.EMP: owner, master, tablespace, pct free and used, ini and max trans, initial,
// next, min and max extents, pct increase, freelists and freelist groups.
FakeRow SnapshotLogRow()
{
    return {"SCOTT", "EMP", "USERS", "10", "40", "1", "255", "65536", "0", "1", "2147483645", {}, "1", "1"};
}

// A grant row: grantee, owner, object, column (NULL for a table privilege), privilege, grantable.
FakeRow GrantRow(const char* grantee, const char* column, const char* privilege, const char* grantable)
{
    return {grantee,   "SCOTT",  "EMP", column != nullptr ? FakeValue(column) : FakeValue(),
            privilege, grantable};
}

// The queries LoadObjects sends for the type, with the related objects and the triggers and grants of the
// settings all requested or all left out.
std::size_t QueriesOfLoadObjects(std::string_view type, bool withRelated)
{
    FakeDictionarySession session(OCI8::esvServer19X);
    Dictionary dictionary;
    Loader loader(session, dictionary);
    OraMetaDict::WriteSettings settings;
    settings.m_Triggers = withRelated;
    settings.m_ViewWithTriggers = withRelated;
    settings.m_Grants = withRelated;

    loader.LoadObjects({"SCOTT", "X"}, type, settings, {withRelated, withRelated}, false);

    return session.Queries().size();
}

// A row of ALL_SOURCE: owner, name, type, line, text.
FakeRow SourceRow(const char* name, const char* type, const char* line, const std::string& text)
{
    return {"SCOTT", name, type, line, text};
}

// A row of ALL_TRIGGERS: owner, name, table owner and name, referencing names, when clause, description,
// body, status, action type, base object type.
FakeRow TriggerRow(const char* name, const char* table, const std::string& body, FakeValue actionType)
{
    return {"SCOTT", name, "SCOTT", table,     "REFERENCING NEW AS NEW OLD AS OLD",
            {},      name, body,    "ENABLED", std::move(actionType),
            "TABLE"};
}

// A row of ALL_CLUSTERS: an index cluster unless the type is HASH.
FakeRow ClusterRow(const std::string& type, FakeValue function)
{
    return {"SCOTT",
            "EMP_CLU",
            "USERS",
            "10",
            "40",
            "600",
            "2",
            "255",
            "65536",
            "65536",
            "1",
            "2147483645",
            {},
            "1",
            "1",
            type,
            std::move(function),
            type == "HASH" ? FakeValue("150") : FakeValue(),
            "N",
            "DEFAULT",
            "1",
            "1"};
}

// A row of ALL_CONSTRAINTS: owner, table, type, name, referenced owner and constraint, delete rule, status,
// search condition, generated, deferrable, deferred, validated, rely, view related.
FakeRow ConstraintRow(const char* table, const char* type, const char* name, FakeValue condition)
{
    return {"SCOTT",
            table,
            type,
            name,
            {},
            {},
            {},
            "ENABLED",
            std::move(condition),
            "USER NAME",
            "NOT DEFERRABLE",
            "IMMEDIATE",
            "VALIDATED",
            {},
            {}};
}

// A row of ALL_CONS_COLUMNS: owner, constraint, column, position.
FakeRow ConstraintColumnRow(const char* name, const char* column, const char* position)
{
    return {"SCOTT", name, column, position};
}

// A row of ALL_INDEXES (record type 1): owner, name, type, table owner and name, table type, uniqueness,
// storage, temporary, generated, logging, compression, prefix length, domain, partitioned, buffer pool,
// degree, instances.
FakeRow IndexRow(const char* name, const char* type, const char* partitioned)
{
    return {"1",     "SCOTT", name,     type,        "SCOTT",      "EMP", "TABLE",    "UNIQUE",
            "USERS", "65536", "131072", "1",         "2147483645", {},    "1",        "1",
            "10",    "2",     "255",    "N",         "N",          "YES", "DISABLED", {},
            {},      {},      {},       partitioned, "DEFAULT",    "1",   "1"};
}

// A row of ALL_IND_COLUMNS (record type 2) in the same query: the column name and its position.
FakeRow IndexColumnRow(const char* name, const char* column, const char* position)
{
    FakeRow row(31);
    row.at(0) = "2";
    row.at(1) = "SCOTT";
    row.at(2) = name;
    row.at(4) = "SCOTT";
    row.at(5) = "EMP";
    row.at(6) = column;
    row.at(9) = position;
    return row;
}

// A row of ALL_PART_INDEXES: partitioning and subpartitioning types, locality, defaults, block size,
// interval.
FakeRow PartitionInfoRow(const char* type, const char* subpartitionType, FakeValue interval)
{
    return {type,
            subpartitionType,
            "0",
            "1",
            "0",
            "LOCAL",
            "USERS",
            "10",
            "2",
            "255",
            "8",
            "DEFAULT",
            "1",
            "DEFAULT",
            "0",
            "0",
            "2",
            "NONE",
            "KEEP",
            "8192",
            std::move(interval)};
}

// A row of ALL_IND_PARTITIONS (P) or ALL_IND_SUBPARTITIONS (S).
FakeRow PartitionRow(const char* recordType, const char* partition, FakeValue subpartition)
{
    return {partition, "1",          std::move(subpartition),
            {},        "MAXVALUE",   "NO",
            "USERS",   "10",         "2",
            "255",     "65536",      "65536",
            "1",       "2147483645", "0",
            "1",       "1",          "NO",
            {},        "DEFAULT",    recordType};
}

} // namespace

TEST_CASE("Init_WhenServerIsBefore10g_QueriesWithRuleHint")
{
    FakeDictionarySession session(OCI8::esvServer9X);
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.Init();

    REQUIRE(session.Queries().size() == 1);
    CHECK(Contains(session.Queries()[0].sql, "/*+RULE*/"));
}

TEST_CASE("Init_WhenServerIs19c_QueriesWithoutRuleHintAndWithTablespaceCompression")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.Init();

    REQUIRE(session.Queries().size() == 1);
    CHECK_FALSE(Contains(session.Queries()[0].sql, "RULE"));
    CHECK(Contains(session.Queries()[0].sql, "def_tab_compression"));
}

TEST_CASE("Init_WhenRowsListUsersAndTablespaces_FillsDictionaryAndCurrentSchema")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM user_users", {UserRow("SCOTT", "USERS", true), UserRow("HR", "SYSAUX", false),
                                        TablespaceRow("USERS", "65536", "LOGGING")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.Init();

    CHECK(loader.GetCurrentSchema() == "SCOTT");
    CHECK(dictionary.LookupUser("HR").m_strDefTablespace == "SYSAUX");
    const OraMetaDict::Tablespace& users = dictionary.LookupTablespace("USERS");
    CHECK(users.m_nInitialExtent.GetValue() == 65536);
    CHECK(users.m_nMaxExtents.GetValue() == 2147483645);
    CHECK(users.m_nPctIncrease.IsNull());
    CHECK(users.m_bLogging.GetValue());
    CHECK_FALSE(users.m_bCompression.GetValue());
}

TEST_CASE("Init_WhenSessionIsClosed_ThrowsWithoutQuerying")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.Close();
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_AS(loader.Init(), std::runtime_error);
    CHECK(session.Queries().empty());
}

TEST_CASE("LoadSynonyms_WhenUseLike_QueriesWithLikeAndBindsOwnerAndName")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadSynonyms({"SCOTT", "EMP%"}, true);

    REQUIRE(session.Queries().size() == 1);
    const FakeQuery& query = session.Queries()[0];
    CHECK(Contains(query.sql, "synonym_name like :name"));
    CHECK(query.binds.at(":owner") == "SCOTT");
    CHECK(query.binds.at(":name") == "EMP%");
}

TEST_CASE("LoadSynonyms_WhenRowsReturned_CreatesSynonymsWithTargets")
{
    FakeDictionarySession session(OCI8::esvServer10X);
    session.AddRows("FROM sys.all_synonyms", {{"SCOTT", "EMP_SYN", "HR", "EMPLOYEES", "REMOTE"},
                                              {"SCOTT", "DEPT_SYN", "SCOTT", "DEPT", {}}});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadSynonyms({"SCOTT", "EMP_SYN"}, false);

    CHECK(Contains(session.Queries()[0].sql, "synonym_name = :name"));
    const OraMetaDict::Synonym& remote = dictionary.LookupSynonym("SCOTT", "EMP_SYN");
    CHECK(remote.m_strRefOwner == "HR");
    CHECK(remote.m_strRefName == "EMPLOYEES");
    CHECK(remote.m_strRefDBLink == "REMOTE");
    CHECK(dictionary.LookupSynonym("SCOTT", "DEPT_SYN").m_strRefDBLink.empty());
}

TEST_CASE("LoadDBLinks_WhenOwnerIsCurrentSchema_ReadsUserDbLinksWithPassword")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM user_users", {UserRow("SCOTT", "USERS", true)});
    session.AddRows("FROM user_db_links", {{"SCOTT", "REMOTE", "APP", "remote_tns", "secret"}});
    Dictionary dictionary;
    Loader loader(session, dictionary);
    loader.Init();

    loader.LoadDBLinks({"SCOTT", "REMOTE"}, false);

    const FakeQuery& query = session.Queries().back();
    CHECK(Contains(query.sql, "USER,"));
    CHECK(query.binds.count(":owner") == 0);
    const OraMetaDict::DBLink& link = dictionary.LookupDBLink("SCOTT", "REMOTE");
    CHECK(link.m_strUser == "APP");
    CHECK(link.m_strHost == "remote_tns");
    CHECK(link.m_strPassword == "secret");
}

TEST_CASE("LoadDBLinks_WhenOwnerIsAnotherSchema_ReadsAllDbLinksWithoutPassword")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM user_users", {UserRow("SCOTT", "USERS", true)});
    session.AddRows("FROM sys.all_db_links", {{"HR", "REMOTE", "APP", "remote_tns", {}}});
    Dictionary dictionary;
    Loader loader(session, dictionary);
    loader.Init();

    loader.LoadDBLinks({"HR", "REM%"}, true);

    const FakeQuery& query = session.Queries().back();
    CHECK(Contains(query.sql, "db_link like :name AND owner = :owner"));
    CHECK(query.binds.at(":owner") == "HR");
    CHECK(dictionary.LookupDBLink("HR", "REMOTE").m_strPassword.empty());
}

TEST_CASE("LoadSequences_WhenServerIsBefore10g_QueriesAllSequencesWithRuleHint")
{
    FakeDictionarySession session(OCI8::esvServer9X);
    session.AddRows("FROM sys.all_sequences WHERE",
                    {{"SCOTT", "EMP_SEQ", "1", "999", "1", " y", "N", "20", "41", "N"}});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadSequences({"SCOTT", "EMP%"}, true);

    const FakeQuery& query = session.Queries().at(0);
    CHECK(Contains(query.sql, "SELECT /*+RULE*/ "));
    CHECK(Contains(query.sql, "sequence_name like :name"));
    CHECK(query.binds.at(":owner") == "SCOTT");
    const OraMetaDict::Sequence& sequence = dictionary.LookupSequence("SCOTT", "EMP_SEQ");
    CHECK(sequence.m_bCycleFlag);
    CHECK_FALSE(sequence.m_bGenerated);
}

TEST_CASE("LoadSequences_WhenServerIs12c_JoinsAllObjectsForGeneratedFlag")
{
    FakeDictionarySession session(OCI8::esvServer12X);
    session.AddRows("FROM sys.all_sequences seq, sys.all_objects obj",
                    {{"SCOTT", "ISEQ$$_1", "1", "999", "2", "N", "Y", "20", "41", "Y"}});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadSequences({"SCOTT", "ISEQ$$_1"}, false);

    const FakeQuery& query = session.Queries().at(0);
    CHECK_FALSE(Contains(query.sql, "RULE"));
    CHECK(Contains(query.sql, "seq.sequence_name = :name"));
    const OraMetaDict::Sequence& sequence = dictionary.LookupSequence("SCOTT", "ISEQ$$_1");
    CHECK(sequence.m_strMinValue == "1");
    CHECK(sequence.m_strMaxValue == "999");
    CHECK(sequence.m_strIncrementBy == "2");
    CHECK(sequence.m_strCacheSize == "20");
    CHECK(sequence.m_strLastNumber == "41");
    CHECK_FALSE(sequence.m_bCycleFlag);
    CHECK(sequence.m_bOrderFlag);
    CHECK(sequence.m_bGenerated);
}

TEST_CASE("LoadSnapshotLogs_WhenOwnerIsCurrentSchema_ReadsUserSnapshotLogsWithStorage")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM user_users", {UserRow("SCOTT", "USERS", true)});
    session.AddRows("FROM user_snapshot_logs l", {SnapshotLogRow()});
    Dictionary dictionary;
    Loader loader(session, dictionary);
    loader.Init();

    loader.LoadSnapshotLogs({"SCOTT", "EMP"}, false);

    const FakeQuery& query = session.Queries().back();
    CHECK_FALSE(Contains(query.sql, "RULE"));
    CHECK(Contains(query.sql, "l.master = :name"));
    const OraMetaDict::SnapshotLog& log = dictionary.LookupSnapshotLog("SCOTT", "EMP");
    CHECK(log.m_strTablespaceName.GetValue() == "USERS");
    CHECK(log.m_nInitialExtent.GetValue() == 65536);
    CHECK(log.m_nNextExtent.IsNull());
    CHECK(log.m_nMaxExtents.GetValue() == 2147483645);
    CHECK(log.m_nPctIncrease.IsNull());
    CHECK(log.m_nPctFree.GetValue() == 10);
    CHECK(log.m_nPctUsed.GetValue() == 40);
    CHECK(log.m_nMaxTrans.GetValue() == 255);
}

TEST_CASE("LoadSnapshotLogs_WhenOwnerIsAnotherSchema_ReadsAllSnapshotLogs")
{
    FakeDictionarySession session(OCI8::esvServer10X);
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadSnapshotLogs({"HR", "EMP%"}, true);

    const FakeQuery& query = session.Queries().at(0);
    CHECK(Contains(query.sql, "FROM sys.all_snapshot_logs l"));
    CHECK(Contains(query.sql, "l.master like :name"));
    CHECK(query.binds.at(":owner") == "HR");
}

TEST_CASE("LoadSnapshotLogs_WhenServerIsOracle7_ReadsDbaSnapshotLogsWithRuleHint")
{
    FakeDictionarySession session(OCI8::esvServer73X);
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadSnapshotLogs({"HR", "EMP"}, false);

    const FakeQuery& query = session.Queries().at(0);
    CHECK(Contains(query.sql, "SELECT /*+RULE*/ "));
    CHECK(Contains(query.sql, "FROM dba_snapshot_logs l"));
}

TEST_CASE("LoadGrantByGrantors_WhenTableAndColumnPrivileges_GroupsThemByGrantee")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_tab_privs",
                    {GrantRow("HR", nullptr, "SELECT", "NO"), GrantRow("HR", nullptr, "INSERT", "YES"),
                     GrantRow("HR", "SAL", "UPDATE", "NO"), GrantRow("APP", "SAL", "REFERENCES", "YES")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadGrantByGrantors({"SCOTT", "EMP"}, false);

    const FakeQuery& query = session.Queries().at(0);
    CHECK_FALSE(Contains(query.sql, "RULE"));
    CHECK(Contains(query.sql, "table_name = :name"));
    OraMetaDict::Grantor& grantor = dictionary.LookupGrantor("SCOTT");
    const OraMetaDict::Grant& hr = grantor.LookupGrant("HR", "EMP");
    CHECK(hr.m_strGrantee == "HR");
    CHECK(hr.m_privileges == std::set<std::string>{"SELECT"});
    CHECK(hr.m_privilegesWithAdminOption == std::set<std::string>{"INSERT"});
    CHECK(hr.m_colPrivileges.at("UPDATE") == std::set<std::string>{"SAL"});
    CHECK(grantor.LookupGrant("APP", "EMP").m_colPrivilegesWithAdminOption.at("REFERENCES") ==
          std::set<std::string>{"SAL"});
}

TEST_CASE("LoadGrantByGranteies_WhenGrantable_KeepsPrivilegeWithAdminOption")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_tab_privs", {GrantRow("HR", nullptr, "SELECT", "YES")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadGrantByGranteies({"SCOTT", "H%"}, true);

    const FakeQuery& query = session.Queries().at(0);
    CHECK(Contains(query.sql, "grantee like :name"));
    const OraMetaDict::Grant& grant = dictionary.LookupGrantee("HR").LookupGrant("SCOTT", "EMP");
    CHECK(grant.m_privilegesWithAdminOption == std::set<std::string>{"SELECT"});
    CHECK(grant.m_privileges.empty());
}

TEST_CASE("LoadGrantByGrantors_WhenServerIsBefore10g_HintsRuleInsideNoMerge")
{
    FakeDictionarySession session(OCI8::esvServer9X);
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadGrantByGrantors({"SCOTT", "EMP"}, false);

    CHECK(Contains(session.Queries().at(0).sql, "/*+NO_MERGE RULE*/"));
}

TEST_CASE("LoadObjects_WhenTypeIsKnown_SendsItsQueries")
{
    constexpr std::array<std::string_view, 20> types{
        "CLUSTER",      "TABLE",       "VIEW",      "TRIGGER", "PACKAGE",    "PACKAGE BODY", "FUNCTION",
        "PROCEDURE",    "JAVA SOURCE", "SEQUENCE",  "SYNONYM", "GRANTOR",    "GRANTEE",      "DATABASE LINK",
        "SNAPSHOT LOG", "TYPE",        "TYPE BODY", "INDEX",   "CONSTRAINT", "synonym"};

    for (const std::string_view type : types) {
        CAPTURE(type);
        CHECK(QueriesOfLoadObjects(type, false) > 0);
    }
}

TEST_CASE("LoadObjects_WhenTypeIsUnknown_SendsNoQuery")
{
    CHECK(QueriesOfLoadObjects("MATERIALIZED VIEW", true) == 0);
}

TEST_CASE("LoadObjects_WhenRelatedObjectsAreRequested_LoadsThemWithTheObject")
{
    constexpr std::array<std::string_view, 9> types{
        "TABLE", "VIEW", "PACKAGE", "PACKAGE BODY", "TYPE", "TYPE BODY", "FUNCTION", "PROCEDURE", "SEQUENCE"};

    for (const std::string_view type : types) {
        CAPTURE(type);
        CHECK(QueriesOfLoadObjects(type, true) > QueriesOfLoadObjects(type, false));
    }
}

TEST_CASE("LoadObjects_WhenTypeHasNoRelatedObjects_IgnoresRelatedSettings")
{
    constexpr std::array<std::string_view, 10> types{"CLUSTER", "TRIGGER",   "JAVA SOURCE",   "SYNONYM",
                                                     "GRANTOR", "GRANTEE",   "DATABASE LINK", "SNAPSHOT LOG",
                                                     "INDEX",   "CONSTRAINT"};

    for (const std::string_view type : types) {
        CAPTURE(type);
        CHECK(QueriesOfLoadObjects(type, true) == QueriesOfLoadObjects(type, false));
    }
}

TEST_CASE("IsYes_WhenFlagStartsWithYAfterBlanks_ReturnsTrue")
{
    CHECK(Loader::IsYes("YES"));
    CHECK(Loader::IsYes(" \ty"));
}

TEST_CASE("IsYes_WhenFlagIsNoOrBlank_ReturnsFalse")
{
    CHECK_FALSE(Loader::IsYes("NO"));
    CHECK_FALSE(Loader::IsYes(""));
    CHECK_FALSE(Loader::IsYes("  "));
}

TEST_CASE("Read_WhenTextFieldStartsWithAnInteger_SetsThatInteger")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM t", {{"+12", " 7x", "-3", "99999999999"}});
    DictionaryQuery cur(session, "SELECT * FROM t");
    cur.Execute();
    REQUIRE(cur.Fetch());
    Variable<int> plus;
    Variable<int> trailing;
    Variable<int> minus;
    Variable<int> tooLarge;

    Loader::Read(cur, 0, plus);
    Loader::Read(cur, 1, trailing);
    Loader::Read(cur, 2, minus);
    Loader::Read(cur, 3, tooLarge);

    CHECK(plus.GetValue() == 12);
    CHECK(trailing.GetValue() == 7);
    CHECK(minus.GetValue() == -3);
    CHECK(tooLarge.GetValue() == std::numeric_limits<int>::max());
}

// The original read a text field with atoi and took 0 for "no value": a zero stored as text is read as NULL.
TEST_CASE("Read_WhenTextFieldHoldsZeroOrNoInteger_SetsNull")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM t", {{"0", "abc", "+", {}}});
    DictionaryQuery cur(session, "SELECT * FROM t");
    cur.Execute();
    REQUIRE(cur.Fetch());

    for (int col = 0; col < 4; ++col) {
        CAPTURE(col);
        Variable<int> value;
        value.Set(5);
        Loader::Read(cur, col, value);
        CHECK(value.IsNull());
    }
}

TEST_CASE("Read_WhenNumberFieldHoldsZero_SetsZero")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.TreatValuesAsNumbers();
    session.AddRows("FROM t", {{"0"}});
    DictionaryQuery cur(session, "SELECT * FROM t");
    cur.Execute();
    REQUIRE(cur.Fetch());
    Variable<int> value;

    Loader::Read(cur, 0, value);

    CHECK_FALSE(value.IsNull());
    CHECK(value.GetValue() == 0);
}

TEST_CASE("Read_WhenTextOrFlagField_SetsValueOrNull")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM t", {{"USERS", {}, "N", "Y", "NOLOGGING"}});
    DictionaryQuery cur(session, "SELECT * FROM t");
    cur.Execute();
    REQUIRE(cur.Fetch());
    Variable<std::string> text;
    Variable<std::string> nullText;
    Variable<bool> no;
    Variable<bool> yes;
    Variable<bool> nullYes;
    Variable<bool> logging;
    Variable<bool> nullLogging;

    Loader::Read(cur, 0, text);
    Loader::Read(cur, 1, nullText);
    Loader::ReadYes(cur, 2, no);
    Loader::ReadYes(cur, 3, yes);
    Loader::ReadYes(cur, 1, nullYes);
    Loader::Read(cur, 4, logging, "LOGGING");
    Loader::Read(cur, 1, nullLogging, "LOGGING");

    CHECK(text.GetValue() == "USERS");
    CHECK(nullText.IsNull());
    CHECK_FALSE(no.GetValue());
    CHECK(yes.GetValue());
    CHECK(nullYes.IsNull());
    CHECK_FALSE(logging.GetValue());
    CHECK(nullLogging.IsNull());
}

// ---------------------------------------------------------------------------------------------------------
// PL/SQL code

TEST_CASE("LoadFunctions_WhenSourceHasLines_JoinsThemIntoTheCode")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_source", {SourceRow("F", "FUNCTION", "1", "FUNCTION f RETURN NUMBER\r\n"),
                                            SourceRow("F", "FUNCTION", "2", "IS BEGIN\nRETURN 1;\n"),
                                            SourceRow("F", "FUNCTION", "3", "END;")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadFunctions({"SCOTT", "F"}, false);

    REQUIRE(session.Queries().size() == 1);
    CHECK(session.Queries()[0].binds.at(":type") == "FUNCTION");
    const OraMetaDict::Function& function = dictionary.LookupFunction("SCOTT", "F");
    CHECK(function.m_strType == "FUNCTION");
    CHECK(function.m_strText == "FUNCTION f RETURN NUMBER\nIS BEGIN\nRETURN 1;\nEND;");
}

TEST_CASE("LoadProcedures_WhenSourceIsEmpty_CreatesNoProcedure")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadProcedures({"SCOTT", "P"}, false);

    CHECK_THROWS_AS(dictionary.LookupProcedure("SCOTT", "P"), OraMetaDict::XNotFound);
}

TEST_CASE("LoadPackages_WhenUseLike_ReadsTheSourceOfEachPackageFound")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_objects", {{"SCOTT", "PKG_A", "PACKAGE"}, {"SCOTT", "PKG_B", "PACKAGE"}});
    session.AddRows("FROM sys.all_source", {SourceRow("PKG", "PACKAGE", "1", "PACKAGE pkg IS END;")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadPackages({"SCOTT", "PKG%"}, true);

    REQUIRE(session.Queries().size() == 3);
    CHECK(session.Queries()[0].binds.at(":name") == "PKG%");
    CHECK(session.Queries()[2].binds.at(":name") == "PKG_B");
    CHECK(dictionary.LookupPackage("SCOTT", "PKG_B").m_strText == "PACKAGE pkg IS END;");
}

TEST_CASE("LoadPackageBodies_WhenLineIsLongerThanTheBuffer_ReadsItAgainAlone")
{
    const std::string longLine(300, 'x');
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("AND line = :line", {SourceRow("PKG", "PACKAGE BODY", "2", longLine + "\n")});
    session.AddRows("FROM sys.all_source", {SourceRow("PKG", "PACKAGE BODY", "1", "PACKAGE BODY pkg IS\n"),
                                            SourceRow("PKG", "PACKAGE BODY", "2", longLine + "\n")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadPackageBodies({"SCOTT", "PKG"}, false);

    REQUIRE(session.Queries().size() == 2);
    CHECK(session.Queries()[1].binds.at(":line") == "2");
    CHECK(dictionary.LookupPackageBody("SCOTT", "PKG").m_strText ==
          "PACKAGE BODY pkg IS\n" + longLine + "\n");
}

TEST_CASE("LoadPackageBodies_WhenRereadLineExceeds4K_Throws")
{
    const std::string hugeLine(5000, 'x');
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("AND line = :line", {SourceRow("PKG", "PACKAGE BODY", "1", hugeLine)});
    session.AddRows("FROM sys.all_source", {SourceRow("PKG", "PACKAGE BODY", "1", hugeLine)});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_AS(loader.LoadPackageBodies({"SCOTT", "PKG"}, false), std::runtime_error);
}

TEST_CASE("LoadJavaSources_WhenLongLineIsGoneOnRereading_Throws")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("AND line = :line", {});
    session.AddRows("FROM sys.all_source", {SourceRow("J", "JAVA SOURCE", "1", std::string(300, 'x'))});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_AS(loader.LoadJavaSources({"SCOTT", "J"}, false), std::runtime_error);
}

TEST_CASE("LoadTypes_WhenServerIs9i_KeepsTheLongestTextOfEachLine")
{
    FakeDictionarySession session9i(OCI8::esvServer9X);
    FakeDictionarySession session10g(OCI8::esvServer10X);
    Dictionary dictionary9i;
    Dictionary dictionary10g;
    Loader loader9i(session9i, dictionary9i);
    Loader loader10g(session10g, dictionary10g);

    loader9i.LoadTypes({"SCOTT", "T"}, false);
    loader10g.LoadTypeBodies({"SCOTT", "T"}, false);

    CHECK(Contains(session9i.Queries().at(0).sql, "Row_Number()"));
    CHECK_FALSE(Contains(session10g.Queries().at(0).sql, "Row_Number()"));
}

// ---------------------------------------------------------------------------------------------------------
// Triggers

TEST_CASE("LoadTriggers_WhenByTable_AttachesTheTriggerToItsTable")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_triggers",
                    {TriggerRow("EMP_TRG", "EMP", "BEGIN NULL; END;", "PL/SQL     ")});
    Dictionary dictionary;
    dictionary.CreateTable("SCOTT", "EMP");
    Loader loader(session, dictionary);

    loader.LoadTriggers({"SCOTT", "EMP"}, true, false);

    const FakeQuery& query = session.Queries().at(0);
    CHECK(Contains(query.sql, "WHERE table_owner = :owner AND table_name = :name"));
    CHECK(Contains(query.sql, "action_type,base_object_type"));
    const OraMetaDict::Trigger& trigger = dictionary.LookupTrigger("SCOTT", "EMP_TRG");
    CHECK(trigger.m_strTableName == "EMP");
    CHECK(trigger.m_strTriggerBody == "BEGIN NULL; END;");
    CHECK(dictionary.LookupTable("SCOTT", "EMP").m_setTriggers.count("SCOTT.EMP_TRG") == 1);
}

TEST_CASE("LoadTriggers_WhenTriggerIsOnAView_AttachesItToTheView")
{
    FakeDictionarySession session(OCI8::esvServer9X);
    session.AddRows("FROM sys.all_triggers", {TriggerRow("V_TRG", "EMP_V", "BEGIN NULL; END;", {})});
    Dictionary dictionary;
    dictionary.CreateView("SCOTT", "EMP_V");
    Loader loader(session, dictionary);

    loader.LoadTriggers({"SCOTT", "V_%"}, false, true);

    const FakeQuery& query = session.Queries().at(0);
    CHECK(Contains(query.sql, "SELECT /*+RULE*/ "));
    CHECK(Contains(query.sql, "WHERE owner = :owner AND trigger_name like :name"));
    CHECK(Contains(query.sql, "action_type,'TABLE'"));
    CHECK(dictionary.LookupView("SCOTT", "EMP_V").m_setTriggers.count("SCOTT.V_TRG") == 1);
}

TEST_CASE("LoadTriggers_WhenCallTriggerOnNoLoadedObject_DropsTheSemicolonOfItsBody")
{
    FakeDictionarySession session(OCI8::esvServer80X);
    session.AddRows("FROM sys.all_triggers", {TriggerRow("CALL_TRG", "EMP", "proc_call(:NEW.x);", "CALL")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadTriggers({"SCOTT", "CALL_TRG"}, false, false);

    CHECK(Contains(session.Queries().at(0).sql, "NULL,'TABLE'"));
    CHECK(dictionary.LookupTrigger("SCOTT", "CALL_TRG").m_strTriggerBody == "proc_call(:NEW.x)");
}

TEST_CASE("LoadTriggers_WhenBodyOverflowsTheBuffer_ReadsTheTriggerAgainByName")
{
    const std::string body(2000, 'x');
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_triggers", {TriggerRow("BIG_TRG", "EMP", body, "PL/SQL     ")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadTriggers({"SCOTT", "EMP"}, true, true);

    REQUIRE(session.Queries().size() == 2);
    const FakeQuery& again = session.Queries()[1];
    CHECK(Contains(again.sql, "WHERE owner = :owner AND trigger_name = :name"));
    CHECK(again.binds.at(":name") == "BIG_TRG");
    CHECK(dictionary.LookupTrigger("SCOTT", "BIG_TRG").m_strTriggerBody == body);
}

TEST_CASE("LoadTriggers_WhenBodyExceeds512K_Throws")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(
        "FROM sys.all_triggers",
        {TriggerRow("HUGE_TRG", "EMP", std::string(std::size_t{600} * 1024, 'x'), "PL/SQL     ")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_AS(loader.LoadTriggers({"SCOTT", "HUGE_TRG"}, false, false), std::runtime_error);
    CHECK(session.Queries().size() == 3);
}

// ---------------------------------------------------------------------------------------------------------
// Views

TEST_CASE("LoadViews_WhenViewHasColumns_ReadsTextColumnsAndComments")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_views v1",
                    {{"SCOTT", "EMP_V", "SELECT empno, ename FROM emp", "Employees"}});
    session.AddRows("FROM sys.all_tab_columns v1",
                    {{"SCOTT", "EMP_V", "EMPNO", "1", "Number"}, {"SCOTT", "EMP_V", "ENAME", "2", {}}});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadViews({"SCOTT", "EMP_V"}, false, true);

    REQUIRE(session.Queries().size() == 2);
    CHECK(Contains(session.Queries()[0].sql, "v1.view_name = :name"));
    const OraMetaDict::View& view = dictionary.LookupView("SCOTT", "EMP_V");
    CHECK(view.m_strText == "SELECT empno, ename FROM emp");
    CHECK(view.m_strComments == "Employees");
    CHECK(view.m_Columns.at(0) == "EMPNO");
    CHECK(view.m_Columns.at(1) == "ENAME");
    CHECK(view.m_mapColComments.at(0) == "Number");
    CHECK(view.m_mapColComments.count(1) == 0);
}

TEST_CASE("LoadViews_WhenConstraintsAreNotSkipped_LoadsTheConstraintsOfTheView")
{
    FakeDictionarySession withConstraints(OCI8::esvServer19X);
    FakeDictionarySession withoutConstraints(OCI8::esvServer19X);
    Dictionary dictionary1;
    Dictionary dictionary2;
    Loader loader1(withConstraints, dictionary1);
    Loader loader2(withoutConstraints, dictionary2);

    loader1.LoadViews({"SCOTT", "EMP_V"}, true, false);
    loader2.LoadViews({"SCOTT", "EMP_V"}, true, true);

    CHECK(withConstraints.Queries().size() > withoutConstraints.Queries().size());
    CHECK(Contains(withConstraints.Queries().at(0).sql, "v1.view_name like :name"));
}

TEST_CASE("LoadViews_WhenColumnCommentOverflowsTheBuffer_ReadsItAgainAlone")
{
    const std::string comment(200, 'c');
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("SELECT comments FROM sys.all_col_comments", {{comment}});
    session.AddRows("FROM sys.all_views v1", {{"SCOTT", "EMP_V", "SELECT 1 FROM dual", {}}});
    session.AddRows("FROM sys.all_tab_columns v1", {{"SCOTT", "EMP_V", "ONE", "1", comment}});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadViews({"SCOTT", "EMP_V"}, false, true);

    const FakeQuery& again = session.Queries().back();
    CHECK(again.binds.at(":col_name") == "ONE");
    CHECK(dictionary.LookupView("SCOTT", "EMP_V").m_mapColComments.at(0) == comment);
}

TEST_CASE("LoadViews_WhenTextOverflowsTheBuffer_ReadsTheViewAgainByName")
{
    const std::string text(3000, 'x');
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_views v1", {{"SCOTT", "BIG_V", text, {}}});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadViews({"SCOTT", "%"}, true, true);

    CHECK(session.Queries().at(1).binds.at(":name") == "BIG_V");
    CHECK(dictionary.LookupView("SCOTT", "BIG_V").m_strText == text);
}

TEST_CASE("LoadViews_WhenTextExceeds512K_Throws")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_views v1",
                    {{"SCOTT", "HUGE_V", std::string(std::size_t{600} * 1024, 'x'), {}}});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_AS(loader.LoadViews({"SCOTT", "HUGE_V"}, false, true), std::runtime_error);
}

// ---------------------------------------------------------------------------------------------------------
// Clusters

TEST_CASE("LoadClusters_WhenIndexCluster_ReadsStorageColumnsAndIndexes")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_clusters ", {ClusterRow("INDEX", {})});
    session.AddRows("FROM sys.all_tab_columns v1",
                    {{"SCOTT", "EMP_CLU", "1", "DEPTNO", "NUMBER", "22", "10", "2", "N"}});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadClusters({"SCOTT", "EMP_CLU"}, false);

    const OraMetaDict::Cluster& cluster = dictionary.LookupCluster("SCOTT", "EMP_CLU");
    CHECK_FALSE(cluster.m_bIsHash);
    CHECK(cluster.m_strSize == "600");
    CHECK(cluster.m_strTablespaceName.GetValue() == "USERS");
    CHECK(cluster.m_nMaxTrans.GetValue() == 255);
    CHECK(cluster.m_strBufferPool.GetValue() == "DEFAULT");
    CHECK_FALSE(cluster.m_bCache);
    const OraMetaDict::Column& column = *cluster.m_Columns.at(1);
    CHECK(column.m_strColumnName == "DEPTNO");
    CHECK(column.m_nDataPrecision == 10);
    CHECK(column.m_nDataLength == 22);
    CHECK_FALSE(column.m_bNullable);
    CHECK(session.Queries().size() > 2);
}

// Bug of the original: the scale of a key column was read from DATA_PRECISION.
TEST_CASE("LoadClusters_WhenKeyColumnHasAScale_ReadsItFromDataScale")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_clusters ", {ClusterRow("HASH", "DEFAULT2")});
    session.AddRows("FROM sys.all_tab_columns v1",
                    {{"SCOTT", "EMP_CLU", "1", "AMOUNT", "NUMBER", "22", "10", "2", "Y"},
                     {"SCOTT", "EMP_CLU", "2", "CODE", "VARCHAR2", "8", {}, {}, "Y"}});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadClusters({"SCOTT", "EMP_CLU"}, false);

    const OraMetaDict::Cluster& cluster = dictionary.LookupCluster("SCOTT", "EMP_CLU");
    CHECK(cluster.m_Columns.at(1)->m_nDataScale == 2);
    CHECK(cluster.m_Columns.at(2)->m_nDataScale == -1);
    CHECK(cluster.m_Columns.at(2)->m_nDataPrecision == -1);
}

TEST_CASE("LoadClusters_WhenHashClusterWithOracleFunction_ReadsNoHashExpression")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_clusters ", {ClusterRow("HASH", "DEFAULT2")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadClusters({"SCOTT", "EMP_CLU"}, false);

    const OraMetaDict::Cluster& cluster = dictionary.LookupCluster("SCOTT", "EMP_CLU");
    CHECK(cluster.m_bIsHash);
    CHECK(cluster.m_strHashKeys == "150");
    CHECK(cluster.m_strHashExpression.empty());
    CHECK(session.Queries().size() == 2);
}

TEST_CASE("LoadClusters_WhenHashExpression_ReadsItTrimmed")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_cluster_hash_expressions", {{"SCOTT", "EMP_CLU", "  mod(deptno, 10) \n"}});
    session.AddRows("FROM sys.all_clusters ", {ClusterRow("HASH", "HASH EXPRESSION")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadClusters({"SCOTT", "EMP_CLU"}, false);

    CHECK(dictionary.LookupCluster("SCOTT", "EMP_CLU").m_strHashExpression == "mod(deptno, 10)");
}

TEST_CASE("LoadClusters_WhenHashExpressionIsMissingOrTooLong_Throws")
{
    FakeDictionarySession missing(OCI8::esvServer19X);
    missing.AddRows("FROM sys.all_cluster_hash_expressions", {});
    missing.AddRows("FROM sys.all_clusters ", {ClusterRow("HASH", "HASH EXPRESSION")});
    FakeDictionarySession tooLong(OCI8::esvServer19X);
    tooLong.AddRows("FROM sys.all_cluster_hash_expressions",
                    {{"SCOTT", "EMP_CLU", std::string(std::size_t{70} * 1024, 'x')}});
    tooLong.AddRows("FROM sys.all_clusters ", {ClusterRow("HASH", "HASH EXPRESSION")});
    Dictionary dictionary1;
    Dictionary dictionary2;
    Loader loader1(missing, dictionary1);
    Loader loader2(tooLong, dictionary2);

    CHECK_THROWS_AS(loader1.LoadClusters({"SCOTT", "EMP_CLU"}, false), std::runtime_error);
    CHECK_THROWS_AS(loader2.LoadClusters({"SCOTT", "EMP_CLU"}, false), std::runtime_error);
}

TEST_CASE("LoadClusters_WhenHashFunctionIsUnknown_Throws")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_clusters ", {ClusterRow("HASH", "OTHER")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_AS(loader.LoadClusters({"SCOTT", "EMP_CLU"}, false), std::runtime_error);
}

TEST_CASE("LoadClusters_WhenNoClusterOnOracle7_SkipsTheColumns")
{
    FakeDictionarySession session(OCI8::esvServer73X);
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadClusters({"SCOTT", "%"}, true);

    REQUIRE(session.Queries().size() == 1);
    const std::string& sql = session.Queries()[0].sql;
    CHECK(Contains(sql, "SELECT /*+RULE*/ "));
    CHECK(Contains(sql, "'DEFAULT',NULL,NULL "));
    CHECK(Contains(sql, "cluster_name like :name"));
}

// ---------------------------------------------------------------------------------------------------------
// Constraints

TEST_CASE("LoadConstraints_WhenCheckConstraintOfALoadedTable_ReadsItAndAttachesItToTheTable")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_cons_columns", {ConstraintColumnRow("EMP_CK", "SAL", "1")});
    session.AddRows("FROM sys.all_constraints", {ConstraintRow("EMP", "C", "EMP_CK", "  sal > 0 \n")});
    Dictionary dictionary;
    dictionary.CreateTable("SCOTT", "EMP");
    Loader loader(session, dictionary);

    loader.LoadConstraints({"SCOTT", "EMP_CK"}, false);

    const auto& constraint = dictionary.LookupConstraint("SCOTT", "EMP_CK");
    CHECK(constraint.m_strType == "C");
    CHECK(constraint.m_strTableName == "EMP");
    CHECK(constraint.m_strStatus == "ENABLED");
    CHECK(constraint.m_strSearchCondition == "sal > 0");
    CHECK(constraint.m_Columns.at(0) == "SAL");
    CHECK_FALSE(constraint.m_bGenerated);
    CHECK_FALSE(constraint.m_bNoValidate);
    CHECK(dictionary.LookupTable("SCOTT", "EMP").m_setConstraints.count("EMP_CK") == 1);
    CHECK(Contains(session.Queries().at(0).sql, "AND constraint_name = :name"));
    CHECK(session.Queries().at(0).binds.at(":name") == "EMP_CK");
}

TEST_CASE("LoadConstraints_WhenFlagsAreSet_ReadsThem")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_cons_columns", {});
    session.AddRows("FROM sys.all_constraints", {{"SCOTT",
                                                  "EMP",
                                                  "U",
                                                  "SYS_C001",
                                                  {},
                                                  {},
                                                  {},
                                                  "DISABLED",
                                                  {},
                                                  "GENERATED NAME",
                                                  "DEFERRABLE",
                                                  "DEFERRED",
                                                  "NOT VALIDATED",
                                                  "RELY",
                                                  "DEPEND ON VIEW"}});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadConstraints({"SCOTT", "SYS_C001"}, false);

    const auto& constraint = dictionary.LookupConstraint("SCOTT", "SYS_C001");
    CHECK(constraint.m_bGenerated);
    CHECK(constraint.m_bDeferrable);
    CHECK(constraint.m_bDeferred);
    CHECK(constraint.m_bNoValidate);
    CHECK(constraint.m_bRely);
    CHECK(constraint.m_bOnView);
}

TEST_CASE("LoadConstraints_WhenServerIs73_ReadsNullForTheFlagsTheServerDoesNotHave")
{
    FakeDictionarySession oracle7(OCI8::esvServer73X);
    FakeDictionarySession oracle19(OCI8::esvServer19X);
    Dictionary dictionary7;
    Dictionary dictionary19;
    Loader loader7(oracle7, dictionary7);
    Loader loader19(oracle19, dictionary19);

    loader7.LoadConstraints({"SCOTT", "EMP%"}, true);
    loader19.LoadConstraints({"SCOTT", "EMP%"}, true);

    const std::string& sql7 = oracle7.Queries().at(0).sql;
    const std::string& sql19 = oracle19.Queries().at(0).sql;
    CHECK(Contains(sql7, "SELECT /*+RULE*/ owner"));
    CHECK(Contains(sql7, "search_condition,NULL,NULL,NULL,NULL,NULL,NULL FROM"));
    CHECK(Contains(sql7, "constraint_name like :name"));
    CHECK(Contains(sql19, "search_condition,generated,deferrable,deferred,validated,rely,view_related FROM"));
    CHECK_FALSE(Contains(sql19, "RULE"));
}

TEST_CASE("LoadConstraints_WhenSearchConditionOverflowsTheBuffer_ReadsItAgainAlone")
{
    const std::string condition(200, 'c');
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_cons_columns", {});
    session.AddRows("SELECT search_condition FROM", {{condition}});
    session.AddRows("FROM sys.all_constraints", {ConstraintRow("EMP", "C", "EMP_CK", condition)});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadConstraints({"SCOTT", "EMP_CK"}, false);

    CHECK(dictionary.LookupConstraint("SCOTT", "EMP_CK").m_strSearchCondition == condition);
    CHECK(session.Queries().at(1).binds.at(":name") == "EMP_CK");
}

TEST_CASE("LoadConstraints_WhenSearchConditionExceeds4K_Throws")
{
    const std::string condition(5000, 'c');
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_cons_columns", {});
    session.AddRows("SELECT search_condition FROM", {{condition}});
    session.AddRows("FROM sys.all_constraints", {ConstraintRow("EMP", "C", "EMP_CK", condition)});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_AS(loader.LoadConstraints({"SCOTT", "EMP_CK"}, false), std::runtime_error);
}

TEST_CASE("LoadConstraints_WhenSearchConditionIsGoneOnRereading_Throws")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_cons_columns", {});
    session.AddRows("SELECT search_condition FROM", {});
    session.AddRows("FROM sys.all_constraints", {ConstraintRow("EMP", "C", "EMP_CK", std::string(200, 'c'))});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_AS(loader.LoadConstraints({"SCOTT", "EMP_CK"}, false), std::runtime_error);
}

TEST_CASE("LoadConstraints_WhenAPrimaryKeyComesBackForEachReference_LoadsItOnce")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_cons_columns", {});
    session.AddRows("FROM sys.all_constraints",
                    {ConstraintRow("DEPT", "P", "DEPT_PK", {}), ConstraintRow("DEPT", "P", "DEPT_PK", {})});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadConstraints({"SCOTT", "%"}, true);

    CHECK(dictionary.LookupConstraint("SCOTT", "DEPT_PK").m_strType == "P");
}

TEST_CASE("LoadConstraints_WhenConstraintIsOnAView_AttachesItToTheView")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_cons_columns", {});
    session.AddRows("FROM sys.all_constraints",
                    {ConstraintRow("EMP_V", "O", "EMP_V_RO", {}), ConstraintRow("EMP_V", "U", "EMP_V_UK", {}),
                     ConstraintRow("NOT_LOADED", "U", "OTHER_UK", {})});
    Dictionary dictionary;
    dictionary.CreateView("SCOTT", "EMP_V");
    Loader loader(session, dictionary);

    loader.LoadConstraints({"SCOTT", "%"}, true);

    const auto& view = dictionary.LookupView("SCOTT", "EMP_V");
    CHECK(view.m_strViewConstraint == "EMP_V_RO");
    CHECK(view.m_setConstraints == std::set<std::string>{"EMP_V_UK"});
    CHECK(dictionary.LookupConstraint("SCOTT", "OTHER_UK").m_strTableName == "NOT_LOADED");
}

TEST_CASE("LoadRefFkConstraints_WhenTableIsReferenced_LoadsTheForeignKeysThatReferenceIt")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_cons_columns", {ConstraintColumnRow("EMP_DEPT_FK", "DEPTNO", "1")});
    session.AddRows("FROM sys.all_constraints", {{"SCOTT",
                                                  "EMP",
                                                  "R",
                                                  "EMP_DEPT_FK",
                                                  "SCOTT",
                                                  "DEPT_PK",
                                                  "CASCADE",
                                                  "ENABLED",
                                                  {},
                                                  "USER NAME",
                                                  "NOT DEFERRABLE",
                                                  "IMMEDIATE",
                                                  "VALIDATED",
                                                  {},
                                                  {}}});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadRefFkConstraints({"SCOTT", "DEPT"}, false);

    const auto& constraint = dictionary.LookupConstraint("SCOTT", "EMP_DEPT_FK");
    CHECK(constraint.m_strRConstraintName == "DEPT_PK");
    CHECK(constraint.m_strDeleteRule == "CASCADE");
    CHECK(constraint.m_Columns.at(0) == "DEPTNO");
    CHECK(Contains(session.Queries().at(0).sql, "v2.r_constraint_name = v1.constraint_name"));
    CHECK(Contains(session.Queries().at(0).sql, "v1.table_name = :name"));
    CHECK(Contains(session.Queries().at(1).sql, "FROM sys.all_cons_columns v3,"));
}

// ---------------------------------------------------------------------------------------------------------
// Indexes

TEST_CASE("LoadIndexes_WhenIndexOfALoadedTable_ReadsItsColumnsAndStorage")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_indexes ",
                    {IndexRow("EMP_PK", "NORMAL", "NO"), IndexColumnRow("EMP_PK", "EMPNO", "1"),
                     IndexColumnRow("EMP_PK", "ENAME", "2")});
    Dictionary dictionary;
    dictionary.CreateTable("SCOTT", "EMP");
    Loader loader(session, dictionary);

    loader.LoadIndexes({"SCOTT", "EMP_PK"}, false);

    const auto& index = dictionary.LookupIndex("SCOTT", "EMP_PK");
    CHECK(index.m_Type == OraMetaDict::IndexType::Normal);
    CHECK_FALSE(index.m_bReverse);
    CHECK(index.m_bUniqueness);
    CHECK(index.m_Columns == std::map<int, std::string>{{0, "EMPNO"}, {1, "ENAME"}});
    CHECK(index.m_strTablespaceName.GetValue() == "USERS");
    CHECK(index.m_nNextExtent.GetValue() == 131072);
    CHECK(index.m_nPctFree.GetValue() == 10);
    CHECK(index.m_nMaxTrans.GetValue() == 255);
    CHECK(index.m_nPctUsed.IsNull());
    CHECK(index.m_bLogging.GetValue());
    CHECK_FALSE(index.m_bIndexCompression);
    CHECK(dictionary.LookupTable("SCOTT", "EMP").m_setIndexes.count("SCOTT.EMP_PK") == 1);
    CHECK(Contains(session.Queries().at(0).sql, "WHERE owner = :owner AND index_name = :name"));
}

TEST_CASE("LoadIndexes_WhenTypeIsReverse_ReadsTheTypeAndTheReverseFlag")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_indexes ", {IndexRow("EMP_I1", "NORMAL/REV", "NO"),
                                              IndexRow("EMP_I2", "FUNCTION-BASED NORMAL/REV", "NO"),
                                              IndexRow("EMP_I3", "BITMAP", "NO")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadIndexes({"SCOTT", "EMP%"}, true);

    CHECK(dictionary.LookupIndex("SCOTT", "EMP_I1").m_Type == OraMetaDict::IndexType::Normal);
    CHECK(dictionary.LookupIndex("SCOTT", "EMP_I1").m_bReverse);
    CHECK(dictionary.LookupIndex("SCOTT", "EMP_I2").m_Type == OraMetaDict::IndexType::FunctionBased);
    CHECK(dictionary.LookupIndex("SCOTT", "EMP_I2").m_bReverse);
    CHECK(dictionary.LookupIndex("SCOTT", "EMP_I3").m_Type == OraMetaDict::IndexType::Bitmap);
    CHECK_FALSE(dictionary.LookupIndex("SCOTT", "EMP_I3").m_bReverse);
}

TEST_CASE("LoadIndexes_WhenTypeIsUnknown_Throws")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_indexes ", {IndexRow("EMP_I1", "LOB", "NO")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_AS(loader.LoadIndexes({"SCOTT", "EMP_I1"}, false), std::runtime_error);
}

TEST_CASE("LoadIndexes_WhenFunctionBased_KeepsTheExpressionsOverTheHiddenColumns")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_ind_expressions", {{"1", "UPPER(\"ENAME\")"}});
    session.AddRows("FROM sys.all_indexes ",
                    {IndexRow("EMP_FI", "FUNCTION-BASED NORMAL", "NO"),
                     IndexColumnRow("EMP_FI", "SYS_NC00009$", "1"), IndexColumnRow("EMP_FI", "EMPNO", "2")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadIndexes({"SCOTT", "EMP_FI"}, false);

    const auto& index = dictionary.LookupIndex("SCOTT", "EMP_FI");
    CHECK(index.m_Columns == std::map<int, std::string>{{0, "UPPER(\"ENAME\")"}, {1, "EMPNO"}});
    CHECK(index.m_isExpression == std::map<int, bool>{{0, true}});
}

TEST_CASE("LoadIndexes_WhenExpressionOverflowsTheBuffer_Throws")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_ind_expressions", {{"1", std::string(5000, 'x')}});
    session.AddRows("FROM sys.all_indexes ", {IndexRow("EMP_FI", "FUNCTION-BASED BITMAP", "NO")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_AS(loader.LoadIndexes({"SCOTT", "EMP_FI"}, false), std::runtime_error);
}

TEST_CASE("LoadIndexes_WhenTwoColumnsOfANormalIndexShareAPosition_Throws")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_indexes ",
                    {IndexRow("EMP_PK", "NORMAL", "NO"), IndexColumnRow("EMP_PK", "EMPNO", "1"),
                     IndexColumnRow("EMP_PK", "ENAME", "1")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_AS(loader.LoadIndexes({"SCOTT", "EMP_PK"}, false), std::runtime_error);
}

TEST_CASE("LoadIndexes_WhenTableIsNotLoaded_LeavesTheIndexUnattached")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_indexes ", {IndexRow("EMP_PK", "NORMAL", "NO")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadIndexes({"SCOTT", "EMP_PK"}, false);

    CHECK(dictionary.LookupIndex("SCOTT", "EMP_PK").m_strTableName == "EMP");
}

TEST_CASE("LoadIndexes_WhenServerIs73_SubstitutesTheColumnsTheServerDoesNotHave")
{
    FakeDictionarySession session(OCI8::esvServer73X);
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadIndexes({"SCOTT", "EMP%"}, true);

    const std::string& sql = session.Queries().at(0).sql;
    CHECK(Contains(sql, "SELECT /*+RULE*/ 1,owner,index_name,'NORMAL',"));
    CHECK(Contains(sql, "'N','N','YES',NULL,To_Number(NULL),NULL,NULL,NULL,'NO','DEFAULT',NULL,NULL FROM"));
    CHECK(Contains(sql, "AND index_name like :name"));
}

TEST_CASE("LoadClusters_WhenClusterOfAnotherSchemaAndTheDbaViewsAreDenied_ThrowsWhatToDoInstead")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_clusters ", {ClusterRow("INDEX", {})});
    session.FailOn("FROM dba_indexes", 942);
    Dictionary dictionary;
    Loader loader(session, dictionary);

    std::string message;
    try {
        loader.LoadClusters({"SCOTT", "EMP_CLU"}, false);
    } catch (const std::runtime_error& error) {
        message = error.what();
    }

    CHECK(Contains(message, "Reconnect as schema owner"));
}

TEST_CASE("LoadClusters_WhenTheDbaViewsFailOtherwise_LetsTheErrorGoUp")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_clusters ", {ClusterRow("INDEX", {})});
    session.FailOn("FROM dba_indexes", 1031);
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_AS(loader.LoadClusters({"SCOTT", "EMP_CLU"}, false), FakeServerError);
}

TEST_CASE("LoadIndexes_WhenPartitionedByRangeWithoutSubpartitions_ReadsNoSubpartitioning")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_part_indexes", {PartitionInfoRow("RANGE", "NONE", {})});
    session.AddRows("FROM sys.all_part_key_columns", {{"HIREDATE"}});
    session.AddRows("FROM sys.all_ind_partitions", {PartitionRow("P", "P2020", {})});
    session.AddRows("FROM sys.all_indexes ", {IndexRow("EMP_I1", "NORMAL", "YES")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadIndexes({"SCOTT", "EMP_I1"}, false);

    const auto& index = dictionary.LookupIndex("SCOTT", "EMP_I1");
    CHECK(index.m_PartitioningType == OraMetaDict::PartitioningType::Range);
    CHECK(index.m_subpartitioningType == OraMetaDict::PartitioningType::None);
    CHECK(index.m_bLocal);
    CHECK(index.m_PartKeyColumns == std::vector<std::string>{"HIREDATE"});
    REQUIRE(index.m_Partitions.size() == 1);
    CHECK(index.m_Partitions.at(0)->m_strName == "P2020");
    CHECK_FALSE(Contains(session.Queries().at(3).sql, "all_ind_subpartitions"));
}

TEST_CASE("LoadIndexes_WhenPartitionDefaultsAreGiven_ReadsTheExtentsInBlocksAndSkipsTheDefaults")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_part_indexes", {PartitionInfoRow("HASH", "NONE", {})});
    session.AddRows("FROM sys.all_indexes ", {IndexRow("EMP_I1", "NORMAL", "YES")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadIndexes({"SCOTT", "EMP_I1"}, false);

    const auto& index = dictionary.LookupIndex("SCOTT", "EMP_I1");
    CHECK(index.m_nInitialExtent.GetValue() == 8 * 8192);
    CHECK(index.m_nNextExtent.GetValue() == 131072);
    CHECK(index.m_nMinExtents.GetValue() == 1);
    CHECK(index.m_nMaxExtents.GetValue() == 2147483645);
    CHECK(index.m_nPctIncrease.GetValue() == 0);
    CHECK_FALSE(index.m_nPctIncrease.IsNull());
    CHECK(index.m_nFreeLists.GetValue() == 1);
    CHECK(index.m_nFreeListGroups.GetValue() == 2);
    CHECK(index.m_strBufferPool.GetValue() == "KEEP");
    CHECK(index.m_interval.empty());
}

TEST_CASE("LoadIndexes_WhenCompositeLocalIndex_AttachesEachSubpartitionToItsPartition")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_part_indexes", {PartitionInfoRow("RANGE", "HASH", {})});
    session.AddRows("FROM sys.all_ind_partitions",
                    {PartitionRow("P", "P1", {}), PartitionRow("P", "P2", {}),
                     PartitionRow("S", "P1", "P1_S1"), PartitionRow("S", "P1", "P1_S2"),
                     PartitionRow("S", "P2", "P2_S1")});
    session.AddRows("FROM sys.all_indexes ", {IndexRow("EMP_I1", "NORMAL", "YES")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadIndexes({"SCOTT", "EMP_I1"}, false);

    const auto& index = dictionary.LookupIndex("SCOTT", "EMP_I1");
    CHECK(index.m_subpartitioningType == OraMetaDict::PartitioningType::Hash);
    REQUIRE(index.m_Partitions.size() == 2);
    CHECK(index.m_Partitions.at(0)->m_subpartitions.size() == 2);
    CHECK(index.m_Partitions.at(1)->m_subpartitions.at(0)->m_strName == "P2_S1");
    CHECK_FALSE(index.m_Partitions.at(0)->m_bLogging.GetValue());
    CHECK(index.m_Partitions.at(0)->m_bCompression.IsNull());
    CHECK(index.m_Partitions.at(0)->m_strHighValue == "MAXVALUE");
}

TEST_CASE("LoadIndexes_WhenSubpartitionHasNoParent_Throws")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_part_indexes", {PartitionInfoRow("RANGE", "HASH", {})});
    session.AddRows("FROM sys.all_ind_partitions", {PartitionRow("S", "SYS_P1", "SYS_SUBP1")});
    session.AddRows("FROM sys.all_indexes ", {IndexRow("EMP_I1", "NORMAL", "YES")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    CHECK_THROWS_AS(loader.LoadIndexes({"SCOTT", "EMP_I1"}, false), std::runtime_error);
}

TEST_CASE("LoadIndexes_WhenSubpartitionOfAnIntervalPartitionHasNoParent_DropsIt")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("FROM sys.all_part_indexes",
                    {PartitionInfoRow("RANGE", "HASH", "NUMTOYMINTERVAL(1,'MONTH')")});
    session.AddRows("FROM sys.all_ind_partitions", {PartitionRow("S", "SYS_P1", "SYS_SUBP1")});
    session.AddRows("FROM sys.all_indexes ", {IndexRow("EMP_I1", "NORMAL", "YES")});
    Dictionary dictionary;
    Loader loader(session, dictionary);

    loader.LoadIndexes({"SCOTT", "EMP_I1"}, false);

    CHECK(dictionary.LookupIndex("SCOTT", "EMP_I1").m_Partitions.empty());
}

TEST_CASE("LoadIndexes_WhenIotTop_ReadsTheOverflowSegmentOfItsTable")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("sys.all_tables v2", {{"SYS_IOT_OVER_1",
                                           "50",
                                           "2",
                                           "USERS",
                                           "1",
                                           "255",
                                           "65536",
                                           "65536",
                                           "1",
                                           "2147483645",
                                           {},
                                           "1",
                                           "1",
                                           "10",
                                           "40",
                                           "NO",
                                           "DEFAULT"}});
    session.AddRows("FROM sys.all_part_indexes", {PartitionInfoRow("RANGE", "NONE", {})});
    session.AddRows("sys.all_tab_partitions WHERE", {{"P1",
                                                      "USERS",
                                                      "10",
                                                      "40",
                                                      "1",
                                                      "255",
                                                      "65536",
                                                      "65536",
                                                      "1",
                                                      "2147483645",
                                                      {},
                                                      "1",
                                                      "1",
                                                      "YES",
                                                      {},
                                                      "DEFAULT"}});
    session.AddRows("FROM sys.all_indexes ", {IndexRow("EMP_PK", "IOT - TOP", "YES")});
    Dictionary dictionary;
    dictionary.CreateTable("SCOTT", "EMP");
    Loader loader(session, dictionary);

    loader.LoadIndexes({"SCOTT", "EMP_PK"}, false);

    const auto& index = dictionary.LookupIndex("SCOTT", "EMP_PK");
    CHECK(index.m_IOTOverflow_PCTThreshold == 50);
    CHECK(dictionary.LookupTable("SCOTT", "EMP").m_IOTOverflow_includeColumn == 2);
    CHECK(index.m_IOTOverflow_Storage.m_strTablespaceName.GetValue() == "USERS");
    CHECK(index.m_IOTOverflow_Storage.m_nPctUsed.GetValue() == 40);
    CHECK_FALSE(index.m_IOTOverflow_Storage.m_bLogging.GetValue());
    REQUIRE(index.m_IOTOverflowPartitions.size() == 1);
    CHECK(index.m_IOTOverflowPartitions.at(0)->m_nPctUsed.GetValue() == 40);
    CHECK(index.m_IOTOverflowPartitions.at(0)->m_bLogging.GetValue());
}

TEST_CASE("ReadPartitionDefault_WhenTheColumnIsNullOrDefault_ReturnsNothing")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows("SELECT", {{{}, "DEFAULT", "12K", "0"}});
    DictionaryQuery cur(session, "SELECT");
    cur.Execute();
    REQUIRE(cur.Fetch());

    CHECK_FALSE(Loader::ReadPartitionDefault(cur, 0).has_value());
    CHECK_FALSE(Loader::ReadPartitionDefault(cur, 1).has_value());
    CHECK(Loader::ReadPartitionDefault(cur, 2) == 12);
    CHECK(Loader::ReadPartitionDefault(cur, 3) == 0);
}
