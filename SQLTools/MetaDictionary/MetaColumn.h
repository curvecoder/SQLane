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

#include <cstdint>
#include <string>

namespace OraMetaDict {

/// Whether the length of a character column counts bytes or characters (NLS_LENGTH_SEMANTICS).
enum class CharLengthSemantics : std::uint8_t { Byte, Char };

/// A column of a table, a cluster or an object type. Precision and scale are -1 when the database gives
/// none.
class Column {
public:
    Column() = default;
    Column(const Column&) = delete;
    Column& operator=(const Column&) = delete;
    Column(Column&&) = delete;
    Column& operator=(Column&&) = delete;
    ~Column() = default;

    /// The data type as a DDL statement writes it: VARCHAR2(30 CHAR), NUMBER(10,2), INTEGER, DATE...
    void GetSpecString(std::string& spec, const WriteSettings& settings) const;

    std::string m_strColumnName;
    std::string m_strDataType;
    int m_nDataPrecision{0};
    int m_nDataScale{0};
    int m_nDataLength{0};
    bool m_bNullable{false};
    CharLengthSemantics m_charLengthSemantics{CharLengthSemantics::Byte};
    /// The semantics of the session that created the column: the DDL names the other one only.
    CharLengthSemantics m_defCharLengthSemantics{CharLengthSemantics::Byte};
};

/// A column of a table: default value, comment, virtual and identity columns.
class TabColumn : public Column {
public:
    std::string m_strDataDefault;
    std::string m_strComments;
    bool m_bVirtual{false};
    bool m_bIdentity{false};
    std::string m_strSequenceName;
    std::string m_strIndentityGenerationType;
};

} // namespace OraMetaDict
