#include "FakeDictionarySession.h"
#include "HealthCheck/HealthReportWriter.h"
#include "OCI8/ServerVersion.h"
#include "SessionTools/BlockingSessions.h"
#include "SessionTools/SessionFormatter.h"
#include "SessionTools/UserSessions.h"

#include <doctest/doctest.h>

#include <optional>
#include <sstream>
#include <string>
#include <vector>

using SessionTools::BlockingSession;
using SessionTools::UserSession;

namespace {

HealthCheck::ReportContext Context()
{
    HealthCheck::ReportContext context;
    context.database = "FREE";
    context.container = "FREEPDB1";
    context.version = "23.6.0.24.10";
    context.account = "SYSTEM";
    context.generatedAt = "2026-12-08 10:30:00";
    context.product = "SQLane 1.2.0";
    return context;
}

bool Contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

UserSession Session(int sid, const std::string& status)
{
    UserSession session;
    session.sid = sid;
    session.serial = 100 + sid;
    session.username = "APP";
    session.status = status;
    session.lastCallSeconds = 192;
    return session;
}

std::string SessionsScript(const std::vector<UserSession>& sessions)
{
    std::ostringstream out;
    SessionTools::WriteSessionsScript(out, Context(), sessions);
    return out.str();
}

BlockingSession Blocking(int sid, std::optional<int> blocker)
{
    BlockingSession session;
    session.sid = sid;
    session.serial = 100 + sid;
    session.username = "APP";
    session.status = blocker ? "ACTIVE" : "INACTIVE";
    session.lastCallSeconds = 340;
    session.waitSeconds = 65;
    session.blockingSid = blocker;
    if (blocker) {
        session.event = "enq: TX - row lock contention";
        session.waitObject = "APP.ORDERS";
    }
    return session;
}

std::string BlockingScript(const std::vector<BlockingSession>& sessions)
{
    std::ostringstream out;
    SessionTools::WriteBlockingScript(out, Context(), sessions);
    return out.str();
}

} // namespace

// Formatting.

TEST_CASE("FormatElapsed_WhenUnderADay_WritesHoursMinutesSeconds")
{
    CHECK(SessionTools::FormatElapsed(0) == "00:00:00");
    CHECK(SessionTools::FormatElapsed(192) == "00:03:12");
    CHECK(SessionTools::FormatElapsed(86399) == "23:59:59");
}

TEST_CASE("FormatElapsed_WhenADayOrMore_WritesTheDaysFirst")
{
    CHECK(SessionTools::FormatElapsed((2 * 86400) + (3 * 3600) + (4 * 60) + 5) == "2 d 03:04:05");
}

TEST_CASE("KillSessionStatement_Always_WritesTheStatementAsAComment")
{
    CHECK(SessionTools::KillSessionStatement(142, 5871) ==
          "-- ALTER SYSTEM KILL SESSION '142,5871' IMMEDIATE;");
}

TEST_CASE("SingleLine_WhenTheTextSpansLines_JoinsThemWithSingleSpaces")
{
    CHECK(SessionTools::SingleLine("SELECT *\r\n  FROM\tdual  ", 80) == "SELECT * FROM dual");
}

TEST_CASE("SingleLine_WhenTheTextIsLonger_CutsItWithAnEllipsis")
{
    CHECK(SessionTools::SingleLine("UPDATE orders SET status = 1", 10) == "UPDATE ord...");
}

// Sessions.

TEST_CASE("ReadUserSessions_WhenTheViewListsSessions_ReturnsTheirColumns")
{
    FakeDictionarySession dictionary(OCI8::esvServer19X);
    dictionary.AddRows(
        "v$session", {{FakeValue("142"), FakeValue("5871"), FakeValue("APP"), FakeValue("ACTIVE"),
                       FakeValue("jdoe"), FakeValue("WS01"), FakeValue("java.exe"), FakeValue("Billing"),
                       FakeValue("enq: TX - row lock contention"), FakeValue("Application"), FakeValue("192"),
                       FakeValue("7f3k2"), FakeValue("UPDATE orders SET status = :1"), FakeValue("151")},
                      {FakeValue("160"), FakeValue("90"), FakeValue("HR"), FakeValue("INACTIVE"), FakeValue(),
                       FakeValue(), FakeValue(), FakeValue(), FakeValue("SQL*Net message from client"),
                       FakeValue("Idle"), FakeValue("3600"), FakeValue(), FakeValue(), FakeValue()}});

    const std::vector<UserSession> sessions = SessionTools::ReadUserSessions(dictionary);

    REQUIRE(sessions.size() == 2);
    CHECK(sessions.at(0).sid == 142);
    CHECK(sessions.at(0).serial == 5871);
    CHECK(sessions.at(0).machine == "WS01");
    CHECK(sessions.at(0).lastCallSeconds == 192);
    CHECK(sessions.at(0).sqlText == "UPDATE orders SET status = :1");
    CHECK(sessions.at(0).blockingSid == std::optional<int>(151));
    CHECK_FALSE(sessions.at(1).blockingSid.has_value());
    const std::string& sql = dictionary.Queries().at(0).sql;
    CHECK(Contains(sql, "s.type = 'USER'"));
    CHECK(Contains(sql, "SYS_CONTEXT('USERENV', 'SID')"));
}

