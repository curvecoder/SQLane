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

// The folder, under Reports, that keeps the reports of one database. The name comes from the server, so
// everything but letters, digits and the characters Oracle allows in a database name (_ $ #) becomes an
// underscore: no name can climb out of the folder or carry a character Windows refuses in a path.
[[nodiscard]] std::string ReportFolderName(const std::string& database);

} // namespace HealthCheck
