// MetaGrant: the object privileges a grantor (the schema that owns the objects) or a grantee (the user or
// role that receives them) holds, and the GRANT statements written for them.
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaGrant.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/TextOutput.h"
#include "ShippedLanguages.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <string>
#include <vector>

using OraMetaDict::Dictionary;
using OraMetaDict::Grant;
using OraMetaDict::Grantee;
using OraMetaDict::Grantor;
using OraMetaDict::TextOutputInMEM;
using OraMetaDict::WriteSettings;
using OraMetaDict::XAlreadyExists;
using OraMetaDict::XNotFound;

namespace {

// EnumGrants hands each grant to this callback with the list as its parameter.
void CollectGrant(const Grant& grant, void* param)
{
    static_cast<std::vector<std::string>*>(param)->push_back(grant.m_strGrantee + ":" + grant.m_strName);
}

class GrantFixture {
public:
    Dictionary& Dict() { return m_dict; }
    WriteSettings& Settings() { return m_settings; }

    Grant& AddGrant(const char* owner, const char* name, const char* grantee)
    {
        Grant& grant = m_dict.LookupGrantor(owner).CreateGrant(grantee, name);
        grant.m_strOwner = owner;
        grant.m_strName = name;
        grant.m_strGrantee = grantee;
        return grant;
    }

    std::string GrantText(const Grant& grant)
    {
        m_out.Erase();
        grant.Write(m_out, m_settings);
        return Text();
    }

    std::string ContainerText(const OraMetaDict::GrantContainer& container)
    {
        m_out.Erase();
        container.Write(m_out, m_settings);
        return Text();
    }

    std::string ObjectGrantsText(const Grantor& grantor, const char* name)
    {
        m_out.Erase();
        grantor.WriteObjectGrants(name, m_out, m_settings);
        return Text();
    }

private:
    [[nodiscard]] std::string Text() const
    {
        return {m_out.GetData(), static_cast<std::size_t>(m_out.GetLength())};
    }

    ShippedLanguages m_languages;
    TextOutputInMEM m_out{false};
    WriteSettings m_settings;
    Dictionary m_dict;
};

bool CreateTwiceThrowsAlreadyExists(Grantor& grantor)
{
    grantor.CreateGrant("HR", "EMP");
    try {
        grantor.CreateGrant("HR", "EMP");
    } catch (const XAlreadyExists&) {
        return true;
    }
    return false;
}

bool LookupThrowsNotFound(Grantor& grantor, const char* grantee, const char* object)
{
    try {
        grantor.LookupGrant(grantee, object);
    } catch (const XNotFound&) {
        return true;
    }
    return false;
}

} // namespace

TEST_CASE("Grant_Write_WhenPrivilegesAreGranted_WritesOneGrantStatement")
{
    GrantFixture fixture;
    fixture.Dict().CreateGrantor("SCOTT");
    Grant& grant = fixture.AddGrant("SCOTT", "EMP", "HR");
    grant.m_privileges.insert("UPDATE");
    grant.m_privileges.insert("SELECT");

    CHECK(fixture.GrantText(grant) == "GRANT SELECT,UPDATE ON EMP TO HR;\n");
}

TEST_CASE("Grant_Write_WhenSchemaNameIsWritten_QualifiesTheObject")
{
    GrantFixture fixture;
    fixture.Dict().CreateGrantor("SCOTT");
    Grant& grant = fixture.AddGrant("SCOTT", "EMP", "HR");
    grant.m_privileges.insert("SELECT");
    fixture.Settings().m_ShemaName = true;
    fixture.Settings().m_EndOfShortStatement = "\n/";

    CHECK(fixture.GrantText(grant) == "GRANT SELECT ON SCOTT.EMP TO HR\n/\n");
}

TEST_CASE("Grant_Write_WhenPrivilegesHaveAdminOption_WritesWithGrantOption")
{
    GrantFixture fixture;
    fixture.Dict().CreateGrantor("SCOTT");
    Grant& grant = fixture.AddGrant("SCOTT", "EMP", "HR");
    grant.m_privileges.insert("SELECT");
    grant.m_privilegesWithAdminOption.insert("INSERT");
    grant.m_privilegesWithAdminOption.insert("DELETE");

    CHECK(fixture.GrantText(grant) == "GRANT SELECT ON EMP TO HR;\n"
                                      "GRANT DELETE,INSERT ON EMP TO HR WITH GRANT OPTION;\n");
}

TEST_CASE("Grant_Write_WhenColumnPrivilegesAreGranted_WritesColumnLists")
{
    GrantFixture fixture;
    fixture.Dict().CreateGrantor("SCOTT");
    Grant& grant = fixture.AddGrant("SCOTT", "EMP", "HR");
    grant.m_colPrivileges["UPDATE"].insert("SAL");
    grant.m_colPrivileges["UPDATE"].insert("COMM");
    grant.m_colPrivileges["INSERT"].insert("ENAME");
    grant.m_colPrivilegesWithAdminOption["REFERENCES"].insert("EMPNO");

    CHECK(fixture.GrantText(grant) == "GRANT INSERT(ENAME), UPDATE(COMM, SAL) ON EMP TO HR;\n"
                                      "GRANT REFERENCES(EMPNO) ON EMP TO HR WITH GRANT OPTION;\n");
}

