/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2015 Aleksey Kochetov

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

// 06.04.2003 bug fix, some oracle 9i privilege are not supported

#pragma once

#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"

#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>

namespace OraMetaDict {

class Dictionary;
class TextOutput;

/// The privileges a grantee holds on one object (object privileges only), with and without the grant
/// option, on the whole object or on some of its columns.
struct Grant {
    Grant() = default;
    Grant(const Grant&) = delete;
    Grant& operator=(const Grant&) = delete;
    Grant(Grant&&) = delete;
    Grant& operator=(Grant&&) = delete;
    ~Grant() = default;

    /// Writes the GRANT statements, and the calls of DBMS_AQADM for the queue privileges.
    void Write(TextOutput& out, const WriteSettings& settings) const;

    std::string m_strOwner;
    std::string m_strName;
    std::string m_strGrantee;

    std::set<std::string> m_privileges;
    std::set<std::string> m_privilegesWithAdminOption;

    /// Privilege -> columns.
    std::map<std::string, std::set<std::string>> m_colPrivileges;
    std::map<std::string, std::set<std::string>> m_colPrivilegesWithAdminOption;
};

/// The grants of a user or a role, either as a grantor or as a grantee. A grantor is the schema that owns
/// the objects (the GRANTOR column of ALL_TAB_PRIVS is not used); its grants are keyed by grantee and object,
/// those of a grantee by grantor and object.
class GrantContainer : public DbObject {
public:
    explicit GrantContainer(Dictionary& dictionary) : DbObject(dictionary) {}

    /// Both throw XAlreadyExists or XNotFound with the key "<grantee or grantor>.<object>".
    Grant& CreateGrant(std::string_view grantxx, std::string_view object);
    Grant& LookupGrant(std::string_view grantxx, std::string_view object);

    /// Visits the grants in the order of their keys.
    void EnumGrants(void (*pfnDo)(const Grant&, void*), void* param) const;

    /// Writes the grants in the order of their keys.
    int Write(TextOutput& out, const WriteSettings& settings) const override;

protected:
    void ForEachGrant(const std::function<void(const Grant&)>& action) const;

private:
    std::map<std::string, std::unique_ptr<Grant>, std::less<>> m_grants;
};

class Grantor : public GrantContainer {
public:
    explicit Grantor(Dictionary& dictionary) : GrantContainer(dictionary) {}
    [[nodiscard]] const char* GetTypeStr() const override { return "GRANTOR"; }

    /// Writes the grants given on the object of this schema.
    void WriteObjectGrants(std::string_view name, TextOutput& out, const WriteSettings& settings) const;
};

class Grantee : public GrantContainer {
public:
    explicit Grantee(Dictionary& dictionary) : GrantContainer(dictionary) {}
    [[nodiscard]] const char* GetTypeStr() const override { return "GRANTEE"; }
};

} // namespace OraMetaDict
