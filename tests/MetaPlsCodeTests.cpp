// MetaPlsCode: the CREATE OR REPLACE statement of stored code (function, procedure, package, type, their
// bodies, Java source), rebuilt from the source the dictionary keeps with the name qualified as the
// settings ask.
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaPlsCode.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/TextOutput.h"
#include "ShippedLanguages.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <stdexcept>
#include <string>

using OraMetaDict::Dictionary;
using OraMetaDict::PlsCode;
using OraMetaDict::TextOutputInMEM;
using OraMetaDict::Type;
using OraMetaDict::WriteSettings;

namespace {

// What Write returns and what it writes.
struct Written {
    int headerLines;
    std::string text;
};

// The name, the type as the dictionary names it and the source of a stored code.
struct CodeSource {
    const char* name;
    const char* type;
    const char* text;
};

class PlsCodeFixture {
public:
    // The header written on two lines, the default of the settings being one line for SQL*Plus.
    PlsCodeFixture() { m_settings.m_SQLPlusCompatibility = false; }

    WriteSettings& Settings() { return m_settings; }
    Dictionary& Dict() { return m_dict; }

    static PlsCode& Fill(PlsCode& code, const CodeSource& source)
    {
        code.SetOwner("SCOTT");
        code.SetName(source.name);
        code.m_strType = source.type;
        code.m_strText = source.text;
        return code;
    }

    Written Write(const PlsCode& code)
    {
        m_out.Erase();
        const int headerLines = code.Write(m_out, m_settings);
        return {headerLines, {m_out.GetData(), static_cast<std::size_t>(m_out.GetLength())}};
    }

    bool ThrowsRuntimeError(const PlsCode& code, const std::string& message)
    {
        try {
            Write(code);
        } catch (const std::runtime_error& error) {
            return message == error.what();
        }
        return false;
    }

    Type& AddType(const char* name, const char* text)
    {
        Type& type = m_dict.CreateType("SCOTT", name);
        Fill(type, {name, "TYPE", text});
        return type;
    }

    std::string IncompleteText(const Type& type)
    {
        m_out.Erase();
        type.WriteAsIncomplete(m_out, m_settings);
        return {m_out.GetData(), static_cast<std::size_t>(m_out.GetLength())};
    }

