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

#include "HealthCheck/CheckRunner.h"
#include "HealthCheck/Finding.h"
#include "HealthCheck/Thresholds.h"
#include "MetaDictionary/DictionarySession.h"
#include "ReportScope/ReportScope.h"

#include <string>
#include <utility>

namespace HealthCheck {

// The unusable indexes, index partitions and subpartitions. Queries skip them by default, so the
// first sign is often a slow plan, or ORA-01502 on DML when the index is unique.
class UnusableIndexesCheck final : public Check {
public:
    explicit UnusableIndexesCheck(ReportScope::Scope scope = {}) : m_scope(std::move(scope)) {}

    [[nodiscard]] std::string Id() const override { return "unusable-indexes"; }
    [[nodiscard]] std::string Title() const override { return "Unusable indexes"; }
    [[nodiscard]] Section GetSection() const override { return Section::Objects; }
    void Run(OraMetaDict::DictionarySession& session, const Thresholds& thresholds,
             CheckResult& result) const override;

private:
    ReportScope::Scope m_scope;
};

} // namespace HealthCheck
