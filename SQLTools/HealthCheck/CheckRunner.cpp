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

#include "HealthCheck/CheckRunner.h"

#include "HealthCheck/Finding.h"
#include "HealthCheck/Thresholds.h"
#include "MetaDictionary/DictionarySession.h"

#include <cstddef>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace HealthCheck {

namespace {

// ORA-00942 (a DBA view the account cannot see) and ORA-01031: what the account lacks, not a fault.
bool IsPrivilegeError(int code)
{
    constexpr int TableOrViewDoesNotExist = 942;
    constexpr int InsufficientPrivileges = 1031;
    return code == TableOrViewDoesNotExist || code == InsufficientPrivileges;
}

// ORA-nnnnn, as Oracle writes it.
std::string OracleErrorText(int code)
{
    constexpr std::size_t Digits = 5;
    std::string number = std::to_string(code);
    if (number.size() < Digits) {
        number.insert(0, Digits - number.size(), '0');
    }
    return "ORA-" + number;
}

} // namespace

std::vector<CheckResult> RunChecks(OraMetaDict::DictionarySession& session,
                                   const std::vector<std::unique_ptr<Check>>& checks,
                                   const Thresholds& thresholds)
{
    std::vector<CheckResult> results;
    results.reserve(checks.size());
    for (const std::unique_ptr<Check>& check : checks) {
        CheckResult result;
        result.id = check->Id();
        result.title = check->Title();
        result.section = check->GetSection();
        try {
            check->Run(session, thresholds, result);
        }
        // Only the server's refusals are tolerated: the check is listed as not run, with the reason, and the
        // report goes on with the next one. The user's cancel and the errors that are not the server's (a
        // defect of a check) propagate unchanged.
        catch (const std::exception& error) {
            const std::optional<int> code = session.ServerErrorCode(error);
            if (!code || *code == UserCancelErrorCode) {
                throw;
            }
            result.findings.clear();
            result.measures.clear();
            result.status = CheckStatus::NotRun;
            result.notRunReason = IsPrivilegeError(*code)
                                      ? "missing privilege (" + OracleErrorText(*code) + ")"
                                      : "failed with " + OracleErrorText(*code);
        }
        results.push_back(std::move(result));
    }
    return results;
}

} // namespace HealthCheck
