// MetaTrigger: the CREATE OR REPLACE TRIGGER statement, rebuilt from the description the dictionary keeps
// (trigger and table names qualified as the settings ask) for a table or view trigger, copied as it is for
// a schema or database trigger.
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaTrigger.h"
#include "MetaDictionary/TextOutput.h"
#include "ShippedLanguages.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <stdexcept>
#include <string>

using OraMetaDict::Dictionary;
using OraMetaDict::TextOutputInMEM;
using OraMetaDict::Trigger;
using OraMetaDict::WriteSettings;

namespace {

// What Write returns and what it writes.
struct Written {
    int headerLines;
    std::string text;
};

class TriggerFixture {
public:
    WriteSettings& Settings() { return m_settings; }

    Trigger& AddTrigger(const char* owner, const char* name, const std::string& description)
    {
        Trigger& trigger = m_dict.CreateTrigger(owner, name);
        trigger.SetOwner(owner);
        trigger.SetName(name);
        trigger.m_strTableOwner = "SCOTT";
        trigger.m_strTableName = "EMP";
        trigger.m_strBaseObjectType = "TABLE";
        trigger.m_strActionType = "PL/SQL     ";
        trigger.m_strDescription = description;
        trigger.m_strTriggerBody = "BEGIN\n  NULL;\nEND;\n";
        return trigger;
    }

    Written Write(const Trigger& trigger)
    {
        m_out.Erase();
        const int headerLines = trigger.Write(m_out, m_settings);
        return {headerLines, {m_out.GetData(), static_cast<std::size_t>(m_out.GetLength())}};
    }

    bool ThrowsRuntimeError(const Trigger& trigger, const std::string& message)
    {
        try {
            Write(trigger);
        } catch (const std::runtime_error& error) {
            return message == error.what();
        }
        return false;
    }

private:
    ShippedLanguages m_languages;
    TextOutputInMEM m_out{false};
    WriteSettings m_settings;
    Dictionary m_dict;
};

} // namespace

TEST_CASE("Trigger_GetTypeStr_WhenCalled_ReturnsTriggerAndTrgExtension")
{
    TriggerFixture fixture;
    const Trigger& trigger = fixture.AddTrigger("SCOTT", "EMP_BIU", "EMP_BIU\nBEFORE INSERT ON EMP\n");

    CHECK(std::string(trigger.GetTypeStr()) == "TRIGGER");
    CHECK(std::string(trigger.GetDefExt()) == "trg");
    CHECK(trigger.IsCode());
}

TEST_CASE("Trigger_Write_WhenRowTriggerOnTable_RewritesTheNamesFromTheDescription")
{
    TriggerFixture fixture;
    const Trigger& trigger = fixture.AddTrigger(
        "SCOTT", "EMP_BIU", "emp_biu\nBEFORE INSERT OR UPDATE OF sal ON emp\nFOR EACH ROW\n");

    const Written written = fixture.Write(trigger);

    CHECK(written.text == "PROMPT CREATE OR REPLACE TRIGGER EMP_BIU\n"
                          "CREATE OR REPLACE TRIGGER EMP_BIU\n"
                          "BEFORE INSERT OR UPDATE OF sal ON EMP\n"
                          "FOR EACH ROW\n"
                          "BEGIN\n"
                          "  NULL;\n"
                          "END;\n"
                          "/\n"
                          "\n");
    CHECK(written.headerLines == 4);
}

TEST_CASE("Trigger_Write_WhenSchemaNameIsWanted_QualifiesTriggerAndTable")
{
    TriggerFixture fixture;
    fixture.Settings().m_ShemaName = true;
    fixture.Settings().m_GeneratePrompts = false;
    const Trigger& trigger = fixture.AddTrigger("SCOTT", "EMP_BIU", "EMP_BIU\nBEFORE INSERT ON EMP\n");

    CHECK(fixture.Write(trigger).text == "CREATE OR REPLACE TRIGGER SCOTT.EMP_BIU\n"
                                         "BEFORE INSERT ON SCOTT.EMP\n"
                                         "BEGIN\n"
                                         "  NULL;\n"
                                         "END;\n"
                                         "/\n"
                                         "\n");
}

TEST_CASE("Trigger_Write_WhenOwnerDiffersFromTableOwner_QualifiesTheTriggerName")
{
    TriggerFixture fixture;
    fixture.Settings().m_GeneratePrompts = false;
    const Trigger& trigger = fixture.AddTrigger("HR", "EMP_BIU", "HR.EMP_BIU\nBEFORE INSERT ON SCOTT.EMP\n");

    CHECK(fixture.Write(trigger).text == "CREATE OR REPLACE TRIGGER HR.EMP_BIU\n"
                                         "BEFORE INSERT ON EMP\n"
                                         "BEGIN\n"
                                         "  NULL;\n"
                                         "END;\n"
                                         "/\n"
                                         "\n");
}

