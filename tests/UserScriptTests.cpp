#include "FakeDictionarySession.h"
#include "HealthCheck/HealthReportWriter.h"
#include "OCI8/ServerVersion.h"
#include "UserTools/UserScript.h"

#include <doctest/doctest.h>

#include <sstream>
#include <string>
#include <vector>

using UserTools::ReadUserSetup;
using UserTools::UserAccount;
using UserTools::UserAuthentication;
using UserTools::UserGrant;
using UserTools::UserQuota;
using UserTools::UserSetup;
using UserTools::WriteUserScript;

namespace {

constexpr const char* UserRows = "u.authentication_type";
constexpr const char* QuotaRows = "dba_ts_quotas";
constexpr const char* RoleRows = "dba_role_privs";
constexpr const char* PrivilegeRows = "dba_sys_privs";
constexpr const char* DefaultRows = "database_properties";

HealthCheck::ReportContext Context()
{
    HealthCheck::ReportContext context;
    context.database = "FREE";
    context.container = "FREEPDB1";
    context.version = "23.6.0.24.10";
    context.account = "SYSTEM";
    context.generatedAt = "2026-12-08 10:30:00";
    context.product = "SQLane 1.4.0";
    return context;
}

UserAccount Account(const std::string& name, const std::string& status, UserAuthentication authentication)
{
    UserAccount account;
    account.name = name;
    account.status = status;
    account.authentication = authentication;
    account.defaultTablespace = "USERS";
    account.temporaryTablespace = "TEMP";
    account.profile = "DEFAULT";
    return account;
}

UserGrant Grant(const std::string& name, bool adminOption, bool defaultRole)
{
    UserGrant grant;
    grant.name = name;
    grant.adminOption = adminOption;
    grant.defaultRole = defaultRole;
    return grant;
}

std::string Script(const UserSetup& setup)
{
    std::ostringstream out;
    WriteUserScript(out, Context(), setup);
    return out.str();
}

std::string Script(const UserAccount& account)
{
    UserSetup setup;
    setup.defaultTablespace = "USERS";
    setup.temporaryTablespace = "TEMP";
    setup.users.push_back(account);
    return Script(setup);
}

bool Contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

std::string QueryContaining(const FakeDictionarySession& session, const std::string& fragment)
{
    for (const FakeQuery& query : session.Queries()) {
        if (Contains(query.sql, fragment)) {
            return query.sql;
        }
    }
    return {};
}

// Lines that hold a statement, and how many of them are comments.
struct StatementLines {
    int all = 0;
    int commented = 0;
};

StatementLines CountStatementLines(const std::string& script)
{
    StatementLines count;
    std::istringstream lines(script);
    for (std::string line; std::getline(lines, line);) {
        if (Contains(line, "ALTER USER ") || Contains(line, "CREATE USER ") || Contains(line, "GRANT ") ||
            Contains(line, "REVOKE ")) {
            ++count.all;
            count.commented += line.rfind("-- ", 0) == 0 ? 1 : 0;
        }
    }
    return count;
}

void AddAccountRows(FakeDictionarySession& session)
{
    session.AddRows(UserRows, {{FakeValue("APP"), FakeValue("OPEN"), FakeValue("USERS"), FakeValue("TEMP"),
                                FakeValue("DEFAULT"), FakeValue("PASSWORD")},
                               {FakeValue("OPS$JOE"), FakeValue("EXPIRED & LOCKED"), FakeValue("DATA"),
                                FakeValue("TEMP"), FakeValue("APP_PROFILE"), FakeValue("EXTERNAL")}});
    session.AddRows(QuotaRows, {{FakeValue("APP"), FakeValue("DATA"), FakeValue("100")},
                                {FakeValue("APP"), FakeValue("USERS"), FakeValue("-1")},
                                {FakeValue("GONE"), FakeValue("USERS"), FakeValue("5")}});
    session.AddRows(RoleRows, {{FakeValue("APP"), FakeValue("CONNECT"), FakeValue("NO"), FakeValue("YES")},
                               {FakeValue("APP"), FakeValue("REPORTING"), FakeValue("YES"), FakeValue("NO")},
                               {FakeValue("SYS"), FakeValue("DBA"), FakeValue("YES"), FakeValue("YES")}});
    session.AddRows(PrivilegeRows, {{FakeValue("OPS$JOE"), FakeValue("CREATE VIEW"), FakeValue("NO")}});
    session.AddRows(DefaultRows, {{FakeValue("DEFAULT_PERMANENT_TABLESPACE"), FakeValue("USERS")},
                                  {FakeValue("DEFAULT_TEMP_TABLESPACE"), FakeValue("TEMP")}});
}

} // namespace

