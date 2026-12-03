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
#include <vector>

namespace OraMetaDict {

class WriteSettings;

// One preference of WriteSettings, read and written by its name in the settings files. The method names are
// those XmlStreamerBase::readAwareness and writeAwareness call on every element of GetAwareCollection().
class WriteSettingAware {
public:
    WriteSettingAware() = default;
    WriteSettingAware(const WriteSettingAware&) = delete;
    WriteSettingAware& operator=(const WriteSettingAware&) = delete;
    WriteSettingAware(WriteSettingAware&&) = delete;
    WriteSettingAware& operator=(WriteSettingAware&&) = delete;
    virtual ~WriteSettingAware() = default;

    [[nodiscard]] virtual std::string getName() const = 0;
    // Gives the preference its default value, when the settings file does not have it.
    virtual void initialize(WriteSettings& settings) const = 0;
    virtual void getAsString(const WriteSettings& settings, std::string& text) const = 0;
    virtual void setAsString(WriteSettings& settings, const char* text) const = 0;
};

// The DDL generation preferences. The members stay public: the settings pages and the DDL writers read and
// write them directly, and the settings files stream them by name through GetAwareCollection().
class WriteSettings {
public:
    using AwareCollection = const std::vector<const WriteSettingAware*>;
    using AwareCollectionIterator = AwareCollection::const_iterator;

    // Every preference, in the order of the members below, which is the order of the attributes written to
    // the settings files.
    static AwareCollection& GetAwareCollection();

    [[nodiscard]] bool IsStorageEnabled() const { return m_StorageClause != 0; }
    [[nodiscard]] bool IsStorageAlways() const { return m_StorageClause == 2; }

    // Common settings
    bool m_Comments{true};             // table, view & column comments
    bool m_Grants{true};               // grants
    bool m_LowerNames{true};           // safe lowercase object names
    bool m_ShemaName{false};           // schema as object names prefix
    bool m_SQLPlusCompatibility{true}; // no blank line in a view, trailing blanks of a line removed
    bool m_GeneratePrompts{true};      // PROMPT before each statement
    // Table specific
    bool m_CommentsAfterColumn{false};    // column comments as end line remark
    int m_CommentsPos{48};                // end line comments position
    bool m_Constraints{true};             // constraints (table writing)
    bool m_Indexes{true};                 // indexes (table writing)
    bool m_NoStorageForConstraint{false}; // no storage for primary key & unique key
    // Table & index storage clause, the index of the radio group of the settings page: 0 disabled,
    // 1 overrides only, 2 always.
    int m_StorageClause{1};
    bool m_AlwaysPutTablespace{false}; // tablespace in the storage clause, whatever m_StorageClause
    bool m_TableDefinition{true};      // short table definition (table writing)
    bool m_Triggers{true};             // table triggers (table writing)
    // Others
    bool m_SequnceWithStart{false}; // sequence with START clause
    bool m_ViewWithTriggers{true};  // view triggers (view writing)
    bool m_ViewWithForce{false};    // use FORCE for view statement
    // Hidden
    std::string m_EndOfShortStatement{";"}; // what ends comments and grants
    bool m_StorageSubstitutedClause{false}; // SQL*Plus substitution instead of table/index storage
    bool m_AlwaysWriteColumnLengthSematics{false};
};

} // namespace OraMetaDict
