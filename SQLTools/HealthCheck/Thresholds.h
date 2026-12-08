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

#include <string>

namespace HealthCheck {

// The limits the checks compare their measures with. They are written in the report, so that a reader knows
// what "no finding" was measured against. Tools > Settings > Administration sets them (roadmap item 3).
struct Thresholds {
    // Share of the maximum size of a tablespace (autoextend included) in use.
    int tablespaceWarningPercent = 85;
    int tablespaceCriticalPercent = 95;
    // Days left before an account password expires.
    int passwordExpiryWarningDays = 14;
};

// What makes the thresholds unusable, for the settings page to refuse them; empty when they can be used.
inline std::string ThresholdsProblem(const Thresholds& thresholds)
{
    const int warning = thresholds.tablespaceWarningPercent;
    const int critical = thresholds.tablespaceCriticalPercent;
    const int days = thresholds.passwordExpiryWarningDays;
    if (warning < 1 || warning > 99) {
        return "The warning level of a tablespace must be between 1% and 99%, not " +
               std::to_string(warning) + "%.";
    }
    if (critical < 2 || critical > 100) {
        return "The critical level of a tablespace must be between 2% and 100%, not " +
               std::to_string(critical) + "%.";
    }
    if (critical <= warning) {
        return "The critical level of a tablespace (" + std::to_string(critical) +
               "%) must be above its warning level (" + std::to_string(warning) + "%).";
    }
    if (days < 1 || days > 365) {
        return "The warning before a password expires must be between 1 and 365 days, not " +
               std::to_string(days) + ".";
    }
    return {};
}

// The thresholds of a settings file edited by hand are checked like those of the settings page: unusable ones
// give way to the defaults as a whole, since a warning level alone cannot be judged without its critical
// level.
inline Thresholds UsableThresholds(const Thresholds& thresholds)
{
    return ThresholdsProblem(thresholds).empty() ? thresholds : Thresholds();
}

} // namespace HealthCheck
