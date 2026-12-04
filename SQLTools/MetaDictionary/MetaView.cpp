/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2015,2017 Aleksey Kochetov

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

// 17.09.02 bug fix: better SQLPlus compatibility
// 09.11.2003 bug fix, quote character in comments for table/view DDL

#include "MetaDictionary/MetaView.h"

#include "MetaDictionary/DdlText.h"
#include "MetaDictionary/MetaConstraint.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaTrigger.h"
#include "MetaDictionary/TextOutput.h"

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <vector>

namespace OraMetaDict {

namespace {

constexpr int columnIndent = 2;
// What separates the longest column name from the remarks, when the settings put them closer.
constexpr std::size_t remarkGap = 2;

void WriteConstraints(const View& view, TextOutput& out, const WriteSettings& settings, char type)
{
    std::vector<const Constraint*> constraints;
    for (const std::string& name : view.m_setConstraints) {
        const Constraint& constraint = view.GetDictionary().LookupConstraint(view.Owner(), name);
        if (constraint.m_strType[0] == type && !constraint.IsNotNullCheck()) {
            constraints.push_back(&constraint);
        }
    }
    std::stable_sort(
        constraints.begin(), constraints.end(),
        [](const Constraint* left, const Constraint* right) { return isWrittenBefore(*left, *right); });
    for (const Constraint* constraint : constraints) {
        constraint->Write(out, settings);
    }
}

void WriteTriggers(const View& view, TextOutput& out, const WriteSettings& settings)
{
    for (const std::string& key : view.m_setTriggers) {
        view.GetDictionary().LookupTrigger(key).Write(out, settings);
    }
}

// Writes the lines up to the opening of the column list; returns their number.
int WriteHeader(const View& view, TextOutput& out, const WriteSettings& settings)
{
    int lines = 0;
    if (settings.m_GeneratePrompts) {
        out.PutIndent();
        out.Put("PROMPT CREATE OR REPLACE VIEW ");
        out.PutOwnerAndName(view.Owner(), view.Name(), settings.m_ShemaName);
        out.NewLine();
        ++lines;
    }
    if (!settings.m_ViewWithTriggers && !view.m_setTriggers.empty()) {
        out.PutLine("PROMPT This view has instead triggers");
        ++lines;
    }
    out.PutIndent();
    out.Put("CREATE OR REPLACE");
    if (settings.m_ViewWithForce) {
        out.Put(" FORCE");
    }
    lines += write_header_break(out, settings.m_SQLPlusCompatibility);
    out.Put("VIEW ");
    out.PutOwnerAndName(view.Owner(), view.Name(), settings.m_ShemaName);
    out.Put(" (");
    if (settings.m_CommentsAfterColumn && !view.m_strComments.empty()) {
        out.Put(" ");
        write_remark(out, view.m_strComments);
    }
    out.NewLine();
    return lines + 1;
}

// Where the remarks start, from the start of a column name: after the longest name as written, quotes
// included, and its comma, or at the position the settings ask for if it is farther.
std::size_t RemarkColumn(const View& view, const WriteSettings& settings)
{
    std::size_t longest = 0;
    for (const auto& [rank, name] : view.m_Columns) {
        longest = std::max(longest, WrittenDBNameLength(name));
    }
    return std::max(longest + remarkGap, static_cast<std::size_t>(std::max(settings.m_CommentsPos, 0)));
}

// Writes the column list, a column a line, with its comment after it if the settings ask for it; returns
// the number of lines.
int WriteColumns(const View& view, TextOutput& out, const WriteSettings& settings)
{
    const std::size_t remarkColumn = RemarkColumn(view, settings);
    const auto count = static_cast<int>(view.m_Columns.size());
    out.MoveIndent(columnIndent);
    int rank = 0;
    for (const auto& [key, name] : view.m_Columns) {
        out.PutIndent();
        const int start = out.GetPosition();
        out.SafeWriteDBName(name);
        if (rank < count - 1) {
            out.Put(",");
        }
        const auto comment = view.m_mapColComments.find(rank);
        if (settings.m_CommentsAfterColumn && comment != view.m_mapColComments.end()) {
            const auto written = static_cast<std::size_t>(out.GetPosition() - start);
            out.Put(std::string(remarkColumn > written ? remarkColumn - written : 0, ' '));
            write_remark(out, comment->second);
        }
        out.NewLine();
        ++rank;
    }
    out.MoveIndent(-columnIndent);
    return count;
}

} // namespace

void View::WriteComments(TextOutput& out, const WriteSettings& settings) const
{
    if (!m_strComments.empty()) {
        out.PutIndent();
        out.Put("COMMENT ON TABLE ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
        out.Put(" IS ");
        out.WriteSQLString(m_strComments);
        out.Put(settings.m_EndOfShortStatement);
        out.NewLine();
        out.NewLine();
    }

    int rank = 0;
    for (const auto& [key, name] : m_Columns) {
        const auto comment = m_mapColComments.find(rank++);
        if (comment == m_mapColComments.end()) {
            continue;
        }
        out.PutIndent();
        out.Put("COMMENT ON COLUMN ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
        out.Put(".");
        out.SafeWriteDBName(name);
        out.Put(" IS ");
        out.WriteSQLString(comment->second);
        out.Put(settings.m_EndOfShortStatement);
        out.NewLine();
    }
    if (!m_mapColComments.empty()) {
        out.NewLine();
    }
}

int View::Write(TextOutput& out, const WriteSettings& settings) const
{
    int lines = WriteHeader(*this, out, settings);
    lines += WriteColumns(*this, out, settings);
    out.PutLine(") AS");
    ++lines;

    // The query text ends with WITH CHECK OPTION or WITH READ ONLY but not with the name of that
    // constraint, which follows on the same line as Oracle writes it. A name Oracle generated is left to
    // Oracle, which generates a new one.
    if (!m_strViewConstraint.empty() &&
        !GetDictionary().LookupConstraint(Owner(), m_strViewConstraint).IsGenerated()) {
        write_open_text_block(out, m_strText, settings.m_SQLPlusCompatibility,
                              settings.m_SQLPlusCompatibility);
        out.Put(" CONSTRAINT ");
        out.SafeWriteDBName(m_strViewConstraint);
        out.NewLine();
    } else {
        write_text_block(out, m_strText, settings.m_SQLPlusCompatibility, settings.m_SQLPlusCompatibility);
    }
    out.PutLine("/");
    out.NewLine();

    if (settings.m_Constraints) {
        for (const char type : {'C', 'P', 'U', 'R'}) {
            WriteConstraints(*this, out, settings, type);
        }
    }
    if (settings.m_ViewWithTriggers) {
        WriteTriggers(*this, out, settings);
    }
    if (settings.m_Comments) {
        WriteComments(out, settings);
    }
    return lines;
}

} // namespace OraMetaDict
