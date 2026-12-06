// Loader: the queries it sends to the data dictionary for the server release, and the objects it builds from
// the rows. Characterization tests written when the loaders moved from OCI8 to DictionarySession
// (2026-12-06): they hold the behaviour of the original loaders.
#include "FakeDictionarySession.h"
#include "MetaDictionary/Loader.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/MetaSynonym.h"
#include "OCI8/ServerVersion.h"

#include <doctest/doctest.h>

#include <stdexcept>
#include <string>

using OraMetaDict::Dictionary;
using OraMetaDict::Loader;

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

    loader.LoadSynonyms("SCOTT", "EMP%", true);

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

    loader.LoadSynonyms("SCOTT", "EMP_SYN", false);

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

    loader.LoadDBLinks("SCOTT", "REMOTE", false);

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

    loader.LoadDBLinks("HR", "REM%", true);

    const FakeQuery& query = session.Queries().back();
    CHECK(Contains(query.sql, "db_link like :name AND owner = :owner"));
    CHECK(query.binds.at(":owner") == "HR");
    CHECK(dictionary.LookupDBLink("HR", "REMOTE").m_strPassword.empty());
}
