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

// The user sessions of the instance and the script that lists them, added on 2026-12-08 (roadmap item 3).

#pragma once

#include "HealthCheck/HealthReportWriter.h"
#include "MetaDictionary/DictionarySession.h"
#include "ReportScope/ReportScope.h"

#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace SessionTools {

struct UserSession {
    int sid = 0;
    int serial = 0;
    std::string username;
    std::string status;
    std::string osUser;
    std::string machine;
    std::string program;
    std::string module;
    std::string event;
    std::string waitClass;
    // Since the session became active when it is, since its last call ended otherwise.
    int lastCallSeconds = 0;
    std::string sqlId;
    std::string sqlText;
    std::optional<int> blockingSid;
};

// The user sessions of this instance but the caller's own, active ones first, then the longest since their
// last call. A server error on a dynamic view propagates.
[[nodiscard]] std::vector<UserSession> ReadUserSessions(OraMetaDict::DictionarySession& session,
                                                        const ReportScope::Scope& scope = {});

// One commented block per session, with its wait, its SQL and the statement that kills it, as a comment too.
void WriteSessionsScript(std::ostream& out, const HealthCheck::ReportContext& context,
                         const std::vector<UserSession>& sessions);

} // namespace SessionTools
