/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2015 Aleksey Kochetov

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

#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"

#include <map>
#include <string>

namespace OraMetaDict {

class Dictionary;
class TextOutput;

/// A check, primary key, unique or foreign key constraint of a table or a view.
class Constraint : public DbObject {
public:
    explicit Constraint(Dictionary& dictionary) : DbObject(dictionary) {}

    /// Whether the constraint is the NOT NULL check of its only column, which the column definition writes.
    [[nodiscard]] bool IsNotNullCheck() const;
    [[nodiscard]] bool IsGenerated() const override { return m_bGenerated; }

    [[nodiscard]] const char* GetTypeStr() const override { return "CONSTRAINT"; }
    /// Writes the ALTER TABLE (or VIEW) ... ADD statement, with the USING INDEX clause of a key whose index
    /// was loaded. A foreign key throws XNotFound if the key it references was not loaded.
    int Write(TextOutput& out, const WriteSettings& settings) const override;
    /// Writes the primary key clause of an index-organized table; throws std::runtime_error for another
    /// type of constraint.
    void WritePrimaryKeyForIOT(TextOutput& out, const WriteSettings& settings) const;

    std::string m_strTableName;
    /// "C" check, "P" primary key, "U" unique, "R" foreign key (CONSTRAINT_TYPE of ALL_CONSTRAINTS).
    std::string m_strType;
    std::string m_strROwner;
    std::string m_strRConstraintName;
    std::string m_strDeleteRule;
    std::string m_strStatus;
    std::string m_strSearchCondition;

    std::map<int, std::string> m_Columns;

    bool m_bDeferrable{false};
    bool m_bDeferred{false};
    bool m_bGenerated{false};
    bool m_bOnView{false};
    bool m_bRely{false};
    bool m_bNoValidate{false};
};

/// The order in which the constraints of a table or a view are written: by type, the generated ones first,
/// then by name; two generated checks by their condition, two other generated constraints by their columns.
[[nodiscard]] bool isWrittenBefore(const Constraint& left, const Constraint& right);

} // namespace OraMetaDict
