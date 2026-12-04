// MetaView: the CREATE OR REPLACE VIEW statement with its column list and query, followed by its
// constraints, instead-of triggers and comments.
#include "MetaDictionary/MetaConstraint.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaTrigger.h"
#include "MetaDictionary/MetaView.h"
#include "MetaDictionary/TextOutput.h"
#include "ShippedLanguages.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <string>

using OraMetaDict::Constraint;
using OraMetaDict::Dictionary;
using OraMetaDict::TextOutputInMEM;
using OraMetaDict::Trigger;
using OraMetaDict::View;
using OraMetaDict::WriteSettings;

namespace {

// What Write returns and what it writes.
struct Written {
    int headerLines;
    std::string text;
};

class ViewFixture {
public:
    ViewFixture()
    {
        m_settings.m_GeneratePrompts = false;
        m_settings.m_Constraints = false;
        m_settings.m_Comments = false;
        m_settings.m_ViewWithTriggers = false;
        m_settings.m_SQLPlusCompatibility = false;
    }

    WriteSettings& Settings() { return m_settings; }

    View& AddView(const char* name)
    {
        View& view = m_dict.CreateView("SCOTT", name);
        view.SetOwner("SCOTT");
        view.SetName(name);
        view.m_Columns[0] = "EMPNO";
        view.m_Columns[1] = "ENAME";
        view.m_strText = "SELECT empno, ename\n  FROM emp  \n";
        return view;
    }

    Constraint& AddConstraint(View& view, const char* name, char type)
    {
        Constraint& constraint = m_dict.CreateConstraint("SCOTT", name);
        constraint.SetOwner("SCOTT");
        constraint.SetName(name);
        constraint.m_strTableName = view.Name();
        constraint.m_strType = std::string(1, type);
        constraint.m_strStatus = "DISABLED";
        constraint.m_bOnView = true;
        constraint.m_Columns[0] = "EMPNO";
        view.m_setConstraints.insert(name);
        return constraint;
    }

    // The WITH CHECK OPTION or WITH READ ONLY constraint, which the view names apart from its other
    // constraints.
    void AddViewConstraint(View& view, const char* name, bool generated)
    {
        Constraint& constraint = m_dict.CreateConstraint("SCOTT", name);
        constraint.SetOwner("SCOTT");
        constraint.SetName(name);
        constraint.m_strTableName = view.Name();
        constraint.m_strType = generated ? "O" : "V";
        constraint.m_bGenerated = generated;
        constraint.m_bOnView = true;
        view.m_strViewConstraint = name;
    }

    Trigger& AddTrigger(View& view, const char* name)
    {
        Trigger& trigger = m_dict.CreateTrigger("SCOTT", name);
        trigger.SetOwner("SCOTT");
        trigger.SetName(name);
        trigger.m_strTableOwner = "SCOTT";
        trigger.m_strTableName = view.Name();
        trigger.m_strBaseObjectType = "VIEW";
        trigger.m_strDescription = std::string(name) + "\nINSTEAD OF INSERT ON " + view.Name() + "\n";
        trigger.m_strTriggerBody = "BEGIN NULL; END;";
        view.m_setTriggers.insert(std::string("SCOTT.") + name);
        return trigger;
    }

    Written Write(const View& view)
    {
        m_out.Erase();
        const int headerLines = view.Write(m_out, m_settings);
        return {headerLines, Read()};
    }

