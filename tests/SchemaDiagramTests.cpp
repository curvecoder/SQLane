#include "Diagram/DiagramReportWriter.h"
#include "Diagram/SchemaDiagram.h"
#include "FakeDictionarySession.h"
#include "HealthCheck/HealthReportWriter.h"
#include "OCI8/ServerVersion.h"

#include <doctest/doctest.h>

#include <sstream>
#include <string>
#include <vector>

using Diagram::ColumnModel;
using Diagram::DiagramContent;
using Diagram::KeyKind;
using Diagram::KeyModel;
using Diagram::SchemaModel;
using Diagram::TableModel;

namespace {

HealthCheck::ReportContext Context()
{
    HealthCheck::ReportContext context;
    context.database = "FREE";
    context.version = "23.6.0.24.10";
    context.account = "SCOTT";
    context.generatedAt = "2026-12-08 14:00:00";
    context.product = "SQLane 1.3.0";
    return context;
}

bool Contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

KeyModel Key(const std::string& name, KeyKind kind, const std::vector<std::string>& columns)
{
    KeyModel key;
    key.name = name;
    key.kind = kind;
    key.columns = columns;
    return key;
}

KeyModel ForeignKey(const std::string& name, const std::vector<std::string>& columns,
                    const std::string& parentOwner, const std::string& parentTable)
{
    KeyModel key = Key(name, KeyKind::Foreign, columns);
    key.parentOwner = parentOwner;
    key.parentTable = parentTable;
    return key;
}

TableModel Table(const std::string& name, const std::vector<KeyModel>& keys)
{
    TableModel table;
    table.name = name;
    table.keys = keys;
    return table;
}

ColumnModel Column(const std::string& name, const std::string& type, bool nullable)
{
    ColumnModel column;
    column.name = name;
    column.type = type;
    column.nullable = nullable;
    return column;
}

// DEPT <- EMP -> EMP (manager), EMP <- BONUS, SALGRADE alone, EMP -> HR.LOCATIONS in another schema.
SchemaModel Scott()
{
    SchemaModel model;
    model.owner = "SCOTT";
    model.tables = {
        Table("BONUS", {ForeignKey("BONUS_EMP_FK", {"EMPNO"}, "SCOTT", "EMP")}),
        Table("DEPT", {Key("DEPT_PK", KeyKind::Primary, {"DEPTNO"})}),
        Table("EMP", {Key("EMP_PK", KeyKind::Primary, {"EMPNO"}),
                      ForeignKey("EMP_DEPT_FK", {"DEPTNO"}, "SCOTT", "DEPT"),
                      ForeignKey("EMP_MGR_FK", {"MGR"}, "SCOTT", "EMP"),
                      ForeignKey("EMP_LOC_FK", {"LOCATION_ID"}, "HR", "LOCATIONS")}),
        Table("SALGRADE", {}),
    };
    return model;
}

std::string Report(const std::string& subject, const DiagramContent& content)
{
    std::ostringstream out;
    Diagram::WriteDiagramReport(out, Context(), subject, content);
    return out.str();
}

DiagramContent DeptAndEmp()
{
    DiagramContent content;
    content.model.owner = "SCOTT";
    TableModel dept = Table("DEPT", {Key("DEPT_PK", KeyKind::Primary, {"DEPTNO"})});
    dept.columns = {Column("DEPTNO", "NUMBER(2)", false), Column("DNAME", "VARCHAR2(14)", true)};
    TableModel emp = Table("EMP", {Key("EMP_PK", KeyKind::Primary, {"EMPNO"}),
                                   ForeignKey("EMP_DEPT_FK", {"DEPTNO"}, "SCOTT", "DEPT"),
                                   ForeignKey("EMP_LOC_FK", {"LOCATION_ID"}, "HR", "LOCATIONS")});
    emp.columns = {Column("EMPNO", "NUMBER(4)", false), Column("ENAME", "VARCHAR2(10)", false),
                   Column("DEPTNO", "NUMBER(2)", true), Column("LOCATION_ID", "NUMBER(4)", true)};
    content.model.tables = {dept, emp};
    return content;
}

} // namespace

// Column types.

TEST_CASE("FormatColumnType_WhenCharacterOrRaw_WritesTheLength")
{
    CHECK(Diagram::FormatColumnType("VARCHAR2", 30, 0, 0, false, false) == "VARCHAR2(30)");
    CHECK(Diagram::FormatColumnType("NCHAR", 2, 0, 0, false, false) == "NCHAR(2)");
    CHECK(Diagram::FormatColumnType("RAW", 16, 0, 0, false, false) == "RAW(16)");
}

