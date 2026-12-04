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

#include <string>

namespace OraMetaDict {

class Dictionary;
class TextOutput;

/// A trigger on a table or a view, whose description names both and is rewritten with the names as the
/// settings qualify them, or a trigger on a schema or the database, whose description is written as it is.
class Trigger : public DbObject {
public:
    explicit Trigger(Dictionary& dictionary) : DbObject(dictionary) {}

    [[nodiscard]] bool IsCode() const override { return true; }
    [[nodiscard]] const char* GetDefExt() const override { return "trg"; }
    [[nodiscard]] const char* GetTypeStr() const override { return "TRIGGER"; }
    /// Writes the CREATE OR REPLACE TRIGGER statement and returns the number of lines before the body.
    /// Throws std::runtime_error when the description of a table or view trigger names no trigger or no
    /// table.
    int Write(TextOutput& out, const WriteSettings& settings) const override;

    std::string m_strTableOwner;
    std::string m_strTableName;
    /// What follows CREATE TRIGGER in the source: name, timing, event, table and FOR EACH ROW.
    std::string m_strDescription;
    std::string m_strWhenClause;
    std::string m_strRefNames;
    std::string m_strTriggerBody;
    std::string m_strStatus;
    /// "CALL" for a trigger whose body is a procedure call, "PL/SQL" otherwise.
    std::string m_strActionType;
    /// "TABLE", "VIEW", "SCHEMA" or "DATABASE".
    std::string m_strBaseObjectType;
};

} // namespace OraMetaDict
