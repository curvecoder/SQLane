#include "FakeDictionarySession.h"
#include "HealthCheck/HealthReportWriter.h"
#include "OCI8/ServerVersion.h"
#include "SpaceTools/SpaceUsage.h"
#include "SpaceTools/SpaceUsageReportWriter.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <sstream>
#include <string>

using HealthCheck::ReportContext;
using SpaceTools::ReadSpaceUsage;
using SpaceTools::SchemaSpace;
using SpaceTools::SegmentSpace;
using SpaceTools::SpaceUsage;
using SpaceTools::TablespaceContents;
using SpaceTools::TablespaceSpace;
using SpaceTools::WriteSpaceUsageReport;

namespace {

constexpr std::uint64_t MB = 1024ULL * 1024ULL;

// The tablespace query reads dba_free_space, the schema query groups dba_segments by owner, and the largest
// segments query keeps the first rows by ROWNUM.
constexpr const char* TablespaceRows = "dba_free_space";
constexpr const char* SchemaRows = "GROUP BY s.owner";
constexpr const char* SegmentRows = "ROWNUM";

void AddEmptyRows(FakeDictionarySession& session)
{
    session.AddRows(TablespaceRows, {});
    session.AddRows(SchemaRows, {});
    session.AddRows(SegmentRows, {});
}

std::string QueryContaining(const FakeDictionarySession& session, const std::string& fragment)
{
    for (const FakeQuery& query : session.Queries()) {
        if (query.sql.find(fragment) != std::string::npos) {
            return query.sql;
        }
    }
    return {};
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

std::string Report(const SpaceUsage& usage)
{
    std::ostringstream out;
    WriteSpaceUsageReport(out, Context(), usage);
    return out.str();
}

} // namespace

// Tablespaces: name, contents, bigfile, allocated, used and maximum bytes.

TEST_CASE("ReadSpaceUsage_WhenTablespacesAreListed_ReadsTheirContentsAndSizes")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(TablespaceRows,
                    {{FakeValue("TEMP"), FakeValue("TEMPORARY"), FakeValue("NO"), FakeValue("104857600"),
                      FakeValue("2097152"), FakeValue("34359721984")},
                     {FakeValue("UNDOTBS1"), FakeValue("UNDO"), FakeValue("NO"), FakeValue("209715200"),
                      FakeValue("10485760"), FakeValue("34359721984")},
                     {FakeValue("USERS"), FakeValue("PERMANENT"), FakeValue("YES"), FakeValue("5242880"),
                      FakeValue("1048576"), FakeValue("5242880")}});
    session.AddRows(SchemaRows, {});
    session.AddRows(SegmentRows, {});

    const SpaceUsage usage = ReadSpaceUsage(session, 20);

    REQUIRE(usage.tablespaces.size() == 3);
    const TablespaceSpace& temp = usage.tablespaces.at(0);
    CHECK(temp.name == "TEMP");
    CHECK(temp.contents == TablespaceContents::Temporary);
    CHECK_FALSE(temp.bigfile);
    CHECK(temp.allocatedBytes == 100 * MB);
    CHECK(temp.usedBytes == 2 * MB);
    CHECK(temp.maxBytes == 34359721984ULL);
    CHECK(usage.tablespaces.at(1).contents == TablespaceContents::Undo);
    CHECK(usage.tablespaces.at(2).contents == TablespaceContents::Permanent);
    CHECK(usage.tablespaces.at(2).bigfile);
}

TEST_CASE("ReadSpaceUsage_WhenATablespaceHasNoFile_ReadsZeroSizes")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(TablespaceRows, {{FakeValue("EMPTY"), FakeValue("PERMANENT"), FakeValue("NO"),
                                      FakeValue(), FakeValue(), FakeValue()}});
    session.AddRows(SchemaRows, {});
    session.AddRows(SegmentRows, {});

    const SpaceUsage usage = ReadSpaceUsage(session, 20);

    REQUIRE(usage.tablespaces.size() == 1);
    CHECK(usage.tablespaces.at(0).allocatedBytes == 0);
    CHECK(usage.tablespaces.at(0).usedBytes == 0);
    CHECK(usage.tablespaces.at(0).maxBytes == 0);
}

