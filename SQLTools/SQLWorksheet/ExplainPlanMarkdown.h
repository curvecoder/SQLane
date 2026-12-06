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

#include "Text/MarkdownTableWriter.h"

#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

// "Copy as Markdown" of the explain plan: the tree as a GFM table. No MFC, so the layout is tested
// offline; ExplainPlanSource turns its plan_table records into PlanStep and calls Write.
namespace ExplainPlanMarkdown {

// One plan_table row as the grid displays it. `operation` comes without the indentation the grid
// draws with spaces, which Markdown would strip; the depth is rendered here instead.
struct PlanStep {
    long long id = 0;
    std::optional<long long> parentId; // none for the root, whose PARENT_ID is NULL
    int depth = 0;
    std::string operation;
    std::vector<std::string> details; // display text of the columns after the operation
};

// The operation preceded by two non-breaking spaces per level, the one indentation a renderer
// keeps at the start of a table cell. The text itself is escaped; a negative depth indents nothing.
[[nodiscard]] std::string IndentedOperation(int depth, std::string_view operation);

// `columns` are the grid's own: the operation first, then one per detail. "id" and "parent_id"
// are written ahead of them, so the tree can be rebuilt from the text as well as seen rendered.
void Write(std::ostream& out, const std::vector<Text::MarkdownColumn>& columns,
           const std::vector<PlanStep>& steps);

} // namespace ExplainPlanMarkdown
