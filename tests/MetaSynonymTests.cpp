// MetaSynonym: the CREATE SYNONYM and CREATE DATABASE LINK statements, public or owned by a schema.
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/MetaSynonym.h"
#include "MetaDictionary/TextOutput.h"
#include "ShippedLanguages.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <string>

using OraMetaDict::DBLink;
using OraMetaDict::Dictionary;
using OraMetaDict::Synonym;
using OraMetaDict::TextOutputInMEM;
using OraMetaDict::WriteSettings;

namespace {

// The object a synonym stands for.
struct Target {
    const char* owner;
    const char* name;
};

class SynonymFixture {
public:
    WriteSettings& Settings() { return m_settings; }
    TextOutputInMEM& Out() { return m_out; }

    Synonym& AddSynonym(const char* owner, const char* name, Target target)
    {
        Synonym& synonym = m_dict.CreateSynonym(owner, name);
        synonym.SetOwner(owner);
        synonym.SetName(name);
        synonym.m_strRefOwner = target.owner;
        synonym.m_strRefName = target.name;
        return synonym;
    }

    DBLink& AddLink(const char* owner, const char* name)
    {
        DBLink& link = m_dict.CreateDBLink(owner, name);
        link.SetOwner(owner);
        link.SetName(name);
        return link;
    }

    std::string Text(const OraMetaDict::DbObject& object)
    {
        m_out.Erase();
        object.Write(m_out, m_settings);
        return {m_out.GetData(), static_cast<std::size_t>(m_out.GetLength())};
    }

private:
    ShippedLanguages m_languages;
    TextOutputInMEM m_out{false};
    WriteSettings m_settings;
    Dictionary m_dict;
};

} // namespace

TEST_CASE("Synonym_Write_WhenOwnedBySchema_WritesSynonymWithPrompt")
{
    SynonymFixture fixture;
    const Synonym& synonym = fixture.AddSynonym("SCOTT", "EMP_SYN", {"SCOTT", "EMP"});

    CHECK(fixture.Text(synonym) == "PROMPT CREATE SYNONYM EMP_SYN\n"
                                   "CREATE SYNONYM EMP_SYN FOR EMP;\n");
}

TEST_CASE("Synonym_Write_WhenTargetHasAnotherOwnerAndLink_QualifiesTarget")
{
    SynonymFixture fixture;
    Synonym& synonym = fixture.AddSynonym("SCOTT", "EMP_SYN", {"HR", "EMPLOYEES"});
    synonym.m_strRefDBLink = "REMOTE";
    fixture.Settings().m_GeneratePrompts = false;
    fixture.Settings().m_EndOfShortStatement = "\n/";

    CHECK(fixture.Text(synonym) == "CREATE SYNONYM EMP_SYN FOR HR.EMPLOYEES@REMOTE\n/\n");
}

TEST_CASE("Synonym_Write_WhenSchemaNameIsWritten_QualifiesBothNames")
{
    SynonymFixture fixture;
    const Synonym& synonym = fixture.AddSynonym("SCOTT", "EMP_SYN", {"SCOTT", "EMP"});
    fixture.Settings().m_ShemaName = true;

    CHECK(fixture.Text(synonym) == "PROMPT CREATE SYNONYM SCOTT.EMP_SYN\n"
                                   "CREATE SYNONYM SCOTT.EMP_SYN FOR SCOTT.EMP;\n");
}

TEST_CASE("Synonym_Write_WhenPublic_WritesPublicSynonymWithoutOwner")
{
    SynonymFixture fixture;
    const Synonym& synonym = fixture.AddSynonym("PUBLIC", "EMP", {"SCOTT", "EMP"});
    fixture.Settings().m_ShemaName = true;

    CHECK(fixture.Text(synonym) == "PROMPT CREATE PUBLIC SYNONYM EMP\n"
                                   "CREATE PUBLIC SYNONYM EMP FOR SCOTT.EMP;\n");
}