    bool IncompleteThrowsRuntimeError(const Type& type, const std::string& message)
    {
        try {
            IncompleteText(type);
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

std::string TypeAndExtension(const OraMetaDict::DbObject& object)
{
    return std::string(object.GetTypeStr()) + " " + object.GetDefExt();
}

} // namespace

TEST_CASE("PlsCode_GetTypeStr_WhenEachKindOfCode_ReturnsItsTypeAndExtension")
{
    PlsCodeFixture fixture;
    Dictionary& dict = fixture.Dict();

    CHECK(TypeAndExtension(dict.CreateFunction("S", "F")) == "FUNCTION pls");
    CHECK(TypeAndExtension(dict.CreateProcedure("S", "P")) == "PROCEDURE pls");
    CHECK(TypeAndExtension(dict.CreatePackage("S", "K")) == "PACKAGE pls");
    CHECK(TypeAndExtension(dict.CreatePackageBody("S", "K")) == "PACKAGE BODY plb");
    CHECK(TypeAndExtension(dict.CreateType("S", "T")) == "TYPE pls");
    CHECK(TypeAndExtension(dict.CreateTypeBody("S", "T")) == "TYPE BODY plb");
    CHECK(TypeAndExtension(dict.CreateJavaSource("S", "J")) == "JAVA SOURCE java");
    CHECK(dict.CreateFunction("S", "G").IsCode());
    CHECK(dict.CreateFunction("S", "H").IsGrantable());
}

TEST_CASE("PlsCode_Write_WhenProcedure_WritesTheSourceAfterTheName")
{
    PlsCodeFixture fixture;
    const PlsCode& code = PlsCodeFixture::Fill(
        fixture.Dict().CreateProcedure("SCOTT", "RAISE_SAL"),
        {"RAISE_SAL", "PROCEDURE", "procedure raise_sal (p_empno NUMBER) IS\nBEGIN\n  NULL;\nEND;\n\n"});

    const Written written = fixture.Write(code);

    CHECK(written.text == "PROMPT CREATE OR REPLACE PROCEDURE RAISE_SAL\n"
                          "CREATE OR REPLACE\n"
                          "procedure RAISE_SAL (p_empno NUMBER) IS\n"
                          "BEGIN\n"
                          "  NULL;\n"
                          "END;\n"
                          "/\n"
                          "\n");
    CHECK(written.headerLines == 2);
}

TEST_CASE("PlsCode_Write_WhenSourceQualifiesTheName_ReplacesOwnerAndName")
{
    PlsCodeFixture fixture;
    fixture.Settings().m_GeneratePrompts = false;
    fixture.Settings().m_ShemaName = true;
    const PlsCode& code = PlsCodeFixture::Fill(
        fixture.Dict().CreateFunction("SCOTT", "Net"),
        {"Net", "FUNCTION", R"(FUNCTION "SCOTT" . "Net" RETURN NUMBER IS BEGIN RETURN 0; END;)"});

    CHECK(fixture.Write(code).text == "CREATE OR REPLACE\n"
                                      "FUNCTION SCOTT.\"Net\" RETURN NUMBER IS BEGIN RETURN 0; END;\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("PlsCode_Write_WhenCommentsPrecedeTheType_LeavesThemOut")
{
    PlsCodeFixture fixture;
    fixture.Settings().m_GeneratePrompts = false;
    const PlsCode& code = PlsCodeFixture::Fill(
        fixture.Dict().CreatePackage("SCOTT", "EMP_PKG"),
        {"EMP_PKG", "PACKAGE", "/* header */ -- note\nPACKAGE emp_pkg IS\n  x NUMBER;\nEND;"});

    CHECK(fixture.Write(code).text == "CREATE OR REPLACE\n"
                                      "PACKAGE EMP_PKG IS\n"
                                      "  x NUMBER;\n"
                                      "END;\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("PlsCode_Write_WhenBodyHeaderHasSeveralBlanks_KeepsThemBetweenTheWords")
{
    PlsCodeFixture fixture;
    fixture.Settings().m_GeneratePrompts = false;
    const PlsCode& code =
        PlsCodeFixture::Fill(fixture.Dict().CreatePackageBody("SCOTT", "EMP_PKG"),
                             {"EMP_PKG", "PACKAGE BODY", "package   body emp_pkg IS\nEND;"});

    CHECK(fixture.Write(code).text == "CREATE OR REPLACE\n"
                                      "package   body EMP_PKG IS\n"
                                      "END;\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("PlsCode_Write_WhenTypeBody_WritesTypeBody")
{
    PlsCodeFixture fixture;
    fixture.Settings().m_GeneratePrompts = false;
    const PlsCode& code = PlsCodeFixture::Fill(fixture.Dict().CreateTypeBody("SCOTT", "EMP_T"),
                                               {"EMP_T", "TYPE BODY", "TYPE BODY emp_t AS\nEND;"});

    CHECK(fixture.Write(code).text == "CREATE OR REPLACE\n"
                                      "TYPE BODY EMP_T AS\n"
                                      "END;\n"
                                      "/\n"
                                      "\n");
}

TEST_CASE("PlsCode_Write_WhenBodyHeaderIsNotABody_ThrowsRuntimeError")
{
    PlsCodeFixture fixture;
    const PlsCode& code = PlsCodeFixture::Fill(fixture.Dict().CreatePackageBody("SCOTT", "EMP_PKG"),
                                               {"EMP_PKG", "PACKAGE BODY", "PACKAGE emp_pkg IS\nEND;"});

    CHECK(fixture.ThrowsRuntimeError(code, "Loading Error: a body header is invalid!"));
}

TEST_CASE("PlsCode_Write_WhenTypeDoesNotStartTheSource_ThrowsRuntimeError")
{
    PlsCodeFixture fixture;
    const PlsCode& code =
        PlsCodeFixture::Fill(fixture.Dict().CreateProcedure("SCOTT", "P"),
                             {"P", "PROCEDURE", "FUNCTION p RETURN NUMBER IS BEGIN RETURN 0; END;"});

    CHECK(fixture.ThrowsRuntimeError(code, "Loading Error: a body header is invalid!"));
}

TEST_CASE("PlsCode_Write_WhenSQLPlusCompatibility_WritesOneHeaderLineAndTrimsTheLines")
{
    PlsCodeFixture fixture;
    fixture.Settings().m_GeneratePrompts = false;
    fixture.Settings().m_SQLPlusCompatibility = true;
    const PlsCode& code =
        PlsCodeFixture::Fill(fixture.Dict().CreateType("SCOTT", "EMP_T"),
                             {"EMP_T", "TYPE", "TYPE emp_t AS OBJECT (   \n\n  id NUMBER  \n);\n"});

    const Written written = fixture.Write(code);

    CHECK(written.text == "CREATE OR REPLACE TYPE EMP_T AS OBJECT (\n"
                          "\n"
                          "  id NUMBER\n"
                          ");\n"
                          "/\n"
                          "\n");
    CHECK(written.headerLines == 0);
}

TEST_CASE("JavaSource_Write_WhenPromptsAreWanted_WritesTheTypeOnceInThePrompt")
{
    PlsCodeFixture fixture;
    const PlsCode& code = PlsCodeFixture::Fill(
        fixture.Dict().CreateJavaSource("SCOTT", "Hello"),
        {"Hello", "JAVA SOURCE",
         "public class Hello {\n  public static String world() { return \"Hello\"; }\n}\n"});

    const Written written = fixture.Write(code);

    CHECK(written.text == "PROMPT CREATE OR REPLACE JAVA SOURCE \"Hello\"\n"
                          "CREATE OR REPLACE AND COMPILE\n"
                          "JAVA SOURCE NAMED \"Hello\" AS \n"
                          "public class Hello {\n"
                          "  public static String world() { return \"Hello\"; }\n"
                          "}\n"
                          "/\n"
                          "\n");
    CHECK(written.headerLines == 2);
}

TEST_CASE("JavaSource_Write_WhenSQLPlusCompatibility_WritesOneHeaderLine")
{
    PlsCodeFixture fixture;
    fixture.Settings().m_GeneratePrompts = false;
    fixture.Settings().m_SQLPlusCompatibility = true;
    fixture.Settings().m_ShemaName = true;
    const PlsCode& code = PlsCodeFixture::Fill(fixture.Dict().CreateJavaSource("SCOTT", "HELLO"),
                                               {"HELLO", "JAVA SOURCE", "public class HELLO {  \n}\n"});

    const Written written = fixture.Write(code);

    CHECK(written.text == "CREATE OR REPLACE AND COMPILE JAVA SOURCE NAMED SCOTT.HELLO AS \n"
                          "public class HELLO {\n"
                          "}\n"
                          "/\n"
                          "\n");
    CHECK(written.headerLines == 0);
}

TEST_CASE("Type_WriteAsIncomplete_WhenObjectType_WritesTheIncompleteDeclaration")
{
    PlsCodeFixture fixture;
    fixture.Settings().m_ShemaName = true;
    const Type& type = fixture.AddType("EMP_T", "/* employee */ TYPE scott.emp_t AS OBJECT (id NUMBER);");

    CHECK(fixture.IncompleteText(type) == "CREATE OR REPLACE TYPE SCOTT.EMP_T;\n"
                                          "/\n");
}

TEST_CASE("Type_WriteAsIncomplete_WhenHeaderSaysIs_WritesTheIncompleteDeclaration")
{
    PlsCodeFixture fixture;
    const Type& type = fixture.AddType("EMP_T", "TYPE emp_t IS OBJECT (id NUMBER);");

    CHECK(fixture.IncompleteText(type) == "CREATE OR REPLACE TYPE EMP_T;\n"
                                          "/\n");
}

TEST_CASE("Type_WriteAsIncomplete_WhenNestedTableType_WritesNothing")
{
    PlsCodeFixture fixture;
    const Type& type = fixture.AddType("EMP_LIST", "TYPE emp_list AS TABLE OF emp_t;");

    CHECK(fixture.IncompleteText(type).empty());
}

TEST_CASE("Type_WriteAsIncomplete_WhenHeaderIsNotATypeHeader_ThrowsRuntimeError")
{
    PlsCodeFixture fixture;
    const Type& type = fixture.AddType("EMP_T", "PACKAGE emp_t AS END;");

    CHECK(fixture.IncompleteThrowsRuntimeError(type, "Type parsing error: invalid header!"));
}
