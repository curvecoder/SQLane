#include "FakeDictionarySession.h"
#include "HealthCheck/Finding.h"
#include "HealthCheck/HealthReportWriter.h"
#include "OCI8/ServerVersion.h"
#include "SpaceTools/ReclaimScriptWriter.h"
#include "SpaceTools/ReclaimableSpace.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using HealthCheck::CheckMode;
using HealthCheck::ReportContext;
using SpaceTools::ReadReclaimableSpace;
using SpaceTools::ReclaimableSegment;
using SpaceTools::ReclaimableSpace;
using SpaceTools::ReclaimLimits;
using SpaceTools::RecycleBinSpace;
using SpaceTools::SegmentAction;
using SpaceTools::ShrinkableFile;
using SpaceTools::WriteReclaimScript;

namespace {

constexpr std::uint64_t MB = 1024ULL * 1024ULL;

constexpr const char* RecycleRows = "dba_recyclebin";
constexpr const char* SegmentRows = "dba_segments";
constexpr const char* FileRows = "dba_extents";

// A candidate segment: owner, name, type, tablespace, bytes, used bytes, segment space management, row
// movement, compression, LONG columns, indexes that forbid a shrink.
FakeRow Segment(const std::string& name, const std::string& type, const FakeValue& used,
                const std::string& spaceManagement = "AUTO", const std::string& longColumns = "0",
                const std::string& blockingIndexes = "0", const std::string& compression = "DISABLED")
{
    return {FakeValue("APP"),           FakeValue(name),           FakeValue(type),
            FakeValue("USERS"),         FakeValue("104857600"),    used,
            FakeValue(spaceManagement), FakeValue("DISABLED"),     FakeValue(compression),
            FakeValue(longColumns),     FakeValue(blockingIndexes)};
}

ReclaimableSpace Read(FakeDictionarySession& session, CheckMode mode)
{
    return ReadReclaimableSpace(session, mode, ReclaimLimits{});
}

ReclaimableSpace ReadSegments(OCI8::EServerVersion version, CheckMode mode, std::vector<FakeRow> rows)
{
    FakeDictionarySession session(version);
    session.AddRows(RecycleRows, {});
    session.AddRows(SegmentRows, std::move(rows));
    session.AddRows(FileRows, {});
    return Read(session, mode);
}

const FakeQuery* QueryWith(const FakeDictionarySession& session, const std::string& fragment)
{
    for (const FakeQuery& query : session.Queries()) {
        if (query.sql.find(fragment) != std::string::npos) {
            return &query;
        }
    }
    return nullptr;
}

std::string QueryContaining(const FakeDictionarySession& session, const std::string& fragment)
{
    const FakeQuery* query = QueryWith(session, fragment);
    return query != nullptr ? query->sql : std::string();
}

ReportContext Context()
{
    ReportContext context;
    context.database = "FREE";
    context.container = "FREEPDB1";
    context.version = "23.6.0.24.10";
    context.account = "SYSTEM";
    context.generatedAt = "2026-12-07 10:30:00";
    context.product = "SQLane 1.1.0";
    return context;
}

std::string Script(const ReclaimableSpace& space)
{
    std::ostringstream out;
    WriteReclaimScript(out, Context(), space, ReclaimLimits{});
    return out.str();
}

bool Contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

ReclaimableSegment TableSegment(SegmentAction action, bool rowMovementEnabled, const std::string& obstacle)
{
    return ReclaimableSegment{"APP",  "ORDERS",           "TABLE", "USERS", 100 * MB, 60 * MB,
                              action, rowMovementEnabled, obstacle};
}

} // namespace

// Reading.

TEST_CASE("ReadReclaimableSpace_WhenTheRecycleBinHoldsObjects_ReadsThemByOwnerAndTablespace")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(RecycleRows,
                    {{FakeValue("APP"), FakeValue("USERS"), FakeValue("3"), FakeValue("5242880")}});
    session.AddRows(SegmentRows, {});
    session.AddRows(FileRows, {});

    const ReclaimableSpace space = Read(session, CheckMode::Quick);

    REQUIRE(space.recycleBin.size() == 1);
    CHECK(space.recycleBin.at(0).owner == "APP");
    CHECK(space.recycleBin.at(0).tablespace == "USERS");
    CHECK(space.recycleBin.at(0).objects == 3);
    CHECK(space.recycleBin.at(0).bytes == 5 * MB);
}