TEST_CASE("Trigger_Write_WhenOfClauseColumnContainsOn_FindsTheTableAfterOn")
{
    TriggerFixture fixture;
    fixture.Settings().m_GeneratePrompts = false;
    const Trigger& trigger = fixture.AddTrigger(
        "SCOTT", "EMP_BU", "EMP_BU BEFORE UPDATE OF ON_HAND, SAL_ON_, NO_ON ON EMP FOR EACH ROW");

    CHECK(fixture.Write(trigger).text ==
          "CREATE OR REPLACE TRIGGER EMP_BU BEFORE UPDATE OF ON_HAND, SAL_ON_, "
          "NO_ON ON EMP FOR EACH ROW\n"
          "BEGIN\n"
          "  NULL;\n"
          "END;\n"
          "/\n"
          "\n");
}

TEST_CASE("Trigger_Write_WhenDescriptionHasComments_SkipsThemToFindTheNames")
{
    TriggerFixture fixture;
    fixture.Settings().m_GeneratePrompts = false;
    const Trigger& trigger = fixture.AddTrigger(
        "SCOTT", "EMP_BI", "EMP_BI -- before insert\n/* AFTER */ BEFORE INSERT ON /* x */ EMP\n");

    CHECK(fixture.Write(trigger).text == "CREATE OR REPLACE TRIGGER EMP_BI -- before insert\n"
                                         "/* AFTER */ BEFORE INSERT ON /* x */ EMP\n"
                                         "BEGIN\n"
                                         "  NULL;\n"
                                         "END;\n"
                                         "/\n"
                                         "\n");
}

TEST_CASE("Trigger_Write_WhenNamesAreQuoted_ReplacesTheQuotedNames")
{
    TriggerFixture fixture;
    fixture.Settings().m_GeneratePrompts = false;
    Trigger& trigger =
        fixture.AddTrigger("SCOTT", "Emp_Bi", "\"SCOTT\".\"Emp_Bi\"\nAFTER INSERT ON \"SCOTT\".\"Emp\"\n");
    trigger.m_strTableName = "Emp";

    CHECK(fixture.Write(trigger).text == "CREATE OR REPLACE TRIGGER \"Emp_Bi\"\n"
                                         "AFTER INSERT ON \"Emp\"\n"
                                         "BEGIN\n"
                                         "  NULL;\n"
                                         "END;\n"
                                         "/\n"
                                         "\n");
}

TEST_CASE("Trigger_Write_WhenWhenClause_WritesItAfterTheDescription")
{
    TriggerFixture fixture;
    fixture.Settings().m_GeneratePrompts = false;
    Trigger& trigger = fixture.AddTrigger("SCOTT", "EMP_BU", "EMP_BU\nBEFORE UPDATE ON EMP\nFOR EACH ROW\n");
    trigger.m_strWhenClause = "new.sal > 0\nAND old.sal > 0";

    const Written written = fixture.Write(trigger);

    CHECK(written.text == "CREATE OR REPLACE TRIGGER EMP_BU\n"
                          "BEFORE UPDATE ON EMP\n"
                          "FOR EACH ROW\n"
                          "WHEN (new.sal > 0\n"
                          "AND old.sal > 0)\n"
                          "BEGIN\n"
                          "  NULL;\n"
                          "END;\n"
                          "/\n"
                          "\n");
    CHECK(written.headerLines == 5);
}

TEST_CASE("Trigger_Write_WhenActionIsCall_WritesCallBeforeTheBody")
{
    TriggerFixture fixture;
    fixture.Settings().m_GeneratePrompts = false;
    Trigger& trigger = fixture.AddTrigger("SCOTT", "EMP_BI", "EMP_BI\nBEFORE INSERT ON EMP\nFOR EACH ROW\n");
    trigger.m_strActionType = "CALL";
    trigger.m_strTriggerBody = "log_sal(:new.sal)\n";

    CHECK(fixture.Write(trigger).text == "CREATE OR REPLACE TRIGGER EMP_BI\n"
                                         "BEFORE INSERT ON EMP\n"
                                         "FOR EACH ROW\n"
                                         "CALL log_sal(:new.sal)\n"
                                         "/\n"
                                         "\n");
}

TEST_CASE("Trigger_Write_WhenInsteadOfTriggerOnView_RewritesTheViewName")
{
    TriggerFixture fixture;
    fixture.Settings().m_GeneratePrompts = false;
    Trigger& trigger =
        fixture.AddTrigger("SCOTT", "EMP_V_IOI", "EMP_V_IOI\nINSTEAD OF INSERT ON EMP_V\nFOR EACH ROW\n");
    trigger.m_strBaseObjectType = "VIEW";
    trigger.m_strTableName = "EMP_V";

    CHECK(fixture.Write(trigger).text == "CREATE OR REPLACE TRIGGER EMP_V_IOI\n"
                                         "INSTEAD OF INSERT ON EMP_V\n"
                                         "FOR EACH ROW\n"
                                         "BEGIN\n"
                                         "  NULL;\n"
                                         "END;\n"
                                         "/\n"
                                         "\n");
}

