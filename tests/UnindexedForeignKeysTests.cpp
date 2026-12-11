#include "FakeDictionarySession.h"
#include "HealthCheck/HealthReportWriter.h"
#include "OCI8/ServerVersion.h"
#include "SchemaTools/ForeignKeyIndexScriptWriter.h"
#include "SchemaTools/UnindexedForeignKeys.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using SchemaTools::ReadUnindexedForeignKeys;
using SchemaTools::UnindexedForeignKey;
using SchemaTools::WriteForeignKeyIndexScript;

namespace {

constexpr const char* KeyRows = "dba_cons_columns";
constexpr const char* IndexRows = "dba_ind_columns";

// One column of a foreign key of APP: constraint, table, parent table, column, child rows.
FakeRow KeyColumn(const std::string& constraintName, const std::string& table, const std::string& column,
                  const FakeValue& rows = FakeValue("1000"))
{
    return {FakeValue("APP"),
            FakeValue(constraintName),
            FakeValue(table),
            FakeValue("APP"),
            FakeValue("ORDERS"),
            FakeValue(column),
            rows};
}

// One column of an index of APP: table, index, column.
FakeRow IndexColumn(const std::string& table, const std::string& index, const std::string& column)
{
    return {FakeValue("APP"), FakeValue(table), FakeValue("APP"), FakeValue(index), FakeValue(column)};
}

std::vector<UnindexedForeignKey> Read(std::vector<FakeRow> keys, std::vector<FakeRow> indexes,
                                      OCI8::EServerVersion version = OCI8::esvServer19X)
{
    FakeDictionarySession session(version);
    session.AddRows(KeyRows, std::move(keys));
    session.AddRows(IndexRows, std::move(indexes));
    return ReadUnindexedForeignKeys(session);
}

HealthCheck::ReportContext Context()
{
    HealthCheck::ReportContext context;
    context.database = "FREE";
    context.container = "FREEPDB1";
    context.version = "23.6.0.24.10";
    context.account = "SYSTEM";
    context.generatedAt = "2026-12-07 10:30:00";
    context.product = "SQLane 1.1.0";
    return context;
}

std::string Script(const std::vector<UnindexedForeignKey>& keys)
{
    std::ostringstream out;
    WriteForeignKeyIndexScript(out, Context(), keys);
    return out.str();
}

bool Contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

UnindexedForeignKey Key(std::int64_t rows)
{
    UnindexedForeignKey key;
    key.owner = "APP";
    key.table = "LINES";
    key.constraintName = "LINES_ORDER_FK";
    key.columns = {"ORDER_ID", "Line Kind"};
    key.parentOwner = "APP";
    key.parentTable = "ORDERS";
    key.childRows = rows;
    key.indexName = "LINES_ORDER_FK_IX";
    return key;
}

} // namespace

// Reading.

TEST_CASE("ReadUnindexedForeignKeys_WhenNoIndexHasTheColumns_ReturnsTheKey")
{
    const auto keys = Read({KeyColumn("LINES_ORDER_FK", "LINES", "ORDER_ID")},
                           {IndexColumn("LINES", "LINES_PK", "LINE_ID")});

    REQUIRE(keys.size() == 1);
    CHECK(keys.at(0).table == "LINES");
    CHECK(keys.at(0).columns == std::vector<std::string>{"ORDER_ID"});
    CHECK(keys.at(0).parentTable == "ORDERS");
    CHECK(keys.at(0).childRows == 1000);
    CHECK(keys.at(0).indexName == "LINES_ORDER_FK_IX");
}

TEST_CASE("ReadUnindexedForeignKeys_WhenAnIndexLeadsWithTheColumnsInAnyOrder_LeavesTheKeyOut")
{
    const auto keys =
        Read({KeyColumn("LINES_FK", "LINES", "ORDER_ID"), KeyColumn("LINES_FK", "LINES", "KIND")},
             {IndexColumn("LINES", "LINES_IX", "KIND"), IndexColumn("LINES", "LINES_IX", "ORDER_ID"),
              IndexColumn("LINES", "LINES_IX", "LINE_ID")});

    CHECK(keys.empty());
}

TEST_CASE("ReadUnindexedForeignKeys_WhenTheIndexHasTheColumnLaterOnly_ReturnsTheKey")
{
    const auto keys =
        Read({KeyColumn("LINES_FK", "LINES", "ORDER_ID")},
             {IndexColumn("LINES", "LINES_IX", "LINE_ID"), IndexColumn("LINES", "LINES_IX", "ORDER_ID")});

    CHECK(keys.size() == 1);
}

