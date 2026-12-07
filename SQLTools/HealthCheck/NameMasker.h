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

#include <map>
#include <string>

namespace HealthCheck {

// Replaces the names that identify a site (users and schemas, databases) when a report is anonymised. The
// same name always gets the same replacement within one report, numbered in the order of first appearance, so
// the findings about one schema still read together. Disabled, it returns every name unchanged.
class NameMasker {
public:
    explicit NameMasker(bool enabled) : m_enabled(enabled) {}

    [[nodiscard]] bool IsEnabled() const { return m_enabled; }
    // USER_1, USER_2...: Oracle users and schemas share one namespace.
    [[nodiscard]] std::string MaskUser(const std::string& name);
    // DATABASE_1...: database and container names.
    [[nodiscard]] std::string MaskDatabase(const std::string& name);

private:
    bool m_enabled;
    std::map<std::string, std::string> m_users;
    std::map<std::string, std::string> m_databases;
};

} // namespace HealthCheck