TEST_CASE("ReadReclaimableSpace_WhenAFileEndsWellAfterItsLastUsedBlock_ProposesItRoundedUpToTheMegabyte")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(RecycleRows, {});
    session.AddRows(SegmentRows, {});
    session.AddRows(
        FileRows,
        {{FakeValue("/u01/users01.dbf"), FakeValue("USERS"), FakeValue("104857600"), FakeValue("5300000")},
         {FakeValue("/u01/tools01.dbf"), FakeValue("TOOLS"), FakeValue("20971520"), FakeValue("15728640")},
         {FakeValue("/u01/empty01.dbf"), FakeValue("EMPTY"), FakeValue("52428800"), FakeValue("0")}});

    const ReclaimableSpace space = Read(session, CheckMode::Quick);

    REQUIRE(space.files.size() == 2);
    const ShrinkableFile& users = space.files.at(0);
    CHECK(users.fileName == "/u01/users01.dbf");
    CHECK(users.tablespace == "USERS");
    CHECK(users.bytes == 100 * MB);
    CHECK(users.minimumBytes == 6 * MB);
    CHECK(space.files.at(1).tablespace == "EMPTY");
    CHECK(space.files.at(1).minimumBytes == 1 * MB);
}

TEST_CASE("ReadReclaimableSpace_WhenQuick_EstimatesTablesFromStatisticsAndBindsTheMinimumSize")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(RecycleRows, {});
    session.AddRows(SegmentRows, {});
    session.AddRows(FileRows, {});

    const ReclaimableSpace space = Read(session, CheckMode::Quick);

    CHECK(space.mode == CheckMode::Quick);
    const FakeQuery* query = QueryWith(session, SegmentRows);
    REQUIRE(query != nullptr);
    CHECK(Contains(query->sql, "num_rows"));
    CHECK_FALSE(Contains(query->sql, "DBMS_SPACE"));
    CHECK_FALSE(Contains(query->sql, "'INDEX'"));
    CHECK(query->binds.at("min_bytes") == "10485760");
}

TEST_CASE("ReadReclaimableSpace_WhenFullOn12cOrLater_MeasuresTablesAndIndexesWithDbmsSpace")
{
    FakeDictionarySession session(OCI8::esvServer12X);
    session.AddRows(RecycleRows, {});
    session.AddRows(SegmentRows, {});
    session.AddRows(FileRows, {});

    const ReclaimableSpace space = Read(session, CheckMode::Full);

    CHECK(space.mode == CheckMode::Full);
    const std::string sql = QueryContaining(session, SegmentRows);
    CHECK(sql.rfind("WITH FUNCTION", 0) == 0);
    CHECK(Contains(sql, "DBMS_SPACE.SPACE_USAGE"));
    CHECK(Contains(sql, "'INDEX'"));
}

TEST_CASE("ReadReclaimableSpace_WhenFullIsAskedOfAnOlderServer_FallsBackToQuick")
{
    FakeDictionarySession session(OCI8::esvServer112);
    session.AddRows(RecycleRows, {});
    session.AddRows(SegmentRows, {});
    session.AddRows(FileRows, {});

    const ReclaimableSpace space = Read(session, CheckMode::Full);

    CHECK(space.mode == CheckMode::Quick);
    CHECK_FALSE(Contains(QueryContaining(session, SegmentRows), "DBMS_SPACE"));
    CHECK_FALSE(Contains(QueryContaining(session, SegmentRows), "oracle_maintained"));
}

TEST_CASE("ReadReclaimableSpace_WhenASegmentIsMostlyEmpty_ProposesAShrinkWithItsReclaimableSpace")
{
    const ReclaimableSpace space = ReadSegments(OCI8::esvServer19X, CheckMode::Full,
                                                {Segment("ORDERS", "TABLE", FakeValue("41943040"))});

    REQUIRE(space.segments.size() == 1);
    const ReclaimableSegment& orders = space.segments.at(0);
    CHECK(orders.owner == "APP");
    CHECK(orders.name == "ORDERS");
    CHECK(orders.type == "TABLE");
    CHECK(orders.tablespace == "USERS");
    CHECK(orders.bytes == 100 * MB);
    CHECK(orders.reclaimableBytes == 60 * MB);
    CHECK(orders.action == SegmentAction::ShrinkTable);
    CHECK_FALSE(orders.rowMovementEnabled);
    CHECK(orders.shrinkObstacle.empty());
}

