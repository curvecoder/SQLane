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

// What the dictionary loaders need from a database session, added on 2026-12-06. The loaders used to hold an
// OCI8::Connect and OCI8::BuffCursor directly, which tied them to oci.h and MFC: they could neither build
// under GCC nor run without a database. OciDictionarySession answers these calls with the Oracle Call
// Interface in the application; the tests answer them with rows of their own.

#pragma once

#include "OCI8/ServerVersion.h"

#include <exception>
#include <memory>
#include <optional>
#include <string>

namespace OraMetaDict {

/// One query on the data dictionary. The rows come through a fetch buffer: a string column longer than the
/// buffer is cut, which IsGood() reports, so that a loader can read the long value again with a larger buffer
/// (view text, constraint conditions, PL/SQL lines).
class DictionaryCursor {
public:
    virtual ~DictionaryCursor() = default;
    DictionaryCursor(const DictionaryCursor&) = delete;
    DictionaryCursor& operator=(const DictionaryCursor&) = delete;
    DictionaryCursor(DictionaryCursor&&) = delete;
    DictionaryCursor& operator=(DictionaryCursor&&) = delete;

    virtual void Prepare(const std::string& sql) = 0;
    virtual void Bind(const std::string& name, const std::string& value) = 0;
    virtual void Bind(const std::string& name, int value) = 0;
    virtual void Execute() = 0;
    /// Moves to the next row; false once the rows are exhausted.
    virtual bool Fetch() = 0;

    [[nodiscard]] virtual bool IsNull(int col) const = 0;
    [[nodiscard]] virtual bool IsNumberField(int col) const = 0;
    /// False when the value of the column was cut by the fetch buffer.
    [[nodiscard]] virtual bool IsGood(int col) const = 0;
    /// False when a column of the current row was cut by the fetch buffer.
    [[nodiscard]] virtual bool IsRecordGood() const = 0;
    [[nodiscard]] virtual std::string ToString(int col, const std::string& nullValue) const = 0;
    [[nodiscard]] virtual int ToInt(int col, int nullValue) const = 0;

protected:
    DictionaryCursor() = default;
};

/// The size of the fetch buffer of a cursor: rows fetched in one round trip, and the longest string a column
/// can hold before it is cut.
struct CursorBuffer {
    int prefetch;
    int stringLimit;
};

/// An open database session the loaders query.
class DictionarySession {
public:
    virtual ~DictionarySession() = default;
    DictionarySession(const DictionarySession&) = delete;
    DictionarySession& operator=(const DictionarySession&) = delete;
    DictionarySession(DictionarySession&&) = delete;
    DictionarySession& operator=(DictionarySession&&) = delete;

    /// The release of the server, which decides the dictionary views and columns a loader may query.
    [[nodiscard]] virtual OCI8::EServerVersion GetVersion() const = 0;
    [[nodiscard]] virtual bool IsOpen() const = 0;
    /// NLS_LENGTH_SEMANTICS of the session, "BYTE" or "CHAR": the unit of a column length that does not state
    /// one.
    [[nodiscard]] virtual std::string GetNlsLengthSemantics() const = 0;
    /// A value kept for the life of the session, so that a probe of the dictionary runs once per connection.
    virtual void SetSessionCookie(const std::string& key, const std::string& value) = 0;
    /// False when no value was kept under the key.
    virtual bool GetSessionCookie(const std::string& key, std::string& value) const = 0;
    /// The Oracle error number (ORA-nnnnn) when the error was raised by the server, so that a loader can tell
    /// a missing privilege (ORA-00942) from any other failure and let the others propagate unchanged.
    [[nodiscard]] virtual std::optional<int> ServerErrorCode(const std::exception& error) const = 0;
    /// A new cursor, never null.
    [[nodiscard]] virtual std::unique_ptr<DictionaryCursor> OpenCursor(CursorBuffer buffer) = 0;

protected:
    DictionarySession() = default;
};

/// The cursor a loader holds. It keeps the calls of OCI8::BuffCursor, the class the loaders were written
/// against, including its defaults: 100 rows per fetch, strings cut at 4000 bytes, an empty string and 0 for
/// NULL.
class DictionaryQuery {
public:
    static constexpr int DefaultPrefetch = 100;
    static constexpr int DefaultStringLimit = 4000;

    explicit DictionaryQuery(DictionarySession& session, int prefetch = DefaultPrefetch,
                             int stringLimit = DefaultStringLimit);
    DictionaryQuery(DictionarySession& session, const std::string& sql, int prefetch = DefaultPrefetch,
                    int stringLimit = DefaultStringLimit);

    [[nodiscard]] DictionarySession& Session() const { return *m_session; }

    void Prepare(const std::string& sql) { m_cursor->Prepare(sql); }
    void Bind(const std::string& name, const std::string& value) { m_cursor->Bind(name, value); }
    /// Throws std::invalid_argument for a null value, as BuffCursor refused one.
    void Bind(const std::string& name, const char* value);
    void Bind(const std::string& name, int value) { m_cursor->Bind(name, value); }
    void Execute() { m_cursor->Execute(); }
    bool Fetch() { return m_cursor->Fetch(); }

    [[nodiscard]] bool IsNull(int col) const { return m_cursor->IsNull(col); }
    [[nodiscard]] bool IsNumberField(int col) const { return m_cursor->IsNumberField(col); }
    [[nodiscard]] bool IsGood(int col) const { return m_cursor->IsGood(col); }
    [[nodiscard]] bool IsRecordGood() const { return m_cursor->IsRecordGood(); }

    [[nodiscard]] std::string ToString(int col) const { return m_cursor->ToString(col, std::string()); }
    [[nodiscard]] std::string ToString(int col, const std::string& nullValue) const
    {
        return m_cursor->ToString(col, nullValue);
    }
    void GetString(int col, std::string& value) const { value = ToString(col); }
    [[nodiscard]] int ToInt(int col) const { return m_cursor->ToInt(col, 0); }
    [[nodiscard]] int ToInt(int col, int nullValue) const { return m_cursor->ToInt(col, nullValue); }

private:
    DictionarySession* m_session;
    std::unique_ptr<DictionaryCursor> m_cursor;
};

} // namespace OraMetaDict