// Reading.

TEST_CASE("ReadUserSetup_WhenTheDictionaryListsAccounts_ReadsTheirSettings")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    AddAccountRows(session);

    const UserSetup setup = ReadUserSetup(session);

    REQUIRE(setup.users.size() == 2);
    CHECK(setup.users.at(0).name == "APP");
    CHECK(setup.users.at(0).authentication == UserAuthentication::Password);
    CHECK(setup.users.at(1).status == "EXPIRED & LOCKED");
    CHECK(setup.users.at(1).authentication == UserAuthentication::External);
    CHECK(setup.users.at(1).profile == "APP_PROFILE");
    CHECK(setup.defaultTablespace == "USERS");
    CHECK(setup.temporaryTablespace == "TEMP");
}

TEST_CASE("ReadUserSetup_WhenQuotasAndGrantsAreRead_AttachesThemToTheirAccount")
{
    FakeDictionarySession session(OCI8::esvServer19X);
    AddAccountRows(session);

    const UserSetup setup = ReadUserSetup(session);

    REQUIRE(setup.users.size() == 2);
    const UserAccount& app = setup.users.at(0);
    REQUIRE(app.quotas.size() == 2);
    CHECK(app.quotas.at(0).tablespace == "DATA");
    CHECK(app.quotas.at(0).megabytes == 100);
    CHECK(app.quotas.at(1).unlimited);
    REQUIRE(app.roles.size() == 2);
    CHECK(app.roles.at(1).adminOption);
    CHECK_FALSE(app.roles.at(1).defaultRole);
    REQUIRE(setup.users.at(1).privileges.size() == 1);
    CHECK(setup.users.at(1).privileges.at(0).name == "CREATE VIEW");
}

TEST_CASE("ReadUserSetup_WhenServerIsBefore12c_LeavesOutTheDictionaryOwnersByName")
{
    FakeDictionarySession session(OCI8::esvServer11X);
    AddAccountRows(session);

    static_cast<void>(ReadUserSetup(session));

    CHECK(Contains(QueryContaining(session, UserRows), "NOT IN ('SYS', 'SYSTEM')"));
}

// Writing.

TEST_CASE("WriteUserScript_WhenPasswordAccount_ProposesPasswordWithTheMarkerOnly")
{
    const std::string script = Script(Account("APP", "OPEN", UserAuthentication::Password));

    CHECK(Contains(script, "-- ALTER USER \"APP\" IDENTIFIED BY \"<password>\";"));
    CHECK(Contains(script, "-- ALTER USER \"APP\" PASSWORD EXPIRE;"));
}

TEST_CASE("WriteUserScript_WhenExternalAccount_ProposesNoPassword")
{
    const std::string script = Script(Account("OPS$JOE", "OPEN", UserAuthentication::External));

    CHECK_FALSE(Contains(script, "ALTER USER \"OPS$JOE\" IDENTIFIED BY"));
    CHECK(Contains(script, "authenticated by the operating system"));
}

TEST_CASE("WriteUserScript_WhenAccountIsOpen_ProposesToLockIt")
{
    const std::string script = Script(Account("APP", "OPEN", UserAuthentication::Password));

    CHECK(Contains(script, "-- ALTER USER \"APP\" ACCOUNT LOCK;"));
    CHECK_FALSE(Contains(script, "ACCOUNT UNLOCK"));
}

