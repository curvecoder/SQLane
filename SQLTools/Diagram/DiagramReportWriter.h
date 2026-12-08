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

// The Markdown report holding the database diagram as a Mermaid erDiagram block, added on 2026-12-08 (roadmap
// item 4). The Markdown preview draws the block; GitHub and most Markdown editors draw it too.

#pragma once

#include "Diagram/SchemaDiagram.h"
#include "HealthCheck/HealthReportWriter.h"

#include <ostream>
#include <string>

namespace Diagram {

// An attribute type or name as the erDiagram grammar reads it: a letter or an underscore first, then letters,
// digits and _-()[]., ; any other character becomes an underscore.
[[nodiscard]] std::string MermaidWord(const std::string& text);

// An entity name between double quotes: the quote, the percent sign, the backslash and the control
// characters, which end the name in the grammar, become underscores.
[[nodiscard]] std::string MermaidName(const std::string& text);

// The report: header, the diagram, and the tables left out of it. `subject` says what is drawn ("schema
// SCOTT", "SCOTT.EMP and its neighbours").
void WriteDiagramReport(std::ostream& out, const HealthCheck::ReportContext& context,
                        const std::string& subject, const DiagramContent& content);

} // namespace Diagram
