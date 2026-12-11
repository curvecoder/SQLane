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

// The user accounts of a database and the script that changes them, added on 2026-12-08 (roadmap item 3,
// users). As for the tablespaces, chosen by the user: the tool asks nothing, reads the accounts and writes
// every statement as a comment, filled in from the dictionary. A password is never asked nor written: the
// marker Text::PasswordMarker stands in its place, for the user to replace.

#pragma once

#include "HealthCheck/HealthReportWriter.h"
#include "MetaDictionary/DictionarySession.h"
#include "ReportScope/ReportScope.h"

#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

namespace UserTools {

enum class UserAuthentication : std::uint8_t { Password, External, Global, None };

struct UserQuota {
    std::string tablespace;
    bool unlimited = false;
    std::uint64_t megabytes = 0;
};

// A role or a system privilege granted to the account.
struct UserGrant {
    std::string name;
    bool adminOption = false;
    // Roles only: a role that is not a default one is enabled by SET ROLE.
    bool defaultRole = true;
};

struct UserAccount {
    std::string name;
    // ACCOUNT_STATUS as the dictionary words it: OPEN, LOCKED, EXPIRED & LOCKED, EXPIRED(GRACE)...
    std::string status;
    UserAuthentication authentication = UserAuthentication::Password;
    std::string defaultTablespace;
    std::string temporaryTablespace;
    std::string profile;
    std::vector<UserQuota> quotas;
    std::vector<UserGrant> roles;
    std::vector<UserGrant> privileges;
};

struct UserSetup {
    // The accounts of the users; those Oracle maintains are left out.
    std::vector<UserAccount> users;
    // The tablespaces a new account gets when none is named.
    std::string defaultTablespace;
    std::string temporaryTablespace;
};

[[nodiscard]] UserSetup ReadUserSetup(OraMetaDict::DictionarySession& session,
                                      const ReportScope::Scope& scope = {});

void WriteUserScript(std::ostream& out, const HealthCheck::ReportContext& context, const UserSetup& setup);

} // namespace UserTools