    std::string CommentsText(const View& view)
    {
        m_out.Erase();
        view.WriteComments(m_out, m_settings);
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

TEST_CASE("View_GetTypeStr_WhenCalled_ReturnsViewGrantableCode")
{
    ViewFixture fixture;
    const View& view = fixture.AddView("EMP_V");

    CHECK(std::string(view.GetTypeStr()) == "VIEW");
    CHECK(view.IsCode());
    CHECK(view.IsGrantable());
}

TEST_CASE("View_Write_WhenDefaultSettings_WritesColumnsAndQuery")
{
    ViewFixture fixture;
    const View& view = fixture.AddView("EMP_V");

    const Written written = fixture.Write(view);

    CHECK(written.text == "CREATE OR REPLACE\n"
                          "VIEW EMP_V (\n"
                          "  EMPNO,\n"
                          "  ENAME\n"
                          ") AS\n"
                          "SELECT empno, ename\n"
                          "  FROM emp\n"
                          "/\n"
                          "\n");
    CHECK(written.headerLines == 5);
}

TEST_CASE("View_Write_WhenPromptsForceAndSchema_WritesThemInTheHeader")
{
    ViewFixture fixture;
    fixture.Settings().m_GeneratePrompts = true;
    fixture.Settings().m_ViewWithForce = true;
    fixture.Settings().m_ShemaName = true;
    const View& view = fixture.AddView("EMP_V");

    const Written written = fixture.Write(view);

    CHECK(written.text == "PROMPT CREATE OR REPLACE VIEW SCOTT.EMP_V\n"
                          "CREATE OR REPLACE FORCE\n"
                          "VIEW SCOTT.EMP_V (\n"
                          "  EMPNO,\n"
                          "  ENAME\n"
                          ") AS\n"
                          "SELECT empno, ename\n"
                          "  FROM emp\n"
                          "/\n"
                          "\n");
    CHECK(written.headerLines == 6);
}

TEST_CASE("View_Write_WhenSQLPlusCompatibility_WritesOneHeaderLineAndStripsEmptyLines")
{
    ViewFixture fixture;
    fixture.Settings().m_SQLPlusCompatibility = true;
    View& view = fixture.AddView("EMP_V");
    view.m_strText = "SELECT empno, ename   \n\n  FROM emp\n";

    const Written written = fixture.Write(view);

    CHECK(written.text == "CREATE OR REPLACE VIEW EMP_V (\n"
                          "  EMPNO,\n"
                          "  ENAME\n"
                          ") AS\n"
                          "SELECT empno, ename\n"
                          "  FROM emp\n"
                          "/\n"
                          "\n");
    CHECK(written.headerLines == 4);
}

TEST_CASE("View_Write_WhenColumnNameIsQuoted_WritesItQuoted")
{
    ViewFixture fixture;
    View& view = fixture.AddView("EMP_V");
    view.m_Columns[1] = "Name";

    CHECK(fixture.Write(view).text == "CREATE OR REPLACE\n"
                                      "VIEW EMP_V (\n"
                                      "  EMPNO,\n"
                                      "  \"Name\"\n"
                                      ") AS\n"
                                      "SELECT empno, ename\n"
                                      "  FROM emp\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("View_Write_WhenCommentsAfterColumn_WritesRemarksAtTheCommentPosition")
{
    ViewFixture fixture;
    fixture.Settings().m_CommentsAfterColumn = true;
    fixture.Settings().m_CommentsPos = 12;
    View& view = fixture.AddView("EMP_V");
    view.m_strComments = "Employees";
    view.m_mapColComments[1] = "Name";

    CHECK(fixture.Write(view).text == "CREATE OR REPLACE\n"
                                      "VIEW EMP_V ( -- Employees\n"
                                      "  EMPNO,\n"
                                      "  ENAME       -- Name\n"
                                      ") AS\n"
                                      "SELECT empno, ename\n"
                                      "  FROM emp\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("View_Write_WhenColumnNamesAreLongerThanTheCommentPosition_AlignsRemarksAfterTheLongest")
{
    ViewFixture fixture;
    fixture.Settings().m_CommentsAfterColumn = true;
    fixture.Settings().m_CommentsPos = 0;
    View& view = fixture.AddView("EMP_V");
    view.m_mapColComments[0] = "Number";
    view.m_mapColComments[1] = "Name";

    CHECK(fixture.Write(view).text == "CREATE OR REPLACE\n"
                                      "VIEW EMP_V (\n"
                                      "  EMPNO, -- Number\n"
                                      "  ENAME  -- Name\n"
                                      ") AS\n"
                                      "SELECT empno, ename\n"
                                      "  FROM emp\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("View_Write_WhenColumnNameIsQuoted_AlignsRemarksOnTheWrittenLength")
{
    ViewFixture fixture;
    fixture.Settings().m_CommentsAfterColumn = true;
    fixture.Settings().m_CommentsPos = 0;
    View& view = fixture.AddView("EMP_V");
    view.m_Columns[0] = "Empno";
    view.m_mapColComments[0] = "Number";
    view.m_mapColComments[1] = "Name";

    CHECK(fixture.Write(view).text == "CREATE OR REPLACE\n"
                                      "VIEW EMP_V (\n"
                                      "  \"Empno\", -- Number\n"
                                      "  ENAME    -- Name\n"
                                      ") AS\n"
                                      "SELECT empno, ename\n"
                                      "  FROM emp\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("View_Write_WhenCommentSpansLines_WritesTheRemarkOnOneLine")
{
    ViewFixture fixture;
    fixture.Settings().m_CommentsAfterColumn = true;
    fixture.Settings().m_CommentsPos = 12;
    View& view = fixture.AddView("EMP_V");
    view.m_strComments = "Employees\nof the company";
    view.m_mapColComments[1] = "Name\r\nof the employee";

    CHECK(fixture.Write(view).text == "CREATE OR REPLACE\n"
                                      "VIEW EMP_V ( -- Employees of the company\n"
                                      "  EMPNO,\n"
                                      "  ENAME       -- Name of the employee\n"
                                      ") AS\n"
                                      "SELECT empno, ename\n"
                                      "  FROM emp\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("View_Write_WhenCheckOptionConstraintIsNamed_WritesItsNameOnTheLineOfTheOption")
{
    ViewFixture fixture;
    View& view = fixture.AddView("EMP_V");
    view.m_strText = "SELECT empno, ename\n  FROM emp\n WITH CHECK OPTION";
    fixture.AddViewConstraint(view, "EMP_V_CK", false);

    CHECK(fixture.Write(view).text == "CREATE OR REPLACE\n"
                                      "VIEW EMP_V (\n"
                                      "  EMPNO,\n"
                                      "  ENAME\n"
                                      ") AS\n"
                                      "SELECT empno, ename\n"
                                      "  FROM emp\n"
                                      " WITH CHECK OPTION CONSTRAINT EMP_V_CK\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("View_Write_WhenViewConstraintNameIsGenerated_LeavesTheNameToOracle")
{
    ViewFixture fixture;
    View& view = fixture.AddView("EMP_V");
    view.m_strText = "SELECT empno, ename\n  FROM emp\n WITH READ ONLY";
    fixture.AddViewConstraint(view, "SYS_C001", true);

    CHECK(fixture.Write(view).text == "CREATE OR REPLACE\n"
                                      "VIEW EMP_V (\n"
                                      "  EMPNO,\n"
                                      "  ENAME\n"
                                      ") AS\n"
                                      "SELECT empno, ename\n"
                                      "  FROM emp\n"
                                      " WITH READ ONLY\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("View_Write_WhenTriggersAreLeftOut_WritesAPromptAboutThem")
{
    ViewFixture fixture;
    View& view = fixture.AddView("EMP_V");
    fixture.AddTrigger(view, "EMP_V_IOI");

    const Written written = fixture.Write(view);

    CHECK(written.text == "PROMPT This view has instead triggers\n"
                          "CREATE OR REPLACE\n"
                          "VIEW EMP_V (\n"
                          "  EMPNO,\n"
                          "  ENAME\n"
                          ") AS\n"
                          "SELECT empno, ename\n"
                          "  FROM emp\n"
                          "/\n"
                          "\n");
    CHECK(written.headerLines == 6);
}

TEST_CASE("View_Write_WhenTriggersAreWanted_WritesThemAfterTheView")
{
    ViewFixture fixture;
    fixture.Settings().m_ViewWithTriggers = true;
    View& view = fixture.AddView("EMP_V");
    fixture.AddTrigger(view, "EMP_V_IOI");

    CHECK(fixture.Write(view).text == "CREATE OR REPLACE\n"
                                      "VIEW EMP_V (\n"
                                      "  EMPNO,\n"
                                      "  ENAME\n"
                                      ") AS\n"
                                      "SELECT empno, ename\n"
                                      "  FROM emp\n"
                                      "/\n"
                                      "\n"
                                      "CREATE OR REPLACE TRIGGER EMP_V_IOI\n"
                                      "INSTEAD OF INSERT ON EMP_V\n"
                                      "BEGIN NULL; END;\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("View_Write_WhenConstraintsAreWanted_WritesPrimaryBeforeUniqueKeys")
{
    ViewFixture fixture;
    fixture.Settings().m_Constraints = true;
    View& view = fixture.AddView("EMP_V");
    fixture.AddConstraint(view, "EMP_V_UK", 'U');
    fixture.AddConstraint(view, "EMP_V_PK", 'P');

    CHECK(fixture.Write(view).text == "CREATE OR REPLACE\n"
                                      "VIEW EMP_V (\n"
                                      "  EMPNO,\n"
                                      "  ENAME\n"
                                      ") AS\n"
                                      "SELECT empno, ename\n"
                                      "  FROM emp\n"
                                      "/\n"
                                      "\n"
                                      "ALTER VIEW EMP_V\n"
                                      "  ADD CONSTRAINT EMP_V_PK PRIMARY KEY (\n"
                                      "    EMPNO\n"
                                      "  )\n"
                                      "  DISABLE\n"
                                      "/\n"
                                      "\n"
                                      "ALTER VIEW EMP_V\n"
                                      "  ADD CONSTRAINT EMP_V_UK UNIQUE (\n"
                                      "    EMPNO\n"
                                      "  )\n"
                                      "  DISABLE\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("View_WriteComments_WhenViewAndColumnComments_WritesCommentStatements")
{
    ViewFixture fixture;
    View& view = fixture.AddView("EMP_V");
    view.m_strComments = "Employee's view";
    view.m_mapColComments[1] = "Name";

    CHECK(fixture.CommentsText(view) == "COMMENT ON TABLE EMP_V IS 'Employee''s view';\n"
                                        "\n"
                                        "COMMENT ON COLUMN EMP_V.ENAME IS 'Name';\n"
                                        "\n");
}

TEST_CASE("View_WriteComments_WhenNoComment_WritesNothing")
{
    ViewFixture fixture;
    const View& view = fixture.AddView("EMP_V");

    CHECK(fixture.CommentsText(view).empty());
}

TEST_CASE("View_Write_WhenCommentsAreWanted_WritesThemAfterTheView")
{
    ViewFixture fixture;
    fixture.Settings().m_Comments = true;
    View& view = fixture.AddView("EMP_V");
    view.m_mapColComments[0] = "Number";

    CHECK(fixture.Write(view).text == "CREATE OR REPLACE\n"
                                      "VIEW EMP_V (\n"
                                      "  EMPNO,\n"
                                      "  ENAME\n"
                                      ") AS\n"
                                      "SELECT empno, ename\n"
                                      "  FROM emp\n"
                                      "/\n"
                                      "\n"
                                      "COMMENT ON COLUMN EMP_V.EMPNO IS 'Number';\n"
                                      "\n");
}