TEST_CASE("FormatColumnType_WhenNumber_WritesPrecisionAndScaleWhenSet")
{
    CHECK(Diagram::FormatColumnType("NUMBER", 22, 0, 0, false, false) == "NUMBER");
    CHECK(Diagram::FormatColumnType("NUMBER", 22, 0, 0, false, true) == "INTEGER");
    CHECK(Diagram::FormatColumnType("NUMBER", 22, 10, 0, true, true) == "NUMBER(10)");
    CHECK(Diagram::FormatColumnType("NUMBER", 22, 10, 2, true, true) == "NUMBER(10,2)");
    CHECK(Diagram::FormatColumnType("FLOAT", 22, 126, 0, true, false) == "FLOAT(126)");
}

TEST_CASE("FormatColumnType_WhenOtherType_WritesTheTypeAsGiven")
{
    CHECK(Diagram::FormatColumnType("DATE", 7, 0, 0, false, false) == "DATE");
    CHECK(Diagram::FormatColumnType("TIMESTAMP(6) WITH TIME ZONE", 13, 0, 6, false, true) ==
          "TIMESTAMP(6) WITH TIME ZONE");
    CHECK(Diagram::FormatColumnType("CLOB", 4000, 0, 0, false, false) == "CLOB");
}

// Selection.

TEST_CASE("SelectNeighbours_WhenTableHasParentsAndChildren_KeepsBothWithinTheSchema")
{
    CHECK(Diagram::SelectNeighbours(Scott(), {"EMP"}) == std::vector<std::string>{"BONUS", "DEPT", "EMP"});
}

TEST_CASE("SelectNeighbours_WhenParentSelected_KeepsItsChildrenOnly")
{
    CHECK(Diagram::SelectNeighbours(Scott(), {"DEPT"}) == std::vector<std::string>{"DEPT", "EMP"});
}

TEST_CASE("SelectNeighbours_WhenSeveralOrUnknownTablesSelected_MergesAndDropsTheUnknown")
{
    CHECK(Diagram::SelectNeighbours(Scott(), {"SALGRADE", "BONUS", "NOPE"}) ==
          std::vector<std::string>{"BONUS", "EMP", "SALGRADE"});
}

TEST_CASE("SelectMostLinked_WhenSchemaExceedsTheLimit_KeepsTheMostLinkedSortedByName")
{
    // EMP: 4 links (DEPT, itself, BONUS, LOCATIONS); DEPT and BONUS: 1; SALGRADE: 0.
    CHECK(Diagram::SelectMostLinked(Scott(), 2) == std::vector<std::string>{"BONUS", "EMP"});
    CHECK(Diagram::SelectMostLinked(Scott(), 10) ==
          std::vector<std::string>{"BONUS", "DEPT", "EMP", "SALGRADE"});
}

// Dictionary.

TEST_CASE("ReadSchemaKeys_WhenDictionaryListsTablesAndKeys_GroupsTheKeyColumnsByConstraint")
{
    FakeDictionarySession dictionary(OCI8::esvServer19X);
    dictionary.AddRows("FROM all_tables", {{FakeValue("DEPT")}, {FakeValue("EMP")}});
    dictionary.AddRows("FROM all_constraints", {{FakeValue("DEPT"), FakeValue("DEPT_PK"), FakeValue("P"),
                                                 FakeValue("DEPTNO"), FakeValue(), FakeValue()},
                                                {FakeValue("EMP"), FakeValue("EMP_DEPT_FK"), FakeValue("R"),
                                                 FakeValue("DEPTNO"), FakeValue("SCOTT"), FakeValue("DEPT")},
                                                {FakeValue("EMP"), FakeValue("EMP_UK"), FakeValue("U"),
                                                 FakeValue("ENAME"), FakeValue(), FakeValue()},
                                                {FakeValue("EMP"), FakeValue("EMP_UK"), FakeValue("U"),
                                                 FakeValue("HIREDATE"), FakeValue(), FakeValue()},
                                                {FakeValue("GONE"), FakeValue("GONE_PK"), FakeValue("P"),
                                                 FakeValue("ID"), FakeValue(), FakeValue()}});

    const SchemaModel model = Diagram::ReadSchemaKeys(dictionary, "SCOTT");

    CHECK(model.owner == "SCOTT");
    REQUIRE(model.tables.size() == 2);
    REQUIRE(model.tables.at(0).keys.size() == 1);
    CHECK(model.tables.at(0).keys.at(0).kind == KeyKind::Primary);
    REQUIRE(model.tables.at(1).keys.size() == 2);
    CHECK(model.tables.at(1).keys.at(0).kind == KeyKind::Foreign);
    CHECK(model.tables.at(1).keys.at(0).parentTable == "DEPT");
    CHECK(model.tables.at(1).keys.at(1).columns == std::vector<std::string>{"ENAME", "HIREDATE"});
    CHECK(dictionary.Queries().at(0).binds.at(":owner") == "SCOTT");
    CHECK(Contains(dictionary.Queries().at(1).sql, "constraint_type IN ('P', 'U', 'R')"));
}