namespace {

std::string TablespaceQueryOf(OCI8::EServerVersion version)
{
    FakeDictionarySession session(version);
    AddEmptyRows(session);
    static_cast<void>(ReadSpaceUsage(session, 20));
    return QueryContaining(session, TablespaceRows);
}

} // namespace

// DBA_TEMP_FREE_SPACE describes a shared TEMP of Autonomous Database apart from its files: its size less its
// free space gave 340 GB used out of 12 GB allocated while no block was in use.
TEST_CASE("ReadSpaceUsage_WhenTemporaryTablespacesAreRead_CountsTheBlocksTheirSortSegmentsUse")
{
    const std::string sql = TablespaceQueryOf(OCI8::esvServer19X);

    CHECK(sql.find("gv$sort_segment") != std::string::npos);
    CHECK(sql.find("dba_temp_free_space") == std::string::npos);
}

TEST_CASE("ReadSpaceUsage_WhenTheServerIsOlderThan11g_StillReadsTemporaryTablespaces")
{
    CHECK(TablespaceQueryOf(OCI8::esvServer10X).find("gv$sort_segment") != std::string::npos);
}

// Schemas: owner, bytes, segments, Oracle-maintained flag.

TEST_CASE("ReadSpaceUsage_WhenSchemasAreListed_ReadsTheirSizeAndOrigin")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(TablespaceRows, {});
    session.AddRows(SchemaRows,
                    {{FakeValue("SYS"), FakeValue("1073741824"), FakeValue("2500"), FakeValue("1")},
                     {FakeValue("SQLT_TEST"), FakeValue("3145728"), FakeValue("12"), FakeValue("0")}});
    session.AddRows(SegmentRows, {});

    const SpaceUsage usage = ReadSpaceUsage(session, 20);

    REQUIRE(usage.schemas.size() == 2);
    const SchemaSpace& sys = usage.schemas.at(0);
    CHECK(sys.owner == "SYS");
    CHECK(sys.bytes == 1024 * MB);
    CHECK(sys.segments == 2500);
    CHECK(sys.oracleMaintained);
    CHECK_FALSE(usage.schemas.at(1).oracleMaintained);
}

TEST_CASE("ReadSpaceUsage_WhenTheServerIsOlderThan12c_DoesNotAskWhichSchemasOracleMaintains")
{
    FakeDictionarySession session(OCI8::esvServer112);
    AddEmptyRows(session);

    static_cast<void>(ReadSpaceUsage(session, 20));

    CHECK(QueryContaining(session, SchemaRows).find("oracle_maintained") == std::string::npos);
}

// Largest segments: owner, name, partition, type, tablespace, bytes, LOB column.

TEST_CASE("ReadSpaceUsage_WhenSegmentsAreListed_ReadsThemAndBindsTheCount")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.AddRows(TablespaceRows, {});
    session.AddRows(SchemaRows, {});
    session.AddRows(
        SegmentRows,
        {{FakeValue("SQLT_TEST"), FakeValue("SYS_LOB0000073193C00002$$"), FakeValue(),
          FakeValue("LOBSEGMENT"), FakeValue("USERS"), FakeValue("8388608"), FakeValue("DOCS.BODY")},
         {FakeValue("SQLT_TEST"), FakeValue("SALES"), FakeValue("P2024"), FakeValue("TABLE PARTITION"),
          FakeValue("USERS"), FakeValue("4194304"), FakeValue()}});

    const SpaceUsage usage = ReadSpaceUsage(session, 5);

    REQUIRE(usage.largestSegments.size() == 2);
    const SegmentSpace& lob = usage.largestSegments.at(0);
    CHECK(lob.owner == "SQLT_TEST");
    CHECK(lob.name == "SYS_LOB0000073193C00002$$");
    CHECK(lob.partition.empty());
    CHECK(lob.type == "LOBSEGMENT");
    CHECK(lob.tablespace == "USERS");
    CHECK(lob.bytes == 8 * MB);
    CHECK(lob.lobColumn == "DOCS.BODY");
    CHECK(usage.largestSegments.at(1).partition == "P2024");
    CHECK(usage.largestSegments.at(1).lobColumn.empty());
    const FakeQuery& query = session.Queries().back();
    REQUIRE(query.binds.count("limit") == 1);
    CHECK(query.binds.at("limit") == "5");
}

