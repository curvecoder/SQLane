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

// 10.11.2003 bug fix, missing public keyword for public database links
// 16.11.2003 bug fix, missing public keyword for public synonyms

#include "MetaDictionary/MetaSynonym.h"

#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/TextOutput.h"

#include <string>

namespace OraMetaDict {

namespace {

bool IsPublic(const DbObject& object)
{
    return object.Owner() == "PUBLIC";
}

// A public synonym has no owner to write.
void WriteSynonymName(const Synonym& synonym, TextOutput& out, const WriteSettings& settings)
{
    if (IsPublic(synonym)) {
        out.SafeWriteDBName(synonym.Name());
    } else {
        out.PutOwnerAndName(synonym.Owner(), synonym.Name(), settings.m_ShemaName);
    }
}

// CONNECT TO and USING on the line after the name, indented; the indentation is restored afterwards.
void WriteConnection(const DBLink& link, TextOutput& out)
{
    out.NewLine();
    out.MoveIndent(2);
    out.PutIndent();
    if (!link.m_strUser.empty()) {
        out.Put("CONNECT TO ");
        out.SafeWriteDBName(link.m_strUser);
        out.Put(" IDENTIFIED BY ");
        out.Put(link.m_strPassword.empty() ? std::string("'NOT ACCESSIBLE'") : link.m_strPassword);
        if (!link.m_strHost.empty()) {
            out.Put(" ");
        }
    }
    if (!link.m_strHost.empty()) {
        out.Put("USING '" + link.m_strHost + "'");
    }
    out.MoveIndent(-2);
}

} // namespace

int Synonym::Write(TextOutput& out, const WriteSettings& settings) const
{
    const char* statement = IsPublic(*this) ? "CREATE PUBLIC SYNONYM " : "CREATE SYNONYM ";
    if (settings.m_GeneratePrompts) {
        out.PutIndent();
        out.Put("PROMPT ");
        out.Put(statement);
        WriteSynonymName(*this, out, settings);
        out.NewLine();
    }

    out.PutIndent();
    out.Put(statement);
    WriteSynonymName(*this, out, settings);
    out.Put(" FOR ");
    out.PutOwnerAndName(m_strRefOwner, m_strRefName, settings.m_ShemaName || Owner() != m_strRefOwner);
    if (!m_strRefDBLink.empty()) {
        out.Put("@");
        out.SafeWriteDBName(m_strRefDBLink);
    }
    out.Put(settings.m_EndOfShortStatement);
    out.NewLine();
    return 0;
}

int DBLink::Write(TextOutput& out, const WriteSettings& settings) const
{
    // A link is created in the schema of the session, so neither the statement nor its prompt names an
    // owner.
    const char* statement = IsPublic(*this) ? "CREATE PUBLIC DATABASE LINK " : "CREATE DATABASE LINK ";
    if (settings.m_GeneratePrompts) {
        out.PutIndent();
        out.Put("PROMPT ");
        out.Put(statement);
        out.SafeWriteDBName(Name());
        out.NewLine();
    }

    out.PutIndent();
    out.Put(statement);
    out.SafeWriteDBName(Name());
    if (!m_strUser.empty() || !m_strHost.empty()) {
        WriteConnection(*this, out);
    }
    out.Put(settings.m_EndOfShortStatement);
    out.NewLine();
    out.NewLine();
    return 0;
}

} // namespace OraMetaDict
