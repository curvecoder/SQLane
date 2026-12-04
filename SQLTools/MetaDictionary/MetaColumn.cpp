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

// 29.05.02 bug fix: using number intead of integer

#include "MetaDictionary/MetaColumn.h"

#include "MetaDictionary/MetaSettings.h"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>

namespace OraMetaDict {

namespace {

// What follows the name of a data type in parentheses.
enum class TypeSize : std::uint8_t { None, Length, PrecisionAndScale };

TypeSize SizeOf(std::string_view dataType)
{
    // The types without an entry (DATE, LOBs, TIMESTAMP(6), object types...) are written as they are.
    static const std::map<std::string_view, TypeSize> sizedTypes{
        {"CHAR", TypeSize::Length},
        {"NCHAR", TypeSize::Length},
        {"RAW", TypeSize::Length},
        {"VARCHAR2", TypeSize::Length},
        {"NVARCHAR2", TypeSize::Length},
        {"NUMBER", TypeSize::PrecisionAndScale},
        {"FLOAT", TypeSize::PrecisionAndScale},
    };
    const auto entry = sizedTypes.find(dataType);
    return entry == sizedTypes.end() ? TypeSize::None : entry->second;
}

std::string SemanticsSuffix(const Column& column, const WriteSettings& settings)
{
    // NCHAR and NVARCHAR2 always count characters: only CHAR and VARCHAR2 take a length semantics.
    const bool takesSemantics = column.m_strDataType == "VARCHAR2" || column.m_strDataType == "CHAR";
    if (!takesSemantics || (column.m_charLengthSemantics == column.m_defCharLengthSemantics &&
                            !settings.m_AlwaysWriteColumnLengthSematics)) {
        return {};
    }
    return column.m_charLengthSemantics == CharLengthSemantics::Char ? " CHAR" : " BYTE";
}

// A NUMBER with a scale and no precision is an INTEGER, as Oracle reports one.
std::string NumberSpec(const Column& column)
{
    const bool hasPrecision = column.m_nDataPrecision != -1;
    const bool hasScale = column.m_nDataScale != -1;
    if (hasPrecision && hasScale) {
        return column.m_strDataType + '(' + std::to_string(column.m_nDataPrecision) + ',' +
               std::to_string(column.m_nDataScale) + ')';
    }
    if (hasPrecision) {
        return column.m_strDataType + '(' + std::to_string(column.m_nDataPrecision) + ')';
    }
    return hasScale ? std::string("INTEGER") : column.m_strDataType;
}

} // namespace

void Column::GetSpecString(std::string& spec, const WriteSettings& settings) const
{
    switch (SizeOf(m_strDataType)) {
    case TypeSize::Length:
        spec = m_strDataType + '(' + std::to_string(m_nDataLength) + SemanticsSuffix(*this, settings) + ')';
        break;
    case TypeSize::PrecisionAndScale:
        spec = NumberSpec(*this);
        break;
    case TypeSize::None:
        spec = m_strDataType;
        break;
    }
}

} // namespace OraMetaDict