TEST_CASE("WriteUserScript_WhenAccountIsLocked_ProposesToUnlockIt")
{
    const std::string script = Script(Account("APP", "EXPIRED & LOCKED", UserAuthentication::Password));

    CHECK(Contains(script, "-- ALTER USER \"APP\" ACCOUNT UNLOCK;"));
}

TEST_CASE("WriteUserScript_WhenAccountHasQuotas_ProposesEachAtItsCurrentValue")
{
    UserAccount account = Account("APP", "OPEN", UserAuthentication::Password);
    account.quotas.push_back(UserQuota{"DATA", false, 100});
    account.quotas.push_back(UserQuota{"USERS", true, 0});

    const std::string script = Script(account);

    CHECK(Contains(script, "-- ALTER USER \"APP\" QUOTA 100M ON \"DATA\";"));
    CHECK(Contains(script, "-- ALTER USER \"APP\" QUOTA UNLIMITED ON \"USERS\";"));
}

TEST_CASE("WriteUserScript_WhenAccountHasNoQuota_ProposesOneOnItsDefaultTablespace")
{
    const std::string script = Script(Account("APP", "OPEN", UserAuthentication::Password));

    CHECK(Contains(script, "no quota"));
    CHECK(Contains(script, "-- ALTER USER \"APP\" QUOTA 100M ON \"USERS\";"));
}

TEST_CASE("WriteUserScript_WhenAccountHasGrants_ListsThemAndProposesTheirRevoke")
{
    UserAccount account = Account("APP", "OPEN", UserAuthentication::Password);
    account.roles.push_back(Grant("CONNECT", false, true));
    account.roles.push_back(Grant("REPORTING", true, false));
    account.privileges.push_back(Grant("CREATE VIEW", false, true));

    const std::string script = Script(account);

    CHECK(Contains(script, "REPORTING (admin option, not default)"));
    CHECK(Contains(script, "-- REVOKE \"REPORTING\" FROM \"APP\";"));
    CHECK(Contains(script, "-- REVOKE CREATE VIEW FROM \"APP\";"));
}

TEST_CASE("WriteUserScript_WhenWritten_SetsTablespacesAndProfile")
{
    const std::string script = Script(Account("APP", "OPEN", UserAuthentication::Password));

    CHECK(Contains(script,
                   "-- ALTER USER \"APP\" DEFAULT TABLESPACE \"USERS\" TEMPORARY TABLESPACE \"TEMP\";"));
    CHECK(Contains(script, "-- ALTER USER \"APP\" PROFILE \"DEFAULT\";"));
}

TEST_CASE("WriteUserScript_WhenWritten_EndsWithANewAccountOnTheDatabaseDefaults")
{
    const std::string script = Script(UserSetup{{}, "DATA", "TEMP2"});

    CHECK(Contains(script,
                   "-- CREATE USER \"NEW_USER\" IDENTIFIED BY \"<password>\" DEFAULT TABLESPACE \"DATA\" "
                   "TEMPORARY TABLESPACE \"TEMP2\" QUOTA 100M ON \"DATA\" PASSWORD EXPIRE;"));
    CHECK(Contains(script, "-- GRANT CREATE SESSION TO \"NEW_USER\";"));
    CHECK(Contains(script, "No user account is visible"));
}

TEST_CASE("WriteUserScript_WhenWritten_LeavesEveryStatementAsAComment")
{
    UserAccount account = Account("APP", "OPEN", UserAuthentication::Password);
    account.roles.push_back(Grant("CONNECT", false, true));
    account.quotas.push_back(UserQuota{"DATA", false, 100});

    const StatementLines lines = CountStatementLines(Script(account));

    CHECK(lines.all > 8);
    CHECK(lines.commented == lines.all);
}

TEST_CASE("WriteUserScript_WhenWritten_SaysHowThePasswordIsKept")
{
    const std::string script = Script(Account("APP", "OPEN", UserAuthentication::Password));

    CHECK(Contains(script, "Replace <password>"));
    CHECK(Contains(script, "Container FREEPDB1"));
}
