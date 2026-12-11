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

#include "UserTools/UserScript.h"

#include "HealthCheck/HealthReportWriter.h"
#include "HealthCheck/ScriptTitleWriter.h"
#include "HealthCheck/UserSchemaFilter.h"
#include "MetaDictionary/DictionarySession.h"
#include "OCI8/ServerVersion.h"
#include "ReportScope/ReportScope.h"
#include "ReportScope/ScopePreview.h"
#include "ReportScope/ScopeTarget.h"
#include "Text/ByteSizeFormatter.h"
#include "Text/PasswordClauseMasker.h"
#include "Text/SqlNameQuoter.h"

#include <algorithm>
#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

namespace UserTools {

namespace {

constexpr std::uint64_t Megabyte = 1024ULL * 1024ULL;

// The quota proposed where an account has none: enough to start, raised as needed.
constexpr const char* NewQuota = "100M";

UserAuthentication Authentication(const std::string& type)
{
    if (type == "EXTERNAL") {
        return UserAuthentication::External;
    }
    if (type == "GLOBAL") {
        return UserAuthentication::Global;
    }
    return type == "NONE" ? UserAuthentication::None : UserAuthentication::Password;
}

// The quotas, roles and privileges are read for every account and kept for those read here.
void ReadAccounts(OraMetaDict::DictionarySession& session, const ReportScope::Scope& scope, UserSetup& setup)
{
    // AUTHENTICATION_TYPE came with 11g; before it, every account of a user had a password.
    const OCI8::EServerVersion version = session.GetVersion();
    const std::string authentication =
        version >= OCI8::esvServer11X ? "u.authentication_type" : "'PASSWORD' u.authentication_type";
    const ReportScope::SqlCondition where = ReportScope::ScopeCondition(
        scope, ReportScope::DefineTarget(ReportScope::ScopeTarget::Accounts, version).columns);
    OraMetaDict::DictionaryQuery query(
        session,
        "SELECT u.username, u.account_status, u.default_tablespace, u.temporary_tablespace, u.profile, " +
            authentication + " FROM dba_users u WHERE " +
            HealthCheck::UserSchemaCondition(version, "u.username") +
            ReportScope::ConditionClause("AND", where) + "ORDER BY 1");
    ReportScope::BindCondition(query, where);
    query.Execute();
    while (query.Fetch()) {
        UserAccount account;
        account.name = query.ToString(0);
        account.status = query.ToString(1);
        account.defaultTablespace = query.ToString(2);
        account.temporaryTablespace = query.ToString(3);
        account.profile = query.ToString(4);
        account.authentication = Authentication(query.ToString(5));
        setup.users.push_back(account);
    }
}

UserAccount* FindAccount(UserSetup& setup, const std::string& name)
{
    const auto found = std::find_if(setup.users.begin(), setup.users.end(),
                                    [&name](const UserAccount& account) { return account.name == name; });
    return found == setup.users.end() ? nullptr : &*found;
}

void ReadQuotas(OraMetaDict::DictionarySession& session, UserSetup& setup)
{
    // MAX_BYTES is -1 for an unlimited quota; the size is read in megabytes, as text.
    OraMetaDict::DictionaryQuery query(session,
                                       "SELECT q.username, q.tablespace_name, CASE WHEN q.max_bytes = -1 "
                                       "THEN '-1' ELSE TO_CHAR(CEIL(q.max_bytes / 1048576)) END "
                                       "FROM dba_ts_quotas q ORDER BY 1, 2");
    query.Execute();
    while (query.Fetch()) {
        UserAccount* account = FindAccount(setup, query.ToString(0));
        if (account == nullptr) {
            continue;
        }
        const std::string megabytes = query.ToString(2, "0");
        UserQuota quota;
        quota.tablespace = query.ToString(1);
        quota.unlimited = megabytes == "-1";
        quota.megabytes = quota.unlimited ? 0 : std::stoull(megabytes);
        account->quotas.push_back(quota);
    }
}

void ReadRoles(OraMetaDict::DictionarySession& session, UserSetup& setup)
{
    OraMetaDict::DictionaryQuery query(session, "SELECT r.grantee, r.granted_role, r.admin_option, "
                                                "r.default_role FROM dba_role_privs r ORDER BY 1, 2");
    query.Execute();
    while (query.Fetch()) {
        UserAccount* account = FindAccount(setup, query.ToString(0));
        if (account != nullptr) {
            account->roles.push_back(
                UserGrant{query.ToString(1), query.ToString(2) == "YES", query.ToString(3) == "YES"});
        }
    }
}

void ReadPrivileges(OraMetaDict::DictionarySession& session, UserSetup& setup)
{
    OraMetaDict::DictionaryQuery query(
        session, "SELECT p.grantee, p.privilege, p.admin_option FROM dba_sys_privs p ORDER BY 1, 2");
    query.Execute();
    while (query.Fetch()) {
        UserAccount* account = FindAccount(setup, query.ToString(0));
        if (account != nullptr) {
            account->privileges.push_back(UserGrant{query.ToString(1), query.ToString(2) == "YES", true});
        }
    }
}

void ReadDefaults(OraMetaDict::DictionarySession& session, UserSetup& setup)
{
    OraMetaDict::DictionaryQuery query(
        session,
        "SELECT p.property_name, p.property_value FROM database_properties p WHERE p.property_name IN "
        "('DEFAULT_PERMANENT_TABLESPACE', 'DEFAULT_TEMP_TABLESPACE')");
    query.Execute();
    while (query.Fetch()) {
        if (query.ToString(0) == "DEFAULT_PERMANENT_TABLESPACE") {
            setup.defaultTablespace = query.ToString(1);
        } else {
            setup.temporaryTablespace = query.ToString(1);
        }
    }
}

const char* AuthenticationText(UserAuthentication authentication)
{
    switch (authentication) {
    case UserAuthentication::External:
        return "authenticated by the operating system";
    case UserAuthentication::Global:
        return "authenticated by a directory service";
    case UserAuthentication::None:
        return "no authentication (schema only)";
    case UserAuthentication::Password:
        break;
    }
    return "password";
}

std::string QuotaText(const UserQuota& quota)
{
    return quota.tablespace + " " +
           (quota.unlimited ? "unlimited" : Text::FormatByteSize(quota.megabytes * Megabyte));
}

std::string GrantText(const UserGrant& grant)
{
    if (grant.adminOption && !grant.defaultRole) {
        return grant.name + " (admin option, not default)";
    }
    if (grant.adminOption) {
        return grant.name + " (admin option)";
    }
    return grant.defaultRole ? grant.name : grant.name + " (not default)";
}

template <typename Item, typename Format>
std::string List(const std::vector<Item>& items, Format format, const char* none)
{
    if (items.empty()) {
        return none;
    }
    std::string text;
    for (const Item& item : items) {
        text += (text.empty() ? "" : ", ") + format(item);
    }
    return text;
}

bool IsLocked(const std::string& status)
{
    return status.find("LOCKED") != std::string::npos;
}

std::string QuotedPassword()
{
    return std::string("\"") + Text::PasswordMarker + "\"";
}

void WriteDescription(std::ostream& out, const UserAccount& account)
{
    out << "\n-- " << account.name << ": " << account.status << ", "
        << AuthenticationText(account.authentication) << ", profile " << account.profile << "\n"
        << "--   default tablespace " << account.defaultTablespace << ", temporary "
        << account.temporaryTablespace << "\n"
        << "--   quotas: " << List(account.quotas, QuotaText, "no quota") << "\n"
        << "--   roles: " << List(account.roles, GrantText, "none") << "\n"
        << "--   system privileges: " << List(account.privileges, GrantText, "none") << "\n";
}

void WriteAccount(std::ostream& out, const UserAccount& account)
{
    WriteDescription(out, account);
    const std::string alter = "-- ALTER USER " + Text::QuoteSqlName(account.name) + " ";
    if (account.authentication == UserAuthentication::Password) {
        out << alter << "IDENTIFIED BY " << QuotedPassword() << ";\n" << alter << "PASSWORD EXPIRE;\n";
    }
    out << alter << (IsLocked(account.status) ? "ACCOUNT UNLOCK;\n" : "ACCOUNT LOCK;\n");
    out << alter << "DEFAULT TABLESPACE " << Text::QuoteSqlName(account.defaultTablespace)
        << " TEMPORARY TABLESPACE " << Text::QuoteSqlName(account.temporaryTablespace) << ";\n";
    for (const UserQuota& quota : account.quotas) {
        out << alter << "QUOTA " << (quota.unlimited ? "UNLIMITED" : std::to_string(quota.megabytes) + "M")
            << " ON " << Text::QuoteSqlName(quota.tablespace) << ";\n";
    }
    if (account.quotas.empty()) {
        out << alter << "QUOTA " << NewQuota << " ON " << Text::QuoteSqlName(account.defaultTablespace)
            << ";\n";
    }
    out << alter << "PROFILE " << Text::QuoteSqlName(account.profile) << ";\n";
    const std::string from = " FROM " + Text::QuoteSqlName(account.name) + ";\n";
    for (const UserGrant& role : account.roles) {
        out << "-- REVOKE " << Text::QuoteSqlName(role.name) << from;
    }
    for (const UserGrant& privilege : account.privileges) {
        out << "-- REVOKE " << privilege.name << from;
    }
}

std::string OrPlaceholder(const std::string& name, const char* placeholder)
{
    return name.empty() ? placeholder : name;
}

void WriteCreation(std::ostream& out, const UserSetup& setup)
{
    const std::string data = Text::QuoteSqlName(OrPlaceholder(setup.defaultTablespace, "USERS"));
    const std::string temp = Text::QuoteSqlName(OrPlaceholder(setup.temporaryTablespace, "TEMP"));
    out << "\n-- New user: rename it, replace " << Text::PasswordMarker
        << " and choose its tablespaces and grants.\n"
        << "-- CREATE USER \"NEW_USER\" IDENTIFIED BY " << QuotedPassword() << " DEFAULT TABLESPACE " << data
        << " TEMPORARY TABLESPACE " << temp << " QUOTA " << NewQuota << " ON " << data
        << " PASSWORD EXPIRE;\n"
        << "-- GRANT CREATE SESSION TO \"NEW_USER\";\n"
        << "-- GRANT CREATE TABLE, CREATE VIEW, CREATE SEQUENCE, CREATE PROCEDURE TO \"NEW_USER\";\n";
}

void WriteHeader(std::ostream& out, const HealthCheck::ReportContext& context)
{
    HealthCheck::WriteScriptTitle(out, "User accounts", context);
    out << "-- Every statement below is a comment: edit it, then uncomment it. Nothing has run.\n"
        << "-- Replace " << Text::PasswordMarker
        << " with the password before running a statement. SQLane keeps no password: the SQL history shows "
        << Text::PasswordMarker << " in place of the password a statement sets.\n"
        << "-- The accounts Oracle maintains are left out.\n";
    if (!context.container.empty()) {
        out << "-- Container " << context.container << ": the statements act on its accounts only.\n";
    }
}

} // namespace

UserSetup ReadUserSetup(OraMetaDict::DictionarySession& session, const ReportScope::Scope& scope)
{
    UserSetup setup;
    ReadAccounts(session, scope, setup);
    ReadQuotas(session, setup);
    ReadRoles(session, setup);
    ReadPrivileges(session, setup);
    ReadDefaults(session, setup);
    return setup;
}

void WriteUserScript(std::ostream& out, const HealthCheck::ReportContext& context, const UserSetup& setup)
{
    WriteHeader(out, context);
    if (setup.users.empty()) {
        out << "\n-- No user account is visible to this account.\n";
    }
    for (const UserAccount& account : setup.users) {
        WriteAccount(out, account);
    }
    WriteCreation(out, setup);
}

} // namespace UserTools