TEST_CASE("WriteSessionsScript_WhenASessionWaits_WritesItsWaitSqlAndCommentedKill")
{
    UserSession session = Session(142, "ACTIVE");
    session.osUser = "jdoe";
    session.machine = "WS01";
    session.program = "java.exe";
    session.event = "enq: TX - row lock contention";
    session.waitClass = "Application";
    session.sqlId = "7f3k2";
    session.sqlText = "UPDATE orders\n   SET status = :1";
    session.blockingSid = 151;

    const std::string script = SessionsScript({session, Session(160, "INACTIVE")});

    CHECK(Contains(script, "-- Sessions: FREE"));
    CHECK(Contains(script, "-- 2 user sessions, 1 active.\n"));
    CHECK(Contains(script, "-- 142,242 APP, ACTIVE for 00:03:12\n"));
    CHECK(Contains(script, "--   OS user jdoe, machine WS01, program java.exe\n"));
    CHECK(Contains(script, "--   waits on enq: TX - row lock contention, blocked by session 151\n"));
    CHECK(Contains(script, "--   SQL 7f3k2: UPDATE orders SET status = :1\n"));
    CHECK(Contains(script, "-- ALTER SYSTEM KILL SESSION '142,242' IMMEDIATE;\n"));
    CHECK(Contains(script, "-- 160,260 APP, INACTIVE for 00:03:12\n"));
}

TEST_CASE("WriteSessionsScript_WhenTheWaitIsIdle_LeavesTheWaitOut")
{
    UserSession session = Session(160, "INACTIVE");
    session.event = "SQL*Net message from client";
    session.waitClass = "Idle";

    const std::string script = SessionsScript({session});

    CHECK_FALSE(Contains(script, "waits on"));
}

TEST_CASE("WriteSessionsScript_WhenNoOtherSession_SaysSo")
{
    const std::string script = SessionsScript({});

    CHECK(Contains(script, "-- No other user session is connected to this instance.\n"));
    CHECK_FALSE(Contains(script, "KILL SESSION '"));
}

// Blocking.

TEST_CASE("ReadBlockingSessions_Always_ReadsTheWaitersAndTheirBlockers")
{
    FakeDictionarySession dictionary(OCI8::esvServer19X);
    dictionary.AddRows("v$session",
                       {{FakeValue("151"), FakeValue("233"), FakeValue("HR"), FakeValue("ACTIVE"),
                         FakeValue("65"), FakeValue("enq: TX - row lock contention"), FakeValue("65"),
                         FakeValue("142"), FakeValue("APP.ORDERS"), FakeValue("UPDATE orders")}});

    const std::vector<BlockingSession> sessions = SessionTools::ReadBlockingSessions(dictionary);

    REQUIRE(sessions.size() == 1);
    CHECK(sessions.at(0).sid == 151);
    CHECK(sessions.at(0).waitSeconds == 65);
    CHECK(sessions.at(0).blockingSid == std::optional<int>(142));
    CHECK(sessions.at(0).waitObject == "APP.ORDERS");
    const std::string& sql = dictionary.Queries().at(0).sql;
    CHECK(Contains(sql, "blocking_session IS NOT NULL"));
    CHECK(Contains(sql, "wait_time_micro"));
}

TEST_CASE("ReadBlockingSessions_WhenTheServerIsOlderThan11g_ReadsSecondsInWait")
{
    FakeDictionarySession dictionary(OCI8::esvServer10X);
    dictionary.AddRows("v$session", {});

    static_cast<void>(SessionTools::ReadBlockingSessions(dictionary));

    REQUIRE(dictionary.Queries().size() == 1);
    CHECK(Contains(dictionary.Queries().at(0).sql, "seconds_in_wait"));
}

TEST_CASE("WriteBlockingScript_WhenAChainExists_WritesTheBlockerThenItsWaitersIndented")
{
    const std::string script =
        BlockingScript({Blocking(142, std::nullopt), Blocking(151, 142), Blocking(160, 151)});

    CHECK(Contains(script, "-- 1 blocking session, 2 waiting sessions.\n"));
    CHECK(Contains(script,
                   "-- 142,242 APP, INACTIVE for 00:05:40\n"
                   "--   151,251 APP waits 00:01:05 on enq: TX - row lock contention, object APP.ORDERS\n"
                   "--     160,260 APP waits 00:01:05 on enq: TX - row lock contention, object APP.ORDERS\n"
                   "-- ALTER SYSTEM KILL SESSION '142,242' IMMEDIATE;\n"));
    CHECK_FALSE(Contains(script, "KILL SESSION '151,251'"));
}

TEST_CASE("WriteBlockingScript_WhenTheBlockerIsNotListed_StartsTheChainAtTheWaiter")
{
    const std::string script = BlockingScript({Blocking(151, 142)});

    CHECK(Contains(script,
                   "-- 151,251 APP waits 00:01:05 on enq: TX - row lock contention, object APP.ORDERS "
                   "(blocker 142 not read: another instance, or gone)\n"));
    CHECK_FALSE(Contains(script, "KILL SESSION '"));
}

TEST_CASE("WriteBlockingScript_WhenSessionsWaitForEachOther_ListsThemAsADeadlock")
{
    const std::string script = BlockingScript({Blocking(151, 160), Blocking(160, 151)});

    CHECK(Contains(script,
                   "-- Sessions waiting for each other (a deadlock, which Oracle breaks within seconds):\n"));
    CHECK(Contains(script, "--   151,251 APP waits"));
    CHECK(Contains(script, "--   160,260 APP waits"));
}

TEST_CASE("WriteBlockingScript_WhenNoSessionWaits_SaysSo")
{
    const std::string script = BlockingScript({});

    CHECK(Contains(script, "-- Blocking sessions: FREE"));
    CHECK(Contains(script, "-- No session waits for another.\n"));
}
