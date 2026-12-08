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

#include <filesystem>
#include <string>
#include <vector>

namespace Diagram {

// Read the dictionary on the open connection in the background, then write the diagram report under
// Reports\<database> in the settings folder and open it with its preview. The schema diagram draws the
// schema given (the current schema when none is given), cut to its most linked tables; the table diagram
// draws the tables given and their neighbours. A target rewrites that report in place.
void SubmitSchemaDiagramTask(const std::string& owner);
void SubmitTableDiagramTask(const std::string& owner, const std::vector<std::string>& tables,
                            const std::filesystem::path& target = std::filesystem::path());

} // namespace Diagram
