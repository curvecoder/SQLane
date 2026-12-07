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

#pragma once

#include "HealthCheck/Finding.h"
#include "HealthCheck/Thresholds.h"
#include "MetaDictionary/DictionarySession.h"

#include <memory>
#include <string>
#include <vector>

namespace HealthCheck {

// One administration check: it reads the database through the session and reports findings and measures.
// The session is the one the dictionary loaders use, so a check is tested with scripted rows, without a base.
class Check {
public:
    virtual ~Check() = default;
    Check(const Check&) = delete;
    Check& operator=(const Check&) = delete;
    Check(Check&&) = delete;
    Check& operator=(Check&&) = delete;

    [[nodiscard]] virtual std::string Id() const = 0;
    [[nodiscard]] virtual std::string Title() const = 0;
    [[nodiscard]] virtual Section GetSection() const = 0;
    // Adds the findings and measures of the check to `result`. A server error propagates: RunChecks decides
    // what it means for the report.
    virtual void Run(OraMetaDict::DictionarySession& session, const Thresholds& thresholds,
                     CheckResult& result) const = 0;

protected:
    Check() = default;
};

// ORA-01013, the user's cancel: it stops the whole report rather than marking one check as not run.
inline constexpr int UserCancelErrorCode = 1013;

// Runs the checks in order, one result each. A check the account may not run (ORA-00942 on a DBA view,
// ORA-01031) or that fails on the server is reported as not run, with the reason, and the next one runs: one
// missing grant must not cost the whole report. The user's cancel and any error that does not come from the
// server propagate.
[[nodiscard]] std::vector<CheckResult> RunChecks(OraMetaDict::DictionarySession& session,
                                                 const std::vector<std::unique_ptr<Check>>& checks,
                                                 const Thresholds& thresholds);

} // namespace HealthCheck