TEST_CASE("Grant_Write_WhenDequeueIsGranted_AlsoWritesQueuePrivilegeCall")
{
    GrantFixture fixture;
    fixture.Dict().CreateGrantor("SCOTT");
    Grant& grant = fixture.AddGrant("SCOTT", "EMP_Q", "HR");
    grant.m_privileges.insert("DEQUEUE");
    grant.m_privilegesWithAdminOption.insert("DEQUEUE");

    CHECK(fixture.GrantText(grant) ==
          "GRANT DEQUEUE ON EMP_Q TO HR;\n"
          "exec Dbms_Aqadm.Grant_Queue_Privilege('dequeue', 'EMP_Q','HR', FALSE);\n"
          "GRANT DEQUEUE ON EMP_Q TO HR WITH GRANT OPTION;\n"
          "exec Dbms_Aqadm.Grant_Queue_Privilege('dequeue', 'EMP_Q','HR', TRUE);\n");
}

TEST_CASE("Grant_Write_WhenEnqueueIsGranted_WritesQueuePrivilegeCallLikeDequeue")
{
    GrantFixture fixture;
    fixture.Dict().CreateGrantor("SCOTT");
    Grant& grant = fixture.AddGrant("SCOTT", "EMP_Q", "HR");
    grant.m_privileges.insert("ENQUEUE");
    grant.m_privilegesWithAdminOption.insert("ENQUEUE");

    CHECK(fixture.GrantText(grant) ==
          "GRANT ENQUEUE ON EMP_Q TO HR;\n"
          "exec Dbms_Aqadm.Grant_Queue_Privilege('enqueue', 'EMP_Q','HR', FALSE);\n"
          "GRANT ENQUEUE ON EMP_Q TO HR WITH GRANT OPTION;\n"
          "exec Dbms_Aqadm.Grant_Queue_Privilege('enqueue', 'EMP_Q','HR', TRUE);\n");
}

TEST_CASE("Grant_Write_WhenNothingIsGranted_WritesNothing")
{
    GrantFixture fixture;
    fixture.Dict().CreateGrantor("SCOTT");
    const Grant& grant = fixture.AddGrant("SCOTT", "EMP", "HR");

    CHECK(fixture.GrantText(grant).empty());
}

TEST_CASE("CreateGrant_WhenGrantExists_ThrowsAlreadyExists")
{
    Dictionary dict;

    CHECK(CreateTwiceThrowsAlreadyExists(dict.CreateGrantor("SCOTT")));
}

TEST_CASE("LookupGrant_WhenGrantExists_ReturnsIt")
{
    Dictionary dict;
    Grantor& grantor = dict.CreateGrantor("SCOTT");
    Grant& grant = grantor.CreateGrant("HR", "EMP");

    CHECK(&grantor.LookupGrant("HR", "EMP") == &grant);
}

TEST_CASE("LookupGrant_WhenGrantIsMissing_ThrowsNotFound")
{
    Dictionary dict;
    Grantor& grantor = dict.CreateGrantor("SCOTT");
    grantor.CreateGrant("HR", "EMP");

    CHECK(LookupThrowsNotFound(grantor, "HR", "DEPT"));
    CHECK(LookupThrowsNotFound(grantor, "OE", "EMP"));
}

TEST_CASE("GrantContainer_Write_WhenSeveralGrants_WritesThemInKeyOrder")
{
    GrantFixture fixture;
    const Grantor& grantor = fixture.Dict().CreateGrantor("SCOTT");
    fixture.AddGrant("SCOTT", "EMP", "OE").m_privileges.insert("SELECT");
    fixture.AddGrant("SCOTT", "DEPT", "HR").m_privileges.insert("SELECT");
    fixture.AddGrant("SCOTT", "EMP", "HR").m_privileges.insert("INSERT");

    CHECK(fixture.ContainerText(grantor) == "GRANT SELECT ON DEPT TO HR;\n"
                                            "GRANT INSERT ON EMP TO HR;\n"
                                            "GRANT SELECT ON EMP TO OE;\n");
}

TEST_CASE("EnumGrants_WhenSeveralGrants_VisitsThemInKeyOrder")
{
    Dictionary dict;
    Grantee& grantee = dict.CreateGrantee("HR");
    grantee.CreateGrant("SCOTT", "EMP").m_strGrantee = "HR";
    grantee.CreateGrant("BLAKE", "SALES").m_strGrantee = "HR";
    grantee.LookupGrant("SCOTT", "EMP").m_strName = "EMP";
    grantee.LookupGrant("BLAKE", "SALES").m_strName = "SALES";
    std::vector<std::string> visited;

    grantee.EnumGrants(CollectGrant, &visited);

    CHECK(visited == std::vector<std::string>{"HR:SALES", "HR:EMP"});
}

TEST_CASE("WriteObjectGrants_WhenGrantorHasGrantsOnSeveralObjects_WritesOnlyThoseOfTheObject")
{
    GrantFixture fixture;
    const Grantor& grantor = fixture.Dict().CreateGrantor("SCOTT");
    fixture.AddGrant("SCOTT", "EMP", "OE").m_privileges.insert("SELECT");
    fixture.AddGrant("SCOTT", "DEPT", "HR").m_privileges.insert("SELECT");
    fixture.AddGrant("SCOTT", "EMP", "HR").m_privileges.insert("INSERT");

    CHECK(fixture.ObjectGrantsText(grantor, "EMP") == "GRANT INSERT ON EMP TO HR;\n"
                                                      "GRANT SELECT ON EMP TO OE;\n");
    CHECK(fixture.ObjectGrantsText(grantor, "BONUS").empty());
}

TEST_CASE("Grantor_And_Grantee_HaveTheirTypeNames")
{
    Dictionary dict;

    CHECK(std::string(dict.CreateGrantor("SCOTT").GetTypeStr()) == "GRANTOR");
    CHECK(std::string(dict.CreateGrantee("HR").GetTypeStr()) == "GRANTEE");
}
