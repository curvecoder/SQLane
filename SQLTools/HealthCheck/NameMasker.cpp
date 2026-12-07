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

#include "HealthCheck/NameMasker.h"

#include <map>
#include <string>

namespace HealthCheck {

namespace {

std::string Mask(std::map<std::string, std::string>& masks, const char* prefix, const std::string& name)
{
    if (name.empty()) {
        return name;
    }
    const auto found = masks.find(name);
    if (found != masks.end()) {
        return found->second;
    }
    std::string mask = std::string(prefix) + std::to_string(masks.size() + 1);
    masks.emplace(name, mask);
    return mask;
}

} // namespace

std::string NameMasker::MaskUser(const std::string& name)
{
    return m_enabled ? Mask(m_users, "USER_", name) : name;
}

std::string NameMasker::MaskDatabase(const std::string& name)
{
    return m_enabled ? Mask(m_databases, "DATABASE_", name) : name;
}

} // namespace HealthCheck