TEST_CASE("ReadSpaceUsage_WhenAViewIsNotGranted_PropagatesTheServerError")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    session.FailOn(TablespaceRows, 942);

    CHECK_THROWS_AS(static_cast<void>(ReadSpaceUsage(session, 20)), FakeServerError);
}

// The report.

TEST_CASE("WriteSpaceUsageReport_WhenWritten_StartsWithTheDatabaseAndWhenItWasTaken")
{
    const std::string report = Report(SpaceUsage{});

    CHECK(report.rfind("# Space usage: FREE (23.6.0.24.10, container FREEPDB1)\n\n"
                       "Generated on 2026-12-07 10:30:00 by SQLane 1.1.0, account SYSTEM.\n",
                       0) == 0);
}

TEST_CASE("WriteSpaceUsageReport_WhenTablespacesAreGiven_WritesTheirSizesAndShareOfTheMaximum")
{
    SpaceUsage usage;
    usage.tablespaces.push_back(
        TablespaceSpace{"USERS", TablespaceContents::Permanent, true, 100 * MB, 75 * MB, 1000 * MB});
    usage.tablespaces.push_back(TablespaceSpace{"TEMP", TablespaceContents::Temporary, false, 0, 0, 0});

    const std::string report = Report(usage);

    CHECK(report.find(
              "| Tablespace | Contents | Allocated | Used | Free | Maximum size | Used of maximum |\n") !=
          std::string::npos);
    CHECK(
        report.find("| USERS | Permanent, bigfile | 100.0 MB | 75.0 MB | 25.0 MB | 1000.0 MB | 7.5 % |\n") !=
        std::string::npos);
    CHECK(report.find("| TEMP | Temporary | 0.0 KB | 0.0 KB | 0.0 KB | 0.0 KB | - |\n") != std::string::npos);
    CHECK(report.find("recycle bin") != std::string::npos);
}

TEST_CASE("WriteSpaceUsageReport_WhenSchemasAreGiven_GroupsTheOracleMaintainedOnesOnOneLine")
{
    SpaceUsage usage;
    usage.schemas.push_back(SchemaSpace{"SYS", 1024 * MB, 2500, true});
    usage.schemas.push_back(SchemaSpace{"SQLT_TEST", 3 * MB, 12, false});
    usage.schemas.push_back(SchemaSpace{"AUDSYS", 1 * MB, 10, true});

    const std::string report = Report(usage);

    CHECK(report.find("| SQLT_TEST | 12 | 3.0 MB |\n") != std::string::npos);
    CHECK(report.find("| Oracle-maintained schemas (2) | 2510 | 1.0 GB |\n") != std::string::npos);
    CHECK(report.find("| SYS |") == std::string::npos);
    CHECK(report.find("| SQLT_TEST |") < report.find("| Oracle-maintained schemas"));
}

TEST_CASE("WriteSpaceUsageReport_WhenSegmentsAreGiven_NamesTheirPartitionAndLobColumn")
{
    SpaceUsage usage;
    usage.largestSegments.push_back(SegmentSpace{"SQLT_TEST", "SYS_LOB0000073193C00002$$", "", "LOBSEGMENT",
                                                 "USERS", "DOCS.BODY", 8 * MB});
    usage.largestSegments.push_back(
        SegmentSpace{"SQLT_TEST", "SALES", "P2024", "TABLE PARTITION", "USERS", "", 4 * MB});

    const std::string report = Report(usage);

    CHECK(
        report.find("| SQLT_TEST.SYS_LOB0000073193C00002$$ (DOCS.BODY) | LOBSEGMENT | USERS | 8.0 MB |\n") !=
        std::string::npos);
    CHECK(report.find("| SQLT_TEST.SALES:P2024 | TABLE PARTITION | USERS | 4.0 MB |\n") != std::string::npos);
}

TEST_CASE("WriteSpaceUsageReport_WhenASectionIsEmpty_SaysSoInsteadOfAnEmptyTable")
{
    const std::string report = Report(SpaceUsage{});

    CHECK(report.find("No tablespace.") != std::string::npos);
    CHECK(report.find("No segment.") != std::string::npos);
    CHECK(report.find("| Schema |") == std::string::npos);
}
