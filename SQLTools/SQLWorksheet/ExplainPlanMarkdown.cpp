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

// No precompiled header here, deliberately: this file is compiled both with and without one, so
// it has to stay self-contained.

#include "SQLWorksheet/ExplainPlanMarkdown.h"

#include "Text/MarkdownTableWriter.h"

#include <algorithm>
#include <iterator>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

namespace ExplainPlanMarkdown {

namespace {

// Two per level, the step the grid indents by with plain spaces.
constexpr std::string_view kIndentUnit = "&nbsp;&nbsp;";

std::vector<Text::MarkdownColumn> TableColumns(const std::vector<Text::MarkdownColumn>& columns)
{
    std::vector<Text::MarkdownColumn> all{{"id", Text::MarkdownAlignment::Right},
                                          {"parent_id", Text::MarkdownAlignment::Right}};
    all.insert(all.end(), columns.begin(), columns.end());
    return all;
}

std::vector<std::string> StepCells(const PlanStep& step)
{
    std::vector<std::string> cells{std::to_string(step.id),
                                   step.parentId ? std::to_string(*step.parentId) : std::string(),
                                   IndentedOperation(step.depth, step.operation)};
    std::transform(step.details.begin(), step.details.end(), std::back_inserter(cells),
                   [](const std::string& detail) { return Text::EscapeMarkdownCell(detail); });
    return cells;
}

} // namespace

std::string IndentedOperation(int depth, std::string_view operation)
{
    std::string cell;
    for (int level = 0; level < depth; ++level) {
        cell += kIndentUnit;
    }
    cell += Text::EscapeMarkdownCell(operation);
    return cell;
}

void Write(std::ostream& out, const std::vector<Text::MarkdownColumn>& columns,
           const std::vector<PlanStep>& steps)
{
    Text::MarkdownTableWriter writer(out, TableColumns(columns));
    writer.WriteHeader();
    for (const PlanStep& step : steps) {
        writer.WriteMarkdownRow(StepCells(step));
    }
}

} // namespace ExplainPlanMarkdown