TEST_CASE("ReadUnindexedForeignKeys_WhenTheIndexCoversPartOfTheKey_ReturnsTheKey")
{
    const auto keys =
        Read({KeyColumn("LINES_FK", "LINES", "ORDER_ID"), KeyColumn("LINES_FK", "LINES", "KIND")},
             {IndexColumn("LINES", "LINES_IX", "ORDER_ID")});

    REQUIRE(keys.size() == 1);
    CHECK(keys.at(0).columns == std::vector<std::string>{"ORDER_ID", "KIND"});
}

TEST_CASE("ReadUnindexedForeignKeys_WhenTheIndexIsOnAnotherTable_ReturnsTheKey")
{
    const auto keys =
        Read({KeyColumn("LINES_FK", "LINES", "ORDER_ID")}, {IndexColumn("NOTES", "NOTES_IX", "ORDER_ID")});

    CHECK(keys.size() == 1);
}

TEST_CASE("ReadUnindexedForeignKeys_WhenSeveralKeysLackAnIndex_PutsTheLargestChildTableFirst")
{
    const auto keys = Read({KeyColumn("A_FK", "A", "ORDER_ID", FakeValue("10")),
                            KeyColumn("B_FK", "B", "ORDER_ID", FakeValue()),
                            KeyColumn("C_FK", "C", "ORDER_ID", FakeValue("5000"))},
                           {});

    REQUIRE(keys.size() == 3);
    CHECK(keys.at(0).table == "C");
    CHECK(keys.at(1).table == "A");
    CHECK(keys.at(2).table == "B");
    CHECK(keys.at(2).childRows < 0);
}

TEST_CASE("ReadUnindexedForeignKeys_WhenTheServerTakesShortNames_ShortensTheIndexName")
{
    const std::string longName = "ORDER_LINES_REFERENCE_ORDERS_FK"; // 31 characters
    const auto shortKeys = Read({KeyColumn(longName, "LINES", "ORDER_ID")}, {}, OCI8::esvServer12X);
    const auto longKeys = Read({KeyColumn(longName, "LINES", "ORDER_ID")}, {}, OCI8::esvServer19X);

    REQUIRE(shortKeys.size() == 1);
    CHECK(shortKeys.at(0).indexName == "ORDER_LINES_REFERENCE_ORDER_IX");
    CHECK(shortKeys.at(0).indexName.size() == 30);
    REQUIRE(longKeys.size() == 1);
    CHECK(longKeys.at(0).indexName == longName + "_IX");
}

TEST_CASE("ReadUnindexedForeignKeys_Always_ReadsOnlyEnabledKeysOfTheUserSchemas")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(KeyRows, {});
    session.AddRows(IndexRows, {});

    static_cast<void>(ReadUnindexedForeignKeys(session));

    REQUIRE(session.Queries().size() == 2);
    const std::string& sql = session.Queries().at(0).sql;
    CHECK(Contains(sql, "c.status = 'ENABLED'"));
    CHECK(Contains(sql, "oracle_maintained = 'Y'"));
    CHECK(Contains(sql, "NOT LIKE 'BIN$%'"));
}

// Writing.

TEST_CASE("WriteForeignKeyIndexScript_WhenAKeyLacksAnIndex_ProposesItWithACommentBefore")
{
    const std::string script = Script({Key(1200)});

    CHECK(Contains(script, "-- Unindexed foreign keys: FREE (23.6.0.24.10, container FREEPDB1)\n"));
    CHECK(Contains(script, "-- 1 foreign key without an index, largest child table first.\n"));
    CHECK(Contains(script,
                   "-- APP.LINES (1200 rows): LINES_ORDER_FK (ORDER_ID, Line Kind) references APP.ORDERS\n"
                   "CREATE INDEX \"APP\".\"LINES_ORDER_FK_IX\" ON \"APP\".\"LINES\" "
                   "(\"ORDER_ID\", \"Line Kind\");\n"));
}

TEST_CASE("WriteForeignKeyIndexScript_WhenTheTableHasNoStatistics_SaysSo")
{
    const std::string script = Script({Key(-1), Key(1)});

    CHECK(Contains(script, "-- APP.LINES (no statistics): "));
    CHECK(Contains(script, "-- APP.LINES (1 row): "));
    CHECK(Contains(script, "-- 2 foreign keys without an index"));
}

TEST_CASE("WriteForeignKeyIndexScript_WhenEveryKeyHasAnIndex_SaysSoWithoutStatement")
{
    const std::string script = Script({});

    CHECK(Contains(script, "-- Every enabled foreign key has an index on its columns.\n"));
    CHECK_FALSE(Contains(script, "CREATE INDEX \""));
}
