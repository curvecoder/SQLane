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

// The dictionary session of the application, added on 2026-12-06: it answers the loaders with the Oracle Call
// Interface through the connection the user opened. Errors are not translated: an OCI8::Exception, a user cancel
// included, reaches the callers of the loaders as it did when the loaders held the connection themselves.

#pragma once

#include "MetaDictionary/DictionarySession.h"

namespace OCI8 {
class Connect;
}

namespace OraMetaDict {

class OciDictionarySession final : public DictionarySession {
public:
    explicit OciDictionarySession(OCI8::Connect& connect) : m_connect(connect) {}

    [[nodiscard]] OCI8::EServerVersion GetVersion() const override;
    [[nodiscard]] bool IsOpen() const override;
    [[nodiscard]] std::string GetNlsLengthSemantics() const override;
    void SetSessionCookie(const std::string& key, const std::string& value) override;
    bool GetSessionCookie(const std::string& key, std::string& value) const override;
    [[nodiscard]] std::optional<int> ServerErrorCode(const std::exception& error) const override;
    [[nodiscard]] std::unique_ptr<DictionaryCursor> OpenCursor(CursorBuffer buffer) override;

private:
    OCI8::Connect& m_connect;
};

} // namespace OraMetaDict
