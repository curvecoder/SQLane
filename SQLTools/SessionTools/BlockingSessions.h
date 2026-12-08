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

// The sessions that wait for another and those they wait for, and the script that draws who blocks whom,
// added on 2026-12-08 (roadmap item 3).

#pragma once

#include "HealthCheck/HealthReportWriter.h"
#include "MetaDictionary/DictionarySession.h"

#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace SessionTools {

struct BlockingSession {
    int sid = 0;
    int serial = 0;
    std::string username;
    std::string status;
    int lastCallSeconds = 0;
    std::string event;
    // The time spent in the current wait.
    int waitSeconds = 0;
    std::optional<int> blockingSid;
    // OWNER.NAME of the object whose row the session waits for, empty when none.
    std::string waitObject;
    // The current SQL, or the previous one of an idle session: what a blocker last ran.
    std::string sqlText;
};

// The sessions that wait for another and the sessions they wait for, by SID. A server error on a dynamic view
// propagates.
[[nodiscard]] std::vector<BlockingSession> ReadBlockingSessions(OraMetaDict::DictionarySession& session);

// Each blocker, then the sessions waiting for it indented under it, then the statement that kills the
// blocker, as a comment.
void WriteBlockingScript(std::ostream& out, const HealthCheck::ReportContext& context,
                         const std::vector<BlockingSession>& sessions);

} // namespace SessionTools
