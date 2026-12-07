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

namespace HealthCheck {

// The limits the checks compare their measures with. They are written in the report, so that a reader knows
// what "no finding" was measured against. Fixed for now; the settings will carry them with roadmap item 3.
struct Thresholds {
    // Share of the maximum size of a tablespace (autoextend included) in use.
    int tablespaceWarningPercent = 85;
    int tablespaceCriticalPercent = 95;
    // Days left before an account password expires.
    int passwordExpiryWarningDays = 14;
};

} // namespace HealthCheck
