/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2004 Aleksey Kochetov

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
*/

#include "SessionTools/UserSessions.h"

#include "HealthCheck/HealthReportWriter.h"
#include "HealthCheck/ScriptTitleWriter.h"
#include "MetaDictionary/DictionarySession.h"
#include "ReportScope/ReportScope.h"
#include "ReportScope/ScopePreview.h"
#include "ReportScope/ScopeTarget.h"
#include "SessionTools/SessionFormatter.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace SessionTools {

namespace {

// Enough of a statement to recognise it; the full text is in V$SQL under its SQL_ID.
constexpr std::size_t SqlTextLength = 200;

std::string Counted(std::size_t count, const std::string& noun)
{
    return std::to_string(count) + " " + noun + (count == 1 ? "" : "s");
}

void WriteClient(std::ostream& out, const UserSession& session)
{
    std::string client;
    const auto add = [&client](const char* label, const std::string& value) {
        if (!value.empty()) {
            client += (client.empty() ? "" : ", ") + std::string(label) + " " + value;
        }
    };
    add("OS user", session.osUser);
    add("machine", session.machine);
    add("program", session.program);
    add("module", session.module);
    if (!client.empty()) {
        out << "--   " << client << "\n";
    }
}

void WriteWait(std::ostream& out, const UserSession& session)
{
    // An idle wait is a session waiting for its client: nothing to report.
    const bool waits = !session.event.empty() && session.waitClass != "Idle";
    std::string wait = waits ? "waits on " + session.event : "";
    if (session.blockingSid) {
        wait += (wait.empty() ? "" : ", ") + std::string("blocked by session ") +
                std::to_string(*session.blockingSid);
    }
    if (!wait.empty()) {
        out << "--   " << wait << "\n";
    }
}

void WriteSession(std::ostream& out, const UserSession& session)
{
    out << "-- " << session.sid << "," << session.serial << " " << session.username << ", " << session.status
        << " for " << FormatElapsed(session.lastCallSeconds) << "\n";
    WriteClient(out, session);
    WriteWait(out, session);
    if (!session.sqlId.empty()) {
        out << "--   SQL " << session.sqlId << ": " << SingleLine(session.sqlText, SqlTextLength) << "\n";
    }
    out << KillSessionStatement(session.sid, session.serial) << "\n\n";
}

} // namespace

std::vector<UserSession> ReadUserSessions(OraMetaDict::DictionarySession& session,
                                          const ReportScope::Scope& scope)
{
    const ReportScope::SqlCondition where = ReportScope::ScopeCondition(
        scope, ReportScope::DefineTarget(ReportScope::ScopeTarget::Sessions, session.GetVersion()).columns);
    OraMetaDict::DictionaryQuery query(
        session, "SELECT s.sid, s.serial#, s.username, s.status, s.osuser, s.machine, s.program, s.module, "
                 "s.event, s.wait_class, s.last_call_et, s.sql_id, "
                 "(SELECT SUBSTR(q.sql_text, 1, 400) FROM v$sqlarea q WHERE q.sql_id = s.sql_id), "
                 "s.blocking_session FROM v$session s "
                 "WHERE s.type = 'USER' AND s.sid <> SYS_CONTEXT('USERENV', 'SID') " +
                     ReportScope::ConditionClause("AND", where) +
                     "ORDER BY DECODE(s.status, 'ACTIVE', 0, 1), s.last_call_et DESC, s.sid");
    ReportScope::BindCondition(query, where);
    query.Execute();
    std::vector<UserSession> sessions;
    while (query.Fetch()) {
        UserSession row;
        row.sid = query.ToInt(0);
        row.serial = query.ToInt(1);
        row.username = query.ToString(2);
        row.status = query.ToString(3);
        row.osUser = query.ToString(4);
        row.machine = query.ToString(5);
        row.program = query.ToString(6);
        row.module = query.ToString(7);
        row.event = query.ToString(8);
        row.waitClass = query.ToString(9);
        row.lastCallSeconds = query.ToInt(10);
        row.sqlId = query.ToString(11);
        row.sqlText = query.ToString(12);
        if (!query.IsNull(13)) {
            row.blockingSid = query.ToInt(13);
        }
        sessions.push_back(row);
    }
    return sessions;
}

void WriteSessionsScript(std::ostream& out, const HealthCheck::ReportContext& context,
                         const std::vector<UserSession>& sessions)
{
    HealthCheck::WriteScriptTitle(out, "Sessions", context);
    out << "-- The user sessions of this instance, active ones first, then the longest since their last "
           "call. Your "
           "own session and the background processes are left out.\n"
        << "-- Nothing below has run. Each KILL SESSION is a comment: remove the dashes of the one to run. "
           "Killing "
           "a session rolls back its open transaction.\n\n";
    if (sessions.empty()) {
        out << "-- No other user session is connected to this instance.\n";
        return;
    }
    const auto active = std::count_if(sessions.begin(), sessions.end(),
                                      [](const UserSession& session) { return session.status == "ACTIVE"; });
    out << "-- " << Counted(sessions.size(), "user session") << ", " << active << " active.\n\n";
    for (const UserSession& session : sessions) {
        WriteSession(out, session);
    }
}

} // namespace SessionTools