TEST_CASE("ReadColumns_WhenDictionaryListsColumns_FormatsTheirTypes")
{
    FakeDictionarySession dictionary(OCI8::esvServer19X);
    dictionary.AddRows("FROM all_tab_columns",
                       {{FakeValue("ENAME"), FakeValue("VARCHAR2"), FakeValue("40"), FakeValue(), FakeValue(),
                         FakeValue("10"), FakeValue("N")},
                        {FakeValue("SAL"), FakeValue("NUMBER"), FakeValue("22"), FakeValue("7"),
                         FakeValue("2"), FakeValue("0"), FakeValue("Y")}});
    TableModel table;
    table.name = "EMP";

    Diagram::ReadColumns(dictionary, "SCOTT", table);

    REQUIRE(table.columns.size() == 2);
    CHECK(table.columns.at(0).type == "VARCHAR2(10)");
    CHECK_FALSE(table.columns.at(0).nullable);
    CHECK(table.columns.at(1).type == "NUMBER(7,2)");
    CHECK(table.columns.at(1).nullable);
    CHECK(dictionary.Queries().at(0).binds.at(":name") == "EMP");
}

TEST_CASE("ReadCurrentSchema_WhenSessionAnswers_ReturnsTheSchema")
{
    FakeDictionarySession dictionary(OCI8::esvServer19X);
    dictionary.AddRows("CURRENT_SCHEMA", {{FakeValue("SCOTT")}});

    CHECK(Diagram::ReadCurrentSchema(dictionary) == "SCOTT");
}

TEST_CASE("ReadSchemaDiagram_WhenSchemaExceedsTheLimit_ReadsColumnsOfTheKeptTablesOnly")
{
    FakeDictionarySession dictionary(OCI8::esvServer19X);
    dictionary.AddRows("FROM all_tables", {{FakeValue("DEPT")}, {FakeValue("EMP")}, {FakeValue("SALGRADE")}});
    dictionary.AddRows("FROM all_constraints",
                       {{FakeValue("EMP"), FakeValue("EMP_DEPT_FK"), FakeValue("R"), FakeValue("DEPTNO"),
                         FakeValue("SCOTT"), FakeValue("DEPT")}});
    dictionary.AddRows("FROM all_tab_columns", {{FakeValue("ID"), FakeValue("NUMBER"), FakeValue("22"),
                                                 FakeValue(), FakeValue(), FakeValue("0"), FakeValue("N")}});

    const DiagramContent content = Diagram::ReadSchemaDiagram(dictionary, "SCOTT", 2);

    REQUIRE(content.model.tables.size() == 2);
    CHECK(content.model.tables.at(0).name == "DEPT");
    CHECK(content.model.tables.at(1).columns.size() == 1);
    CHECK(content.leftOut == std::vector<std::string>{"SALGRADE"});
    CHECK(dictionary.Queries().size() == 4);
}

TEST_CASE("ReadNeighboursDiagram_WhenTableSelected_KeepsItsNeighboursAndLeavesNothingOut")
{
    FakeDictionarySession dictionary(OCI8::esvServer19X);
    dictionary.AddRows("FROM all_tables", {{FakeValue("DEPT")}, {FakeValue("EMP")}, {FakeValue("SALGRADE")}});
    dictionary.AddRows("FROM all_constraints",
                       {{FakeValue("EMP"), FakeValue("EMP_DEPT_FK"), FakeValue("R"), FakeValue("DEPTNO"),
                         FakeValue("SCOTT"), FakeValue("DEPT")}});

    const DiagramContent content = Diagram::ReadNeighboursDiagram(dictionary, "SCOTT", {"DEPT"});

    REQUIRE(content.model.tables.size() == 2);
    CHECK(content.model.tables.at(1).name == "EMP");
    CHECK(content.leftOut.empty());
}

