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

// What an administration check reports, added on 2026-12-07 (roadmap item 2). The same findings feed the
// health report and, later, the screen of each administration tool, so they hold data and no wording of
// either.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace HealthCheck {

enum class Severity : std::uint8_t { Critical, Warning, Information };

// The sections of the health report, in the order they are written.
enum class Section : std::uint8_t { Storage, Security, Sessions, Objects, Instance };

// Quick reads the dictionary and its statistics; full also takes exact measures (DBMS_SPACE), which are
// slower.
enum class CheckMode : std::uint8_t { Quick, Full };

// The object a finding is about. `owner` holds the schema of the object, or the user itself for a USER: it is
// the part an anonymised report masks, so neither the title nor the detail of a finding may repeat it.
struct ObjectRef {
    std::string kind;
    std::string owner;
    std::string name;
};

struct Finding {
    Severity severity = Severity::Information;
    std::string title;
    std::string detail;
    ObjectRef object;
    // A statement that would act on the finding, never run by the report. "{owner}" stands for object.owner,
    // so that an anonymised report masks it there too. Empty when there is nothing to propose.
    std::string script;
};

// A raw value a check read, written to the JSON file beside the report so that two reports compare and a
// history of them can be projected. `value` is a JSON number in its canonical form.
struct Measure {
    std::string name;
    ObjectRef object;
    std::string value;
    std::string unit;
};

enum class CheckStatus : std::uint8_t { Done, NotRun };

struct CheckResult {
    std::string id;
    std::string title;
    Section section = Section::Instance;
    CheckStatus status = CheckStatus::Done;
    // Why the check did not run (missing privilege, server error): a report without alerts must not pass for
    // a healthy database when its checks could not look.
    std::string notRunReason;
    std::vector<Finding> findings;
    std::vector<Measure> measures;
};

} // namespace HealthCheck
