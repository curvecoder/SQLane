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

#include "MetaDictionary/DictionarySession.h"

#include <stdexcept>
#include <string>

namespace OraMetaDict {

DictionaryQuery::DictionaryQuery(DictionarySession& session, int prefetch, int stringLimit)
    : m_session(&session), m_cursor(session.OpenCursor(CursorBuffer{prefetch, stringLimit}))
{
    if (!m_cursor) {
        throw std::logic_error("DictionarySession::OpenCursor returned no cursor.");
    }
}

DictionaryQuery::DictionaryQuery(DictionarySession& session, const std::string& sql, int prefetch,
                                 int stringLimit)
    : DictionaryQuery(session, prefetch, stringLimit)
{
    m_cursor->Prepare(sql);
}

void DictionaryQuery::Bind(const std::string& name, const char* value)
{
    if (value == nullptr) {
        throw std::invalid_argument("DictionaryQuery::Bind: no value for " + name + ".");
    }
    m_cursor->Bind(name, std::string(value));
}

} // namespace OraMetaDict
