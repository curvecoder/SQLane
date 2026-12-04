// MetaConstraint: the ALTER TABLE ... ADD statement of a check, primary key, unique or foreign key
// constraint, with the storage of the index behind a key, and the primary key clause of an index-organized
// table.
#include "MetaDictionary/MetaConstraint.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/TextOutput.h"
#include "ShippedLanguages.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <stdexcept>
#include <string>

using OraMetaDict::Constraint;
using OraMetaDict::Dictionary;
using OraMetaDict::Index;
using OraMetaDict::TextOutputInMEM;
using OraMetaDict::WriteSettings;
using OraMetaDict::XNotFound;

namespace {

class ConstraintFixture {
public:
    WriteSettings& Settings() { return m_settings; }
    Dictionary& Dict() { return m_dict; }

    Constraint& AddConstraint(const char* name, char type, const char* column)
    {
        Constraint& constraint = m_dict.CreateConstraint("SCOTT", name);
        constraint.SetOwner("SCOTT");
        constraint.SetName(name);
        constraint.m_strTableName = "EMP";
        constraint.m_strType = std::string(1, type);
        constraint.m_strStatus = "ENABLED";
        constraint.m_Columns[0] = column;
        return constraint;
    }

    Index& AddIndex(const char* name)
    {
        Index& index = m_dict.CreateIndex("SCOTT", name);
        index.SetOwner("SCOTT");
        index.SetName(name);
        index.m_strTableOwner = "SCOTT";
        index.m_strTableName = "EMP";
        return index;
    }

    std::string Text(const Constraint& constraint)
    {
        m_out.Erase();
        constraint.Write(m_out, m_settings);
        return Read();
    }

