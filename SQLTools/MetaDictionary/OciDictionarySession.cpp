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

#include "stdafx.h"
#include "MetaDictionary/OciDictionarySession.h"
#include "OCI8/BCursor.h"
#include "Threading/CancelRequest.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

namespace OraMetaDict {

namespace {

// OCIBreak only stops the statement running when the user cancels: a report between two statements, or reading
// rows already fetched, stops here. The error is the server's own cancel, which the reports let through.
void ThrowIfCancelRequested()
{
    if (Threading::IsCancelRequested())
        throw OCI8::UserCancel(1013, "ORA-01013: user requested cancel of current operation");
}

class OciDictionaryCursor final : public DictionaryCursor {
public:
    OciDictionaryCursor(OCI8::Connect& connect, CursorBuffer buffer)
        : m_cursor(connect, buffer.prefetch, buffer.stringLimit)
    {
    }

    void Prepare(const std::string& sql) override { m_cursor.Prepare(sql.c_str()); }
    void Bind(const std::string& name, const std::string& value) override
    {
        m_cursor.Bind(name.c_str(), value.c_str(), static_cast<int>(value.size()));
    }
    void Bind(const std::string& name, int value) override { m_cursor.Bind(name.c_str(), value); }
    void Execute() override
    {
        ThrowIfCancelRequested();
        m_cursor.Execute();
    }
    bool Fetch() override
    {
        ThrowIfCancelRequested();
        return m_cursor.Fetch();
    }

    [[nodiscard]] bool IsNull(int col) const override { return m_cursor.IsNull(col); }
    [[nodiscard]] bool IsNumberField(int col) const override { return m_cursor.IsNumberField(col); }
    [[nodiscard]] bool IsGood(int col) const override { return m_cursor.IsGood(col); }
    [[nodiscard]] bool IsRecordGood() const override { return m_cursor.IsRecordGood(); }
    [[nodiscard]] std::string ToString(int col, const std::string& nullValue) const override
    {
        return m_cursor.ToString(col, nullValue);
    }
    [[nodiscard]] int ToInt(int col, int nullValue) const override { return m_cursor.ToInt(col, nullValue); }

private:
    OCI8::BuffCursor m_cursor;
};

} // namespace

OCI8::EServerVersion OciDictionarySession::GetVersion() const
{
    return m_connect.GetVersion();
}

bool OciDictionarySession::IsOpen() const
{
    return m_connect.IsOpen();
}

std::string OciDictionarySession::GetNlsLengthSemantics() const
{
    return m_connect.GetNlsLengthSemantics();
}

void OciDictionarySession::SetSessionCookie(const std::string& key, const std::string& value)
{
    m_connect.SetSessionCookie(key, value);
}

bool OciDictionarySession::GetSessionCookie(const std::string& key, std::string& value) const
{
    return m_connect.GetSessionCookie(key, value);
}

std::optional<int> OciDictionarySession::ServerErrorCode(const std::exception& error) const
{
    if (const auto* oracleError = dynamic_cast<const OCI8::Exception*>(&error)) {
        return static_cast<int>(*oracleError);
    }
    return std::nullopt;
}

std::unique_ptr<DictionaryCursor> OciDictionarySession::OpenCursor(CursorBuffer buffer)
{
    return std::make_unique<OciDictionaryCursor>(m_connect, buffer);
}

} // namespace OraMetaDict
