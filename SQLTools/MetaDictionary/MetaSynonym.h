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

/// A synonym, public when its owner is PUBLIC.
class Synonym : public DbObject {
public:
    explicit Synonym(Dictionary& dictionary) : DbObject(dictionary) {}

    [[nodiscard]] bool IsLight() const override { return true; }
    [[nodiscard]] const char* GetTypeStr() const override { return "SYNONYM"; }
    int Write(TextOutput& out, const WriteSettings& settings) const override;

    std::string m_strRefOwner;
    std::string m_strRefName;
    std::string m_strRefDBLink;
};

/// A database link, public when its owner is PUBLIC. The password is not readable from the dictionary of
/// recent versions: the DDL then writes 'NOT ACCESSIBLE' in its place.
class DBLink : public DbObject {
public:
    explicit DBLink(Dictionary& dictionary) : DbObject(dictionary) {}

    [[nodiscard]] bool IsLight() const override { return true; }
    [[nodiscard]] const char* GetTypeStr() const override { return "DATABASE LINK"; }
    int Write(TextOutput& out, const WriteSettings& settings) const override;

    std::string m_strUser;
    std::string m_strPassword;
    std::string m_strHost;
};

} // namespace OraMetaDict
