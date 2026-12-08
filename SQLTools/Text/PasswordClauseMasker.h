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

// Passwords out of the SQL history, added on 2026-12-08 (roadmap item 3, users): a statement that sets a
// password keeps its shape in the history, with the password replaced by a marker. It covers the clauses that
// carry one in Oracle SQL: IDENTIFIED BY (users, roles, database links), its VALUES form and REPLACE.

#pragma once

#include <string>

namespace Text {

// The marker that stands for a password, in the history and in the scripts of the users tool.
inline constexpr const char* PasswordMarker = "<password>";

// The statement with the password of each IDENTIFIED BY clause, and of the REPLACE that follows it, replaced
// by PasswordMarker. Text in string literals and quoted names is left as it is.
[[nodiscard]] std::string MaskPasswordClauses(const std::string& sql);

} // namespace Text
