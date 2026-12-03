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

#include "MetaDictionary/MetaSettings.h"

#include <cstdlib>
#include <string>
#include <string_view>

namespace OraMetaDict {

namespace {

void ToText(bool value, std::string& text)
{
    text = value ? "1" : "0";
}

void ToText(int value, std::string& text)
{
    text = std::to_string(value);
}

void ToText(const std::string& value, std::string& text)
{
    text = value;
}

// Read as atoi did in the original property binder: a missing value reads as 0, a text that does not start
// with a number as 0.
long ParseNumber(const char* text)
{
    return text == nullptr ? 0L : std::strtol(text, nullptr, 10);
}

void FromText(const char* text, bool& value)
{
    value = ParseNumber(text) != 0;
}

void FromText(const char* text, int& value)
{
    value = static_cast<int>(ParseNumber(text));
}

void FromText(const char* text, std::string& value)
{
    value = text == nullptr ? std::string() : std::string(text);
}

// A preference held by a member of type V.
template <class V> class MemberAware final : public WriteSettingAware {
public:
    MemberAware(std::string_view name, V WriteSettings::* member) : m_name(name), m_member(member) {}

    [[nodiscard]] std::string getName() const override { return std::string(m_name); }

    // The default is the initializer of the member: it is written in one place.
    void initialize(WriteSettings& settings) const override
    {
        settings.*m_member = WriteSettings().*m_member;
    }

    void getAsString(const WriteSettings& settings, std::string& text) const override
    {
        ToText(settings.*m_member, text);
    }

    void setAsString(WriteSettings& settings, const char* text) const override
    {
        FromText(text, settings.*m_member);
    }

private:
    std::string_view m_name;
    V WriteSettings::* m_member;
};

} // namespace

WriteSettings::AwareCollection& WriteSettings::GetAwareCollection()
{
    static const MemberAware<bool> comments{"Comments", &WriteSettings::m_Comments};
    static const MemberAware<bool> grants{"Grants", &WriteSettings::m_Grants};
    static const MemberAware<bool> lowerNames{"LowerNames", &WriteSettings::m_LowerNames};
    static const MemberAware<bool> shemaName{"ShemaName", &WriteSettings::m_ShemaName};
    static const MemberAware<bool> sqlPlus{"SQLPlusCompatibility", &WriteSettings::m_SQLPlusCompatibility};
    static const MemberAware<bool> prompts{"GeneratePrompts", &WriteSettings::m_GeneratePrompts};
    static const MemberAware<bool> afterColumn{"CommentsAfterColumn", &WriteSettings::m_CommentsAfterColumn};
    static const MemberAware<int> commentsPos{"CommentsPos", &WriteSettings::m_CommentsPos};
    static const MemberAware<bool> constraints{"Constraints", &WriteSettings::m_Constraints};
    static const MemberAware<bool> indexes{"Indexes", &WriteSettings::m_Indexes};
    static const MemberAware<bool> noStorage{"NoStorageForConstraint",
                                             &WriteSettings::m_NoStorageForConstraint};
    static const MemberAware<int> storage{"StorageClause", &WriteSettings::m_StorageClause};
    static const MemberAware<bool> tablespace{"AlwaysPutTablespace", &WriteSettings::m_AlwaysPutTablespace};
    static const MemberAware<bool> definition{"TableDefinition", &WriteSettings::m_TableDefinition};
    static const MemberAware<bool> triggers{"Triggers", &WriteSettings::m_Triggers};
    static const MemberAware<bool> sequenceStart{"SequnceWithStart", &WriteSettings::m_SequnceWithStart};
    static const MemberAware<bool> viewTriggers{"ViewWithTriggers", &WriteSettings::m_ViewWithTriggers};
    static const MemberAware<bool> viewForce{"ViewWithForce", &WriteSettings::m_ViewWithForce};
    static const MemberAware<std::string> endOfShort{"EndOfShortStatement",
                                                     &WriteSettings::m_EndOfShortStatement};
    static const MemberAware<bool> substituted{"StorageSubstitutedClause",
                                               &WriteSettings::m_StorageSubstitutedClause};
    static const MemberAware<bool> lengthSemantics{"AlwaysWriteColumnLengthSematics",
                                                   &WriteSettings::m_AlwaysWriteColumnLengthSematics};
    static AwareCollection awares{
        &comments,    &grants,        &lowerNames,   &shemaName, &sqlPlus,    &prompts,     &afterColumn,
        &commentsPos, &constraints,   &indexes,      &noStorage, &storage,    &tablespace,  &definition,
        &triggers,    &sequenceStart, &viewTriggers, &viewForce, &endOfShort, &substituted, &lengthSemantics};
    return awares;
}

} // namespace OraMetaDict