TEST_CASE("Synonym_Properties_WhenCreated_IsLight")
{
    SynonymFixture fixture;
    const Synonym& synonym = fixture.AddSynonym("SCOTT", "EMP_SYN", {"SCOTT", "EMP"});

    CHECK(synonym.IsLight());
    CHECK_FALSE(synonym.IsGrantable());
    CHECK(std::string(synonym.GetTypeStr()) == "SYNONYM");
}

TEST_CASE("DBLink_Write_WhenOnlyNameIsKnown_WritesBareLink")
{
    SynonymFixture fixture;
    const DBLink& link = fixture.AddLink("SCOTT", "REMOTE");

    CHECK(fixture.Text(link) == "PROMPT CREATE DATABASE LINK REMOTE\n"
                                "CREATE DATABASE LINK REMOTE;\n"
                                "\n");
}

TEST_CASE("DBLink_Write_WhenUserPasswordAndHostAreKnown_WritesConnectAndUsing")
{
    SynonymFixture fixture;
    DBLink& link = fixture.AddLink("SCOTT", "REMOTE");
    link.m_strUser = "HR";
    link.m_strPassword = "secret";
    link.m_strHost = "orcl";
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(link) == "CREATE DATABASE LINK REMOTE\n"
                                "  CONNECT TO HR IDENTIFIED BY secret USING 'orcl';\n"
                                "\n");
}

TEST_CASE("DBLink_Write_WhenPasswordIsUnknown_WritesNotAccessible")
{
    SynonymFixture fixture;
    DBLink& link = fixture.AddLink("SCOTT", "REMOTE");
    link.m_strUser = "HR";
    link.m_strHost = "orcl";
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(link) == "CREATE DATABASE LINK REMOTE\n"
                                "  CONNECT TO HR IDENTIFIED BY 'NOT ACCESSIBLE' USING 'orcl';\n"
                                "\n");
}

TEST_CASE("DBLink_Write_WhenOnlyHostIsKnown_WritesUsing")
{
    SynonymFixture fixture;
    DBLink& link = fixture.AddLink("SCOTT", "REMOTE");
    link.m_strHost = "orcl";
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(link) == "CREATE DATABASE LINK REMOTE\n"
                                "  USING 'orcl';\n"
                                "\n");
}

TEST_CASE("DBLink_Write_WhenUserWithoutHost_RestoresTheIndent")
{
    SynonymFixture fixture;
    DBLink& link = fixture.AddLink("SCOTT", "REMOTE");
    link.m_strUser = "HR";
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(link) == "CREATE DATABASE LINK REMOTE\n"
                                "  CONNECT TO HR IDENTIFIED BY 'NOT ACCESSIBLE';\n"
                                "\n");
    fixture.Out().PutLine("NEXT");
    CHECK(std::string(fixture.Out().GetData()) == "CREATE DATABASE LINK REMOTE\n"
                                                  "  CONNECT TO HR IDENTIFIED BY 'NOT ACCESSIBLE';\n"
                                                  "\n"
                                                  "NEXT\n");
}

TEST_CASE("DBLink_Write_WhenPublic_WritesPublicLinkWithoutOwner")
{
    SynonymFixture fixture;
    const DBLink& link = fixture.AddLink("PUBLIC", "REMOTE");
    fixture.Settings().m_ShemaName = true;

    CHECK(fixture.Text(link) == "PROMPT CREATE PUBLIC DATABASE LINK REMOTE\n"
                                "CREATE PUBLIC DATABASE LINK REMOTE;\n"
                                "\n");
}

TEST_CASE("DBLink_Write_WhenSchemaNameIsWritten_WritesNoOwner")
{
    SynonymFixture fixture;
    const DBLink& link = fixture.AddLink("SCOTT", "REMOTE");
    fixture.Settings().m_ShemaName = true;

    CHECK(fixture.Text(link) == "PROMPT CREATE DATABASE LINK REMOTE\n"
                                "CREATE DATABASE LINK REMOTE;\n"
                                "\n");
}

TEST_CASE("DBLink_Properties_WhenCreated_IsLight")
{
    SynonymFixture fixture;
    const DBLink& link = fixture.AddLink("SCOTT", "REMOTE");

    CHECK(link.IsLight());
    CHECK(std::string(link.GetTypeStr()) == "DATABASE LINK");
}