TEST_CASE("ReadReclaimableSpace_WhenTooLittleCanBeReclaimed_LeavesTheSegmentOut")
{
    const ReclaimableSpace space = ReadSegments(OCI8::esvServer19X, CheckMode::Full,
                                                {Segment("FULL_TABLE", "TABLE", FakeValue("94371840"))});

    CHECK(space.segments.empty());
    CHECK(space.segmentsNotMeasured == 0);
}

TEST_CASE("ReadReclaimableSpace_WhenASegmentCouldNotBeMeasured_CountsIt")
{
    const ReclaimableSpace space =
        ReadSegments(OCI8::esvServer19X, CheckMode::Full,
                     {Segment("NO_STATS", "TABLE", FakeValue()), Segment("OTHER", "INDEX", FakeValue())});

    CHECK(space.segments.empty());
    CHECK(space.segmentsNotMeasured == 2);
}

TEST_CASE("ReadReclaimableSpace_WhenATableCannotBeShrunk_ProposesAMoveAndSaysWhy")
{
    const ReclaimableSpace space =
        ReadSegments(OCI8::esvServer19X, CheckMode::Quick,
                     {Segment("WITH_LONG", "TABLE", FakeValue("10485760"), "AUTO", "1"),
                      Segment("WITH_FBI", "TABLE", FakeValue("10485760"), "AUTO", "0", "2"),
                      Segment("COMPRESSED", "TABLE", FakeValue("10485760"), "AUTO", "0", "0", "ENABLED"),
                      Segment("MANUAL", "TABLE", FakeValue("10485760"), "MANUAL")});

    REQUIRE(space.segments.size() == 4);
    CHECK(space.segments.at(0).shrinkObstacle == "LONG column");
    CHECK(space.segments.at(1).action == SegmentAction::MoveTableOnline);
    CHECK(space.segments.at(1).shrinkObstacle == "function-based, domain or bitmap join index");
    CHECK(space.segments.at(2).shrinkObstacle == "compressed table");
    CHECK(space.segments.at(3).shrinkObstacle == "manual segment space management");
}

TEST_CASE("ReadReclaimableSpace_WhenATableHasALongColumn_ProposesNoStatement")
{
    const ReclaimableSpace space =
        ReadSegments(OCI8::esvServer19X, CheckMode::Quick,
                     {Segment("WITH_LONG", "TABLE", FakeValue("10485760"), "AUTO", "1")});

    REQUIRE(space.segments.size() == 1);
    CHECK(space.segments.at(0).action == SegmentAction::CopyOnly);
}

TEST_CASE("ReadReclaimableSpace_WhenATableCannotBeShrunkBefore19c_ProposesAPlainMove")
{
    const ReclaimableSpace space =
        ReadSegments(OCI8::esvServer12X, CheckMode::Quick,
                     {Segment("COMPRESSED", "TABLE", FakeValue("10485760"), "AUTO", "0", "0", "ENABLED")});

    REQUIRE(space.segments.size() == 1);
    CHECK(space.segments.at(0).action == SegmentAction::MoveTable);
}

TEST_CASE("ReadReclaimableSpace_WhenAnIndexIsMostlyEmpty_ProposesAShrinkOfTheIndex")
{
    const ReclaimableSpace space = ReadSegments(OCI8::esvServer19X, CheckMode::Full,
                                                {Segment("ORDERS_IX", "INDEX", FakeValue("10485760"))});

    REQUIRE(space.segments.size() == 1);
    CHECK(space.segments.at(0).action == SegmentAction::ShrinkIndex);
}

TEST_CASE("ReadReclaimableSpace_WhenSegmentsAreRead_SortsThemByReclaimableSpace")
{
    const ReclaimableSpace space = ReadSegments(
        OCI8::esvServer19X, CheckMode::Full,
        {Segment("HALF", "TABLE", FakeValue("52428800")), Segment("MOST", "TABLE", FakeValue("10485760"))});

    REQUIRE(space.segments.size() == 2);
    CHECK(space.segments.at(0).name == "MOST");
    CHECK(space.segments.at(1).name == "HALF");
}