    std::string PrimaryKeyForIotText(const Constraint& constraint)
    {
        m_out.Erase();
        constraint.WritePrimaryKeyForIOT(m_out, m_settings);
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

bool WriteThrowsNotFound(ConstraintFixture& fixture, const Constraint& constraint)
{
    try {
        fixture.Text(constraint);
    } catch (const XNotFound&) {
        return true;
    }
    return false;
}

bool PrimaryKeyForIotThrowsRuntimeError(ConstraintFixture& fixture, const Constraint& constraint)
{
    try {
        fixture.PrimaryKeyForIotText(constraint);
    } catch (const std::runtime_error& error) {
        return std::string(error.what()) == "IOT error:\nit is not primary key!";
    }
    return false;
}

} // namespace

TEST_CASE("Constraint_Write_WhenCheck_WritesSearchConditionWithPrompt")
{
    ConstraintFixture fixture;
    Constraint& constraint = fixture.AddConstraint("EMP_SAL_CK", 'C', "SAL");
    constraint.m_strSearchCondition = "SAL > 0";

    CHECK(fixture.Text(constraint) == "PROMPT ALTER TABLE EMP ADD CONSTRAINT EMP_SAL_CK CHECK\n"
                                      "ALTER TABLE EMP\n"
                                      "  ADD CONSTRAINT EMP_SAL_CK CHECK (\n"
                                      "    SAL > 0\n"
                                      "  )\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("Constraint_Write_WhenNameIsGenerated_LeavesTheNameOut")
{
    ConstraintFixture fixture;
    Constraint& constraint = fixture.AddConstraint("SYS_C001", 'U', "ENAME");
    constraint.m_bGenerated = true;
    fixture.Settings().m_NoStorageForConstraint = true;

    CHECK(fixture.Text(constraint) == "PROMPT ALTER TABLE EMP ADD UNIQUE\n"
                                      "ALTER TABLE EMP\n"
                                      "  ADD UNIQUE (\n"
                                      "    ENAME\n"
                                      "  )\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("Constraint_Write_WhenOnViewWithStates_WritesAlterViewAndStates")
{
    ConstraintFixture fixture;
    Constraint& constraint = fixture.AddConstraint("EMP_V_PK", 'P', "EMPNO");
    constraint.m_bOnView = true;
    constraint.m_bDeferrable = true;
    constraint.m_bDeferred = true;
    constraint.m_bRely = true;
    constraint.m_strStatus = "DISABLED";
    constraint.m_bNoValidate = true;
    fixture.Settings().m_ShemaName = true;

    CHECK(fixture.Text(constraint) == "PROMPT ALTER VIEW SCOTT.EMP ADD CONSTRAINT EMP_V_PK PRIMARY KEY\n"
                                      "ALTER VIEW SCOTT.EMP\n"
                                      "  ADD CONSTRAINT EMP_V_PK PRIMARY KEY (\n"
                                      "    EMPNO\n"
                                      "  )\n"
                                      "  INITIALLY DEFERRED DEFERRABLE\n"
                                      "  RELY\n"
                                      "  DISABLE\n"
                                      "  NOVALIDATE\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("Constraint_Write_WhenDeferrableNotDeferred_WritesDeferrableOnly")
{
    ConstraintFixture fixture;
    Constraint& constraint = fixture.AddConstraint("EMP_UK", 'U', "ENAME");
    constraint.m_bDeferrable = true;
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(constraint) == "ALTER TABLE EMP\n"
                                      "  ADD CONSTRAINT EMP_UK UNIQUE (\n"
                                      "    ENAME\n"
                                      "  )\n"
                                      "  DEFERRABLE\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("Constraint_Write_WhenKeyHasIndexWithStorage_WritesUsingIndex")
{
    ConstraintFixture fixture;
    fixture.AddConstraint("EMP_PK", 'P', "EMPNO");
    Index& index = fixture.AddIndex("EMP_PK");
    index.m_strTablespaceName.Set("INDX");
    index.m_nPctFree.Set(5);
    index.m_nDegree.Set(4);
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(fixture.Dict().LookupConstraint("SCOTT", "EMP_PK")) ==
          "ALTER TABLE EMP\n"
          "  ADD CONSTRAINT EMP_PK PRIMARY KEY (\n"
          "    EMPNO\n"
          "  )\n"
          "  USING INDEX\n"
          "    TABLESPACE INDX\n"
          "    PCTFREE    5\n"
          "/\n"
          "\n");
}

TEST_CASE("Constraint_Write_WhenKeyIndexHasNoStorageOrIsTemporary_LeavesUsingIndexOut")
{
    ConstraintFixture fixture;
    const Constraint& constraint = fixture.AddConstraint("EMP_PK", 'P', "EMPNO");
    Index& index = fixture.AddIndex("EMP_PK");
    fixture.Settings().m_GeneratePrompts = false;
    const std::string expected = "ALTER TABLE EMP\n"
                                 "  ADD CONSTRAINT EMP_PK PRIMARY KEY (\n"
                                 "    EMPNO\n"
                                 "  )\n"
                                 "/\n"
                                 "\n";

    CHECK(fixture.Text(constraint) == expected);

    index.m_strTablespaceName.Set("INDX");
    index.m_bTemporary = true;
    CHECK(fixture.Text(constraint) == expected);
}

TEST_CASE("Constraint_Write_WhenKeyIndexIsNotLoaded_LeavesUsingIndexOut")
{
    ConstraintFixture fixture;
    const Constraint& constraint = fixture.AddConstraint("EMP_UK", 'U', "ENAME");
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(constraint) == "ALTER TABLE EMP\n"
                                      "  ADD CONSTRAINT EMP_UK UNIQUE (\n"
                                      "    ENAME\n"
                                      "  )\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("Constraint_Write_WhenForeignKey_WritesReferencesAndDeleteRule")
{
    ConstraintFixture fixture;
    Constraint& dept = fixture.AddConstraint("DEPT_PK", 'P', "DEPTNO");
    dept.m_strTableName = "DEPT";
    Constraint& constraint = fixture.AddConstraint("EMP_DEPT_FK", 'R', "DEPTNO");
    constraint.m_strROwner = "SCOTT";
    constraint.m_strRConstraintName = "DEPT_PK";
    constraint.m_strDeleteRule = "CASCADE";

    CHECK(fixture.Text(constraint) == "PROMPT ALTER TABLE EMP ADD CONSTRAINT EMP_DEPT_FK FOREIGN KEY\n"
                                      "ALTER TABLE EMP\n"
                                      "  ADD CONSTRAINT EMP_DEPT_FK FOREIGN KEY (\n"
                                      "    DEPTNO\n"
                                      "  ) REFERENCES DEPT (\n"
                                      "    DEPTNO\n"
                                      "  ) ON DELETE CASCADE\n"
                                      "/\n"
                                      "\n");

    constraint.m_strDeleteRule = "SET NULL";
    fixture.Settings().m_GeneratePrompts = false;
    CHECK(fixture.Text(constraint) == "ALTER TABLE EMP\n"
                                      "  ADD CONSTRAINT EMP_DEPT_FK FOREIGN KEY (\n"
                                      "    DEPTNO\n"
                                      "  ) REFERENCES DEPT (\n"
                                      "    DEPTNO\n"
                                      "  ) ON DELETE SET NULL\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("Constraint_Write_WhenReferencedKeyHasAnotherOwner_QualifiesTheTable")
{
    ConstraintFixture fixture;
    Constraint& dept = fixture.Dict().CreateConstraint("HR", "DEPT_PK");
    dept.SetOwner("HR");
    dept.SetName("DEPT_PK");
    dept.m_strTableName = "DEPT";
    dept.m_strType = "P";
    dept.m_Columns[0] = "DEPTNO";
    dept.m_Columns[1] = "LOCNO";
    Constraint& constraint = fixture.AddConstraint("EMP_DEPT_FK", 'R', "DEPTNO");
    constraint.m_Columns[1] = "LOCNO";
    constraint.m_strROwner = "HR";
    constraint.m_strRConstraintName = "DEPT_PK";
    constraint.m_strDeleteRule = "NO ACTION";
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(constraint) == "ALTER TABLE EMP\n"
                                      "  ADD CONSTRAINT EMP_DEPT_FK FOREIGN KEY (\n"
                                      "    DEPTNO,\n"
                                      "    LOCNO\n"
                                      "  ) REFERENCES HR.DEPT (\n"
                                      "    DEPTNO,\n"
                                      "    LOCNO\n"
                                      "  )\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("Constraint_Write_WhenReferencedKeyIsNotLoaded_ThrowsNotFound")
{
    ConstraintFixture fixture;
    Constraint& constraint = fixture.AddConstraint("EMP_DEPT_FK", 'R', "DEPTNO");
    constraint.m_strROwner = "SCOTT";
    constraint.m_strRConstraintName = "DEPT_PK";

    CHECK(WriteThrowsNotFound(fixture, constraint));
}

TEST_CASE("Constraint_IsNotNullCheck_WhenConditionIsNotNullOfItsColumn_ReturnsTrue")
{
    ConstraintFixture fixture;
    Constraint& constraint = fixture.AddConstraint("SYS_C001", 'C', "ENAME");
    constraint.m_strSearchCondition = "ENAME IS NOT NULL";

    CHECK(constraint.IsNotNullCheck());

    constraint.m_strSearchCondition = "\"ENAME\" IS NOT NULL";
    CHECK(constraint.IsNotNullCheck());
}

TEST_CASE("Constraint_IsNotNullCheck_WhenOtherConditionTypeOrColumns_ReturnsFalse")
{
    ConstraintFixture fixture;
    Constraint& constraint = fixture.AddConstraint("SYS_C001", 'C', "ENAME");
    constraint.m_strSearchCondition = "ENAME IS NOT NULL AND ENAME <> 'X'";

    CHECK_FALSE(constraint.IsNotNullCheck());

    constraint.m_strSearchCondition = "ENAME IS NOT NULL";
    constraint.m_strType = "U";
    CHECK_FALSE(constraint.IsNotNullCheck());

    constraint.m_strType = "C";
    constraint.m_Columns[1] = "JOB";
    CHECK_FALSE(constraint.IsNotNullCheck());

    constraint.m_strType.clear();
    CHECK_FALSE(constraint.IsNotNullCheck());
}

TEST_CASE("Constraint_WritePrimaryKeyForIOT_WhenPrimaryKey_WritesTheClause")
{
    ConstraintFixture fixture;
    Constraint& constraint = fixture.AddConstraint("EMP_PK", 'P', "EMPNO");

    CHECK(fixture.PrimaryKeyForIotText(constraint) == "CONSTRAINT EMP_PK PRIMARY KEY (\n"
                                                      "  EMPNO\n"
                                                      ")\n");

    constraint.m_bGenerated = true;
    CHECK(fixture.PrimaryKeyForIotText(constraint) == "PRIMARY KEY (\n"
                                                      "  EMPNO\n"
                                                      ")\n");
}

TEST_CASE("Constraint_WritePrimaryKeyForIOT_WhenNotPrimaryKey_ThrowsRuntimeError")
{
    ConstraintFixture fixture;
    const Constraint& constraint = fixture.AddConstraint("EMP_UK", 'U', "ENAME");

    CHECK(PrimaryKeyForIotThrowsRuntimeError(fixture, constraint));
}

TEST_CASE("Constraint_Properties_WhenCreated_IsNotGeneratedAndNotGrantable")
{
    ConstraintFixture fixture;
    const Constraint& constraint = fixture.AddConstraint("EMP_UK", 'U', "ENAME");

    CHECK_FALSE(constraint.IsGenerated());
    CHECK_FALSE(constraint.IsGrantable());
    CHECK_FALSE(constraint.m_bDeferrable);
    CHECK_FALSE(constraint.m_bRely);
    CHECK(std::string(constraint.GetTypeStr()) == "CONSTRAINT");
}
