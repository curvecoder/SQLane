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

// 2011.09.20 bug fix, swapped INITIALLY & DISABLE for FK
// 2016.08.30 bug fix, added "ON DELETE SET NULL" for FK reverse-engineering

#include "MetaDictionary/MetaConstraint.h"

#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/TextOutput.h"

#include <stdexcept>
#include <string>
#include <string_view>

namespace OraMetaDict {

namespace {

constexpr int columnIndent = 2;

char TypeOf(const Constraint& constraint)
{
    return constraint.m_strType.empty() ? '\0' : constraint.m_strType.front();
}

std::string_view TypeKeyword(char type)
{
    switch (type) {
    case 'C':
        return "CHECK";
    case 'P':
        return "PRIMARY KEY";
    case 'U':
        return "UNIQUE";
    case 'R':
        return "FOREIGN KEY";
    default:
        return {};
    }
}

void WriteConstraintName(const Constraint& constraint, TextOutput& out)
{
    if (constraint.IsGenerated()) {
        return;
    }
    out.Put("CONSTRAINT ");
    out.SafeWriteDBName(constraint.Name());
    out.Put(" ");
}

void WriteAlterTarget(const Constraint& constraint, TextOutput& out, const WriteSettings& settings)
{
    out.Put(constraint.m_bOnView ? "ALTER VIEW " : "ALTER TABLE ");
    out.PutOwnerAndName(constraint.Owner(), constraint.m_strTableName, settings.m_ShemaName);
}

void WritePrompt(const Constraint& constraint, TextOutput& out, const WriteSettings& settings)
{
    out.PutIndent();
    out.Put("PROMPT ");
    WriteAlterTarget(constraint, out, settings);
    out.Put(" ADD ");
    WriteConstraintName(constraint, out);
    out.Put(std::string(TypeKeyword(TypeOf(constraint))));
    out.NewLine();
}

const char* DeleteRuleClause(const std::string& deleteRule)
{
    if (deleteRule == "CASCADE") {
        return " ON DELETE CASCADE";
    }
    if (deleteRule == "SET NULL") {
        return " ON DELETE SET NULL";
    }
    return "";
}

void WriteReferences(const Constraint& constraint, TextOutput& out, const WriteSettings& settings)
{
    const Constraint& refKey =
        constraint.GetDictionary().LookupConstraint(constraint.m_strROwner, constraint.m_strRConstraintName);
    out.PutIndent();
    out.Put(") REFERENCES ");
    out.PutOwnerAndName(refKey.Owner(), refKey.m_strTableName,
                        settings.m_ShemaName || constraint.Owner() != refKey.Owner());
    out.Put(" (");
    out.NewLine();
    out.WriteColumns(refKey.m_Columns, columnIndent);
    out.PutIndent();
    out.Put(")");
    out.Put(DeleteRuleClause(constraint.m_strDeleteRule));
    out.NewLine();
}

// The condition of a check, or the columns of a key, and what closes them.
void WriteKeyBody(const Constraint& constraint, TextOutput& out, const WriteSettings& settings)
{
    const char type = TypeOf(constraint);
    if (type == 'C') {
        out.MoveIndent(2);
        out.PutLine(constraint.m_strSearchCondition);
        out.MoveIndent(-2);
    } else {
        out.WriteColumns(constraint.m_Columns, columnIndent);
    }

    if (type == 'R') {
        WriteReferences(constraint, out, settings);
    } else {
        out.PutLine(")");
    }
}

void WriteStates(const Constraint& constraint, TextOutput& out)
{
    if (constraint.m_bDeferrable) {
        out.PutLine(constraint.m_bDeferred ? "INITIALLY DEFERRED DEFERRABLE" : "DEFERRABLE");
    }
    if (constraint.m_bRely) {
        out.PutLine("RELY");
    }
    if (constraint.m_strStatus == "DISABLED") {
        out.PutLine("DISABLE");
    }
    if (constraint.m_bNoValidate) {
        out.PutLine("NOVALIDATE");
    }
}

// The index behind a key, or null if it was not loaded.
const Index* FindKeyIndex(const Constraint& constraint)
{
    try {
        return &constraint.GetDictionary().LookupIndex(constraint.Owner(), constraint.Name());
    } catch (const XNotFound&) {
        // The dictionary holds only the indexes that were loaded with the table: without the index, the
        // statement is written without its USING INDEX clause.
        return nullptr;
    }
}

// USING INDEX with the storage of the index behind a key, if it has some to write.
void WriteUsingIndex(const Constraint& constraint, TextOutput& out, const WriteSettings& settings)
{
    const Index* index = FindKeyIndex(constraint);
    if (index == nullptr || index->m_bTemporary) {
        return;
    }

    TextOutputInMEM params(true, 2 * 1024);
    params.SetLike(out);
    params.MoveIndent(2);
    index->WriteIndexParams(params, settings, /*skipParallel=*/true);
    params.MoveIndent(-2);

    if (params.GetLength() > 0) {
        out.PutLine("USING INDEX");
        out.Put(params.GetData(), params.GetLength());
    }
}

} // namespace

bool Constraint::IsNotNullCheck() const
{
    if (TypeOf(*this) != 'C' || m_Columns.size() != 1) {
        return false;
    }
    const std::string& column = m_Columns.begin()->second;
    return m_strSearchCondition == column + " IS NOT NULL" ||
           m_strSearchCondition == "\"" + column + "\" IS NOT NULL";
}

int Constraint::Write(TextOutput& out, const WriteSettings& settings) const
{
    if (settings.m_GeneratePrompts) {
        WritePrompt(*this, out, settings);
    }

    out.PutIndent();
    WriteAlterTarget(*this, out, settings);
    out.NewLine();

    out.MoveIndent(2);
    out.PutIndent();
    out.Put("ADD ");
    WriteConstraintName(*this, out);
    const std::string_view keyword = TypeKeyword(TypeOf(*this));
    if (!keyword.empty()) {
        out.Put(std::string(keyword) + " (");
    }
    out.NewLine();

    WriteKeyBody(*this, out, settings);
    WriteStates(*this, out);

    const char type = TypeOf(*this);
    if (!settings.m_NoStorageForConstraint && (type == 'P' || type == 'U')) {
        WriteUsingIndex(*this, out, settings);
    }

    out.MoveIndent(-2);
    out.PutLine("/");
    out.NewLine();
    return 0;
}

void Constraint::WritePrimaryKeyForIOT(TextOutput& out, const WriteSettings& /*settings*/) const
{
    if (TypeOf(*this) != 'P') {
        throw std::runtime_error("IOT error:\nit is not primary key!");
    }

    out.PutIndent();
    WriteConstraintName(*this, out);
    out.Put("PRIMARY KEY (");
    out.NewLine();
    out.WriteColumns(m_Columns, columnIndent);
    out.PutLine(")");
}

bool isWrittenBefore(const Constraint& left, const Constraint& right)
{
    if (TypeOf(left) != TypeOf(right)) {
        return TypeOf(left) < TypeOf(right);
    }
    if (!left.IsGenerated() || !right.IsGenerated()) {
        // A generated name compares as empty: the generated constraints come first.
        return (left.IsGenerated() ? std::string() : left.Name()) <
               (right.IsGenerated() ? std::string() : right.Name());
    }
    if (TypeOf(left) == 'C') {
        return left.m_strSearchCondition < right.m_strSearchCondition;
    }
    return left.m_Columns < right.m_Columns;
}

} // namespace OraMetaDict