// The script.

TEST_CASE("WriteReclaimScript_WhenWritten_StartsWithTheDatabaseTheModeAndTheLimits")
{
    ReclaimableSpace space;
    space.mode = CheckMode::Full;

    const std::string script = Script(space);

    CHECK(script.rfind("-- Reclaimable space: FREE (23.6.0.24.10, container FREEPDB1)\n"
                       "-- Generated on 2026-12-07 10:30:00 by SQLane 1.1.0, account SYSTEM.\n",
                       0) == 0);
    CHECK(Contains(script, "full mode"));
    CHECK(Contains(script, "Nothing below has run"));
    CHECK(Contains(script, "segments of at least 10.0 MB with at least 20 % reclaimable"));
    CHECK(Contains(script, "data files with at least 10.0 MB above their last used block"));
}

TEST_CASE("WriteReclaimScript_WhenQuick_SaysTheEstimateComesFromStatisticsWithoutIndexes")
{
    const std::string script = Script(ReclaimableSpace{});

    CHECK(Contains(script, "quick mode"));
    CHECK(Contains(script, "indexes are not measured"));
}

TEST_CASE("WriteReclaimScript_WhenNothingCanBeReclaimed_SaysSo")
{
    const std::string script = Script(ReclaimableSpace{});

    CHECK(Contains(script, "-- Nothing to reclaim above the limits.\n"));
    CHECK_FALSE(Contains(script, "ALTER "));
    CHECK_FALSE(Contains(script, "PURGE "));
}

TEST_CASE("WriteReclaimScript_WhenTheRecycleBinHoldsObjects_PurgesItByTablespaceAndOwner")
{
    ReclaimableSpace space;
    space.recycleBin.push_back(RecycleBinSpace{"APP", "USERS", 3, 5 * MB});

    const std::string script = Script(space);

    // SQL*Plus takes a comment after the semicolon for the rest of the statement: comments go on the line
    // before.
    CHECK(Contains(script, "-- APP: 3 objects, 5.0 MB\nPURGE TABLESPACE \"USERS\" USER \"APP\";\n"));
    CHECK(Contains(script, "FLASHBACK TABLE"));
}

TEST_CASE("WriteReclaimScript_WhenACountIsOne_WritesItInTheSingular")
{
    ReclaimableSpace space;
    space.recycleBin.push_back(RecycleBinSpace{"APP", "USERS", 1, 5 * MB});
    space.files.push_back(ShrinkableFile{"/u01/users01.dbf", "USERS", 100 * MB, 6 * MB});

    const std::string script = Script(space);

    CHECK(Contains(script, "-- 1. Recycle bin: 5.0 MB in 1 object."));
    CHECK(Contains(script, "-- APP: 1 object, 5.0 MB\n"));
    CHECK(Contains(script, "above their last used block in 1 file."));
}

TEST_CASE("WriteReclaimScript_WhenATableCanBeShrunk_EnablesRowMovementOnlyForTheShrink")
{
    ReclaimableSpace space;
    space.segments.push_back(TableSegment(SegmentAction::ShrinkTable, false, ""));

    const std::string script = Script(space);

    CHECK(Contains(script, "-- APP.ORDERS (TABLE, USERS): 60.0 MB of 100.0 MB reclaimable\n"
                           "ALTER TABLE \"APP\".\"ORDERS\" ENABLE ROW MOVEMENT;\n"
                           "ALTER TABLE \"APP\".\"ORDERS\" SHRINK SPACE CASCADE;\n"
                           "ALTER TABLE \"APP\".\"ORDERS\" DISABLE ROW MOVEMENT;\n"));
    CHECK(Contains(script, "ROWID"));
}

TEST_CASE("WriteReclaimScript_WhenRowMovementIsAlreadyEnabled_OnlyShrinks")
{
    ReclaimableSpace space;
    space.segments.push_back(TableSegment(SegmentAction::ShrinkTable, true, ""));

    const std::string script = Script(space);

    CHECK(Contains(script, "ALTER TABLE \"APP\".\"ORDERS\" SHRINK SPACE CASCADE;\n"));
    CHECK_FALSE(Contains(script, "ROW MOVEMENT;"));
}