TEST_CASE("Trigger_Write_WhenCompoundTrigger_ReadsTheNameBeforeFor")
{
    TriggerFixture fixture;
    fixture.Settings().m_GeneratePrompts = false;
    Trigger& trigger =
        fixture.AddTrigger("SCOTT", "EMP_CT", "emp_ct\nFOR UPDATE OF sal ON emp\nCOMPOUND TRIGGER\n");
    trigger.m_strTriggerBody = "AFTER STATEMENT IS\nBEGIN\n  NULL;\nEND AFTER STATEMENT;\nEND;";

    CHECK(fixture.Write(trigger).text == "CREATE OR REPLACE TRIGGER EMP_CT\n"
                                         "FOR UPDATE OF sal ON EMP\n"
                                         "COMPOUND TRIGGER\n"
                                         "AFTER STATEMENT IS\n"
                                         "BEGIN\n"
                                         "  NULL;\n"
                                         "END AFTER STATEMENT;\n"
                                         "END;\n"
                                         "/\n"
                                         "\n");
}

TEST_CASE("Trigger_Write_WhenSQLPlusCompatibility_TrimsTheLinesOfTheBody")
{
    TriggerFixture fixture;
    fixture.Settings().m_GeneratePrompts = false;
    fixture.Settings().m_SQLPlusCompatibility = true;
    Trigger& trigger = fixture.AddTrigger("SCOTT", "EMP_BI", "EMP_BI\nBEFORE INSERT ON EMP\n");
    trigger.m_strTriggerBody = "BEGIN  \n\n  NULL;   \nEND;  \n\n";

    CHECK(fixture.Write(trigger).text == "CREATE OR REPLACE TRIGGER EMP_BI\n"
                                         "BEFORE INSERT ON EMP\n"
                                         "BEGIN\n"
                                         "\n"
                                         "  NULL;\n"
                                         "END;\n"
                                         "/\n"
                                         "\n");
}

TEST_CASE("Trigger_Write_WhenSchemaTrigger_WritesTheDescriptionAsItIs")
{
    TriggerFixture fixture;
    Trigger& trigger = fixture.AddTrigger("SCOTT", "LOG_DDL", "log_ddl\nAFTER DDL ON SCHEMA\n");
    trigger.m_strBaseObjectType = "SCHEMA";
    trigger.m_strTableOwner.clear();
    trigger.m_strTableName.clear();
    trigger.m_strWhenClause = "ora_dict_obj_type = 'TABLE'";

    const Written written = fixture.Write(trigger);

    CHECK(written.text == "PROMPT CREATE OR REPLACE TRIGGER SCOTT.LOG_DDL\n"
                          "CREATE OR REPLACE TRIGGER log_ddl\n"
                          "AFTER DDL ON SCHEMA\n"
                          "WHEN (ora_dict_obj_type = 'TABLE')\n"
                          "BEGIN\n"
                          "  NULL;\n"
                          "END;\n"
                          "/\n"
                          "\n");
    CHECK(written.headerLines == 4);
}

TEST_CASE("Trigger_Write_WhenDatabaseTriggerCallsAProcedure_WritesCall")
{
    TriggerFixture fixture;
    fixture.Settings().m_GeneratePrompts = false;
    Trigger& trigger = fixture.AddTrigger("SCOTT", "ON_LOGON", "on_logon AFTER LOGON ON DATABASE");
    trigger.m_strBaseObjectType = "DATABASE        ";
    trigger.m_strActionType = "CALL";
    trigger.m_strTriggerBody = "audit_logon";

    CHECK(fixture.Write(trigger).text == "CREATE OR REPLACE TRIGGER on_logon AFTER LOGON ON DATABASE\n"
                                         "CALL audit_logon\n"
                                         "/\n"
                                         "\n");
}

TEST_CASE("Trigger_Write_WhenDescriptionHasNoTableName_ThrowsRuntimeError")
{
    TriggerFixture fixture;
    const Trigger& trigger = fixture.AddTrigger("SCOTT", "EMP_BI", "EMP_BI\nBEFORE INSERT\n");

    CHECK(
        fixture.ThrowsRuntimeError(trigger, "Cannot parse trigger description: cannot extract table name!"));
}

TEST_CASE("Trigger_Write_WhenDescriptionStartsWithBefore_ThrowsRuntimeError")
{
    TriggerFixture fixture;
    const Trigger& trigger = fixture.AddTrigger("SCOTT", "EMP_BI", "BEFORE INSERT ON EMP\n");

    CHECK(fixture.ThrowsRuntimeError(trigger,
                                     "Cannot parse trigger description: cannot extract trigger name!"));
}