// Mermaid.

TEST_CASE("MermaidWord_WhenTextHasCharactersOutsideTheGrammar_ReplacesThem")
{
    CHECK(Diagram::MermaidWord("NUMBER(10,2)") == "NUMBER(10,2)");
    CHECK(Diagram::MermaidWord("TIMESTAMP(6) WITH TIME ZONE") == "TIMESTAMP(6)_WITH_TIME_ZONE");
    CHECK(Diagram::MermaidWord("ORDER#") == "ORDER_");
    CHECK(Diagram::MermaidWord("1ST$") == "_1ST_");
    CHECK(Diagram::MermaidWord("pk") == "pk_");
    CHECK(Diagram::MermaidWord("") == "_");
}

TEST_CASE("MermaidName_WhenTextHasQuotesOrPercent_ReplacesThem")
{
    CHECK(Diagram::MermaidName("SCOTT.EMP$HIST") == "SCOTT.EMP$HIST");
    CHECK(Diagram::MermaidName("A\"B%C\\D") == "A_B_C_D");
}

TEST_CASE("WriteDiagramReport_WhenTablesAreKept_DrawsColumnsKeysAndLinks")
{
    const std::string report = Report("SCOTT.EMP and its neighbours", DeptAndEmp());

    CHECK(Contains(report, "# Diagram: SCOTT.EMP and its neighbours\n"));
    CHECK(Contains(report, "Generated on 2026-12-08 14:00:00 by SQLane 1.3.0, database FREE (23.6.0.24.10)"));
    CHECK(Contains(report, "```mermaid\nerDiagram\n"));
    CHECK(
        Contains(report, "    \"DEPT\" {\n        NUMBER(2) DEPTNO PK\n        VARCHAR2(14) DNAME\n    }\n"));
    CHECK(Contains(report, "        VARCHAR2(10) ENAME \"NOT NULL\"\n"));
    CHECK(Contains(report, "        NUMBER(2) DEPTNO FK\n"));
    CHECK(Contains(report, "    \"DEPT\" |o..o{ \"EMP\" : \"EMP_DEPT_FK\"\n"));
    CHECK(Contains(report, "    \"HR.LOCATIONS\" |o..o{ \"EMP\" : \"EMP_LOC_FK\"\n"));
    CHECK(Contains(report, "```\n"));
    CHECK_FALSE(Contains(report, "left out"));
}

TEST_CASE("WriteDiagramReport_WhenForeignKeyIsMandatoryUniqueAndInThePrimaryKey_DrawsAnIdentifyingOneToOne")
{
    DiagramContent content;
    content.model.owner = "APP";
    TableModel order = Table("ORDERS", {Key("ORDERS_PK", KeyKind::Primary, {"ID"})});
    order.columns = {Column("ID", "NUMBER", false)};
    TableModel detail = Table("ORDER_INFO", {Key("ORDER_INFO_PK", KeyKind::Primary, {"ORDER_ID"}),
                                             ForeignKey("ORDER_INFO_FK", {"ORDER_ID"}, "APP", "ORDERS")});
    detail.columns = {Column("ORDER_ID", "NUMBER", false)};
    content.model.tables = {order, detail};

    const std::string report = Report("schema APP", content);

    CHECK(Contains(report, "    \"ORDERS\" ||--o| \"ORDER_INFO\" : \"ORDER_INFO_FK\"\n"));
    CHECK(Contains(report, "        NUMBER ORDER_ID PK, FK\n"));
}

TEST_CASE("WriteDiagramReport_WhenTablesAreLeftOut_ListsThem")
{
    DiagramContent content = DeptAndEmp();
    content.leftOut = {"BONUS", "SALGRADE"};

    const std::string report = Report("schema SCOTT", content);

    CHECK(Contains(
        report, "2 tables of the schema are left out of the diagram, the least linked: BONUS, SALGRADE.\n"));
}

TEST_CASE("WriteDiagramReport_WhenSchemaHasNoTable_SaysSo")
{
    DiagramContent content;
    content.model.owner = "EMPTY";

    const std::string report = Report("schema EMPTY", content);

    CHECK(Contains(report, "The schema EMPTY has no table.\n"));
    CHECK_FALSE(Contains(report, "```mermaid"));
}