TEST_CASE("WriteReclaimScript_WhenATableMustMove_SaysWhyAndWhatTheMoveDoes")
{
    ReclaimableSpace space;
    space.segments.push_back(TableSegment(SegmentAction::MoveTableOnline, false, "compressed table"));
    space.segments.push_back(ReclaimableSegment{"APP", "OLD", "TABLE", "USERS", 100 * MB, 60 * MB,
                                                SegmentAction::MoveTable, false, "compressed table"});

    const std::string script = Script(space);

    CHECK(Contains(script, "-- SHRINK SPACE is not possible (compressed table)\n"
                           "ALTER TABLE \"APP\".\"ORDERS\" MOVE ONLINE;\n"));
    CHECK(Contains(script, "ALTER TABLE \"APP\".\"OLD\" MOVE;\n"));
    CHECK(Contains(script, "unusable"));
}

TEST_CASE("WriteReclaimScript_WhenATableHasALongColumn_ExplainsThatOnlyACopyHelps")
{
    ReclaimableSpace space;
    space.segments.push_back(TableSegment(SegmentAction::CopyOnly, false, "LONG column"));

    const std::string script = Script(space);

    CHECK(Contains(script, "-- APP.ORDERS (TABLE, USERS): 60.0 MB of 100.0 MB reclaimable\n"
                           "-- Neither SHRINK SPACE nor MOVE works on a table with a LONG column"));
    CHECK_FALSE(Contains(script, "ALTER TABLE"));
}

TEST_CASE("WriteReclaimScript_WhenAnIndexCanBeShrunk_ShrinksIt")
{
    ReclaimableSpace space;
    space.segments.push_back(ReclaimableSegment{"APP", "ORDERS_IX", "INDEX", "USERS", 100 * MB, 60 * MB,
                                                SegmentAction::ShrinkIndex, false, ""});

    const std::string script = Script(space);

    CHECK(Contains(script, "ALTER INDEX \"APP\".\"ORDERS_IX\" SHRINK SPACE;\n"));
}

TEST_CASE("WriteReclaimScript_WhenAFileCanShrink_ResizesItToItsLastUsedBlock")
{
    ReclaimableSpace space;
    space.files.push_back(ShrinkableFile{"/u01/oradata/O'NEIL01.dbf", "USERS", 100 * MB, 6 * MB});

    const std::string script = Script(space);

    CHECK(Contains(script, "-- USERS: 100.0 MB now\n"
                           "ALTER DATABASE DATAFILE '/u01/oradata/O''NEIL01.dbf' RESIZE 6M;\n"));
    CHECK(Contains(script, "again after steps 1 and 2"));
}

TEST_CASE("WriteReclaimScript_WhenSegmentsWereNotMeasured_CountsThem")
{
    ReclaimableSpace space;
    space.segmentsNotMeasured = 4;

    const std::string script = Script(space);

    CHECK(Contains(script, "-- 4 segments could not be measured"));
}

TEST_CASE("ReclaimLimitsFromSettings_WhenGivenMegabytes_ConvertsThemToBytes")
{
    const SpaceTools::ReclaimLimits limits = SpaceTools::ReclaimLimitsFromSettings({25, 30, 50});

    CHECK(limits.minimumSegmentBytes == 25ULL * 1024ULL * 1024ULL);
    CHECK(limits.minimumReclaimablePercent == 30);
    CHECK(limits.minimumFileGainBytes == 50ULL * 1024ULL * 1024ULL);
}

TEST_CASE("ReclaimLimitsFromSettings_WhenAValueIsOutsideItsRange_KeepsItsDefault")
{
    const SpaceTools::ReclaimLimits defaults;

    const SpaceTools::ReclaimLimits limits = SpaceTools::ReclaimLimitsFromSettings({0, 100, -5});

    CHECK(limits.minimumSegmentBytes == defaults.minimumSegmentBytes);
    CHECK(limits.minimumReclaimablePercent == defaults.minimumReclaimablePercent);
    CHECK(limits.minimumFileGainBytes == defaults.minimumFileGainBytes);
}
