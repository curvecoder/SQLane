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
#include <set>
#include <string>

namespace OraMetaDict {

class Dictionary;
class TextOutput;

/// A view: its column list, its query and the constraints, instead-of triggers and comments declared on it.
class View : public DbObject {
public:
    explicit View(Dictionary& dictionary) : DbObject(dictionary) {}

    /// Writes the COMMENT ON statements of the view and its columns.
    void WriteComments(TextOutput& out, const WriteSettings& settings) const;

    [[nodiscard]] bool IsCode() const override { return true; }
    [[nodiscard]] bool IsGrantable() const override { return true; }
    [[nodiscard]] const char* GetTypeStr() const override { return "VIEW"; }
    /// Writes the CREATE OR REPLACE VIEW statement, then what the settings ask for: constraints, triggers and
    /// comments. Returns the number of lines before the query.
    int Write(TextOutput& out, const WriteSettings& settings) const override;

    std::string m_strText;
    std::string m_strComments;

    /// The column names, by rank from 0.
    std::map<int, std::string> m_Columns;
    /// Keys of the triggers, as "OWNER.NAME".
    std::set<std::string> m_setTriggers;
    /// The column comments, by rank of the column.
    std::map<int, std::string> m_mapColComments;

    /// The name of the WITH CHECK OPTION or WITH READ ONLY constraint, empty if the view has none.
    std::string m_strViewConstraint;
    /// Keys of the constraints, by name within the owner of the view.
    std::set<std::string> m_setConstraints;
};

} // namespace OraMetaDict
