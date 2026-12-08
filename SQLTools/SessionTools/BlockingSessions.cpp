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

#include "SessionTools/BlockingSessions.h"

#include "HealthCheck/HealthReportWriter.h"
#include "HealthCheck/ScriptTitleWriter.h"
#include "MetaDictionary/DictionarySession.h"
#include "OCI8/ServerVersion.h"
#include "SessionTools/SessionFormatter.h"

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <ostream>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace SessionTools {

namespace {

constexpr std::size_t SqlTextLength = 200;

std::string Counted(std::size_t count, const std::string& noun)
{
    return std::to_string(count) + " " + noun + (count == 1 ? "" : "s");
}

// Who waits for whom, built once from the rows: the tree is drawn from the sessions that wait for no listed
// session, and what is left unvisited afterwards can only be sessions waiting for each other.
class BlockingTree {
public:
    explicit BlockingTree(const std::vector<BlockingSession>& sessions)
    {
        for (const BlockingSession& session : sessions) {
            m_bySid[session.sid] = &session;
        }
        for (const BlockingSession& session : sessions) {
            if (const std::optional<int> blocker = ListedBlocker(session)) {
                m_waiters[*blocker].push_back(&session);
            } else {
                m_roots.push_back(&session);
            }
        }
    }

    void Write(std::ostream& out, const std::vector<BlockingSession>& sessions)
    {
        for (const BlockingSession* root : m_roots) {
            WriteRoot(out, *root);
        }
        // Every member of a cycle is marked while it is collected, so that none is drawn again under another.
        std::vector<const BlockingSession*> cycle;
        for (const BlockingSession& session : sessions) {
            if (m_visited.insert(session.sid).second) {
                cycle.push_back(&session);
            }
        }
        if (cycle.empty()) {
            return;
        }
        out << "-- Sessions waiting for each other (a deadlock, which Oracle breaks within seconds):\n";
        for (const BlockingSession* session : cycle) {
            WriteWaiterLine(out, *session, 1);
        }
    }

private:
    // The session it waits for when that one is among the rows, none otherwise.
    [[nodiscard]] std::optional<int> ListedBlocker(const BlockingSession& session) const
    {
        if (session.blockingSid && m_bySid.count(*session.blockingSid) != 0) {
            return session.blockingSid;
        }
        return std::nullopt;
    }

    void WriteRoot(std::ostream& out, const BlockingSession& root)
    {
        if (root.blockingSid) {
            WriteWaiterLine(out, root, 0);
        } else {
            m_visited.insert(root.sid);
            out << "-- " << root.sid << "," << root.serial << " " << root.username << ", " << root.status
                << " for " << FormatElapsed(root.lastCallSeconds) << "\n";
            if (!root.sqlText.empty()) {
                out << "--   SQL: " << SingleLine(root.sqlText, SqlTextLength) << "\n";
            }
        }
        WriteWaitersOf(out, root);
        if (!root.blockingSid && m_waiters.count(root.sid) != 0) {
            out << KillSessionStatement(root.sid, root.serial) << "\n";
        }
        out << "\n";
    }

    void WriteWaiterLine(std::ostream& out, const BlockingSession& session, std::size_t depth)
    {
        m_visited.insert(session.sid);
        out << "-- " << std::string(2 * depth, ' ') << session.sid << "," << session.serial << " "
            << session.username << " waits " << FormatElapsed(session.waitSeconds) << " on " << session.event;
        if (!session.waitObject.empty()) {
            out << ", object " << session.waitObject;
        }
        if (session.blockingSid && !ListedBlocker(session)) {
            out << " (blocker " << *session.blockingSid << " not read: another instance, or gone)";
        }
        out << "\n";
    }

    // Depth first with an explicit stack: a chain of waiters is as long as the sessions make it.
    void WriteWaitersOf(std::ostream& out, const BlockingSession& blocker)
    {
        std::vector<std::pair<const BlockingSession*, std::size_t>> pending;
        PushWaiters(pending, blocker, 1);
        while (!pending.empty()) {
            const auto [waiter, depth] = pending.back();
            pending.pop_back();
            if (m_visited.count(waiter->sid) != 0) {
                continue;
            }
            WriteWaiterLine(out, *waiter, depth);
            PushWaiters(pending, *waiter, depth + 1);
        }
    }

    // In reverse, so that the stack gives the waiters back in the order of the rows.
    void PushWaiters(std::vector<std::pair<const BlockingSession*, std::size_t>>& pending,
                     const BlockingSession& blocker, std::size_t depth) const
    {
        const auto waiters = m_waiters.find(blocker.sid);
        if (waiters == m_waiters.end()) {
            return;
        }
        for (auto waiter = waiters->second.rbegin(); waiter != waiters->second.rend(); ++waiter) {
            pending.emplace_back(*waiter, depth);
        }
    }

    std::map<int, const BlockingSession*> m_bySid;
    std::map<int, std::vector<const BlockingSession*>> m_waiters;
    std::vector<const BlockingSession*> m_roots;
    std::set<int> m_visited;
};

} // namespace

std::vector<BlockingSession> ReadBlockingSessions(OraMetaDict::DictionarySession& session)
{
    // WAIT_TIME_MICRO came with 11g; SECONDS_IN_WAIT, deprecated since, is what 10g has.
    const std::string waitSeconds = session.GetVersion() >= OCI8::esvServer11X
                                        ? "TRUNC(s.wait_time_micro / 1000000)"
                                        : "s.seconds_in_wait";
    OraMetaDict::DictionaryQuery query(
        session, "SELECT s.sid, s.serial#, s.username, s.status, s.last_call_et, s.event, " + waitSeconds +
                     ", s.blocking_session, "
                     "(SELECT o.owner || '.' || o.object_name FROM dba_objects o WHERE o.object_id = "
                     "s.row_wait_obj#), "
                     "(SELECT SUBSTR(q.sql_text, 1, 400) FROM v$sqlarea q WHERE q.sql_id = NVL(s.sql_id, "
                     "s.prev_sql_id)) "
                     "FROM v$session s WHERE s.blocking_session IS NOT NULL OR s.sid IN "
                     "(SELECT w.blocking_session FROM v$session w WHERE w.blocking_session IS NOT NULL) "
                     "ORDER BY s.sid");
    query.Execute();
    std::vector<BlockingSession> sessions;
    while (query.Fetch()) {
        BlockingSession row;
        row.sid = query.ToInt(0);
        row.serial = query.ToInt(1);
        row.username = query.ToString(2);
        row.status = query.ToString(3);
        row.lastCallSeconds = query.ToInt(4);
        row.event = query.ToString(5);
        row.waitSeconds = query.ToInt(6);
        if (!query.IsNull(7)) {
            row.blockingSid = query.ToInt(7);
        }
        row.waitObject = query.ToString(8);
        row.sqlText = query.ToString(9);
        sessions.push_back(row);
    }
    return sessions;
}

void WriteBlockingScript(std::ostream& out, const HealthCheck::ReportContext& context,
                         const std::vector<BlockingSession>& sessions)
{
    HealthCheck::WriteScriptTitle(out, "Blocking sessions", context);
    out << "-- Who blocks whom on this instance: each blocker, then the sessions waiting for it, indented.\n"
        << "-- Nothing below has run. Each KILL SESSION is a comment: remove the dashes of the one to run. "
           "Killing "
           "the blocker at the top of a chain frees the sessions under it and rolls back its open "
           "transaction.\n\n";
    if (sessions.empty()) {
        out << "-- No session waits for another.\n";
        return;
    }
    const auto waiting = std::count_if(sessions.begin(), sessions.end(), [](const BlockingSession& session) {
        return session.blockingSid.has_value();
    });
    const auto blocking = static_cast<std::size_t>(sessions.size()) - static_cast<std::size_t>(waiting);
    out << "-- " << Counted(blocking, "blocking session") << ", "
        << Counted(static_cast<std::size_t>(waiting), "waiting session") << ".\n\n";
    BlockingTree(sessions).Write(out, sessions);
}

} // namespace SessionTools
