// A dictionary session without a database, for the tests of the loaders: it answers each query with the rows
// scripted for a fragment of its SQL, and records the SQL and the bind values of every query it executes.
#pragma once

#include "MetaDictionary/DictionarySession.h"

#include <algorithm>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

/// A value of a row; std::nullopt is NULL.
using FakeValue = std::optional<std::string>;
using FakeRow = std::vector<FakeValue>;

/// The values bound to a query, by name. A vector rather than a std::map: moving a map allocates under MSVC,
/// and the queries are moved into the list the session keeps.
class FakeBinds {
public:
    void Set(const std::string& name, std::string value)
    {
        for (auto& bound : m_values) {
            if (bound.first == name) {
                bound.second = std::move(value);
                return;
            }
        }
        m_values.emplace_back(name, std::move(value));
    }

    /// Throws std::out_of_range for a name never bound, as std::map::at.
    [[nodiscard]] const std::string& at(const std::string& name) const
    {
        for (const auto& bound : m_values) {
            if (bound.first == name) {
                return bound.second;
            }
        }
        throw std::out_of_range("no value bound to " + name);
    }

    /// 1 when a value is bound to the name, 0 otherwise, as std::map::count.
    [[nodiscard]] std::size_t count(const std::string& name) const
    {
        return static_cast<std::size_t>(std::count_if(
            m_values.begin(), m_values.end(), [&name](const auto& bound) { return bound.first == name; }));
    }

private:
    std::vector<std::pair<std::string, std::string>> m_values;
};

/// A query the session executed.
struct FakeQuery {
    std::string sql;
    FakeBinds binds;
};

/// The error a scripted query raises, with the ORA- number the server would give.
class FakeServerError : public std::runtime_error {
public:
    explicit FakeServerError(int code) : std::runtime_error("ORA-" + std::to_string(code)), m_code(code) {}
    [[nodiscard]] int Code() const { return m_code; }

private:
    int m_code;
};

class FakeDictionarySession final : public OraMetaDict::DictionarySession {
public:
    explicit FakeDictionarySession(OCI8::EServerVersion version) : m_version(version) {}

    /// The rows of the first query whose SQL contains the fragment; a query no script matches has no rows.
    void AddRows(std::string sqlFragment, std::vector<FakeRow> rows)
    {
        m_scripts.push_back({std::move(sqlFragment), std::move(rows), std::nullopt});
    }

    /// The query whose SQL contains the fragment raises the server error at Execute.
    void FailOn(std::string sqlFragment, int code)
    {
        m_scripts.push_back({std::move(sqlFragment), {}, code});
    }

    void Close() { m_open = false; }

    /// Every value is then a number field, as a NUMBER column fetched by OCI.
    void TreatValuesAsNumbers() { m_numbers = true; }
    void SetNlsLengthSemantics(std::string value) { m_nlsLengthSemantics = std::move(value); }

    [[nodiscard]] const std::vector<FakeQuery>& Queries() const { return m_queries; }

    [[nodiscard]] OCI8::EServerVersion GetVersion() const override { return m_version; }
    [[nodiscard]] bool IsOpen() const override { return m_open; }
    [[nodiscard]] std::string GetNlsLengthSemantics() const override { return m_nlsLengthSemantics; }
    void SetSessionCookie(const std::string& key, const std::string& value) override
    {
        m_cookies[key] = value;
    }
    bool GetSessionCookie(const std::string& key, std::string& value) const override
    {
        const auto found = m_cookies.find(key);
        if (found == m_cookies.end()) {
            return false;
        }
        value = found->second;
        return true;
    }
    [[nodiscard]] std::optional<int> ServerErrorCode(const std::exception& error) const override
    {
        if (const auto* serverError = dynamic_cast<const FakeServerError*>(&error)) {
            return serverError->Code();
        }
        return std::nullopt;
    }
    [[nodiscard]] std::unique_ptr<OraMetaDict::DictionaryCursor>
    OpenCursor(OraMetaDict::CursorBuffer buffer) override
    {
        return std::make_unique<Cursor>(*this, buffer);
    }

private:
    struct Script {
        std::string sqlFragment;
        std::vector<FakeRow> rows;
        std::optional<int> errorCode;
    };

    class Cursor final : public OraMetaDict::DictionaryCursor {
    public:
        Cursor(FakeDictionarySession& session, OraMetaDict::CursorBuffer buffer)
            : m_session(&session), m_stringLimit(static_cast<std::size_t>(buffer.stringLimit))
        {
        }

        void Prepare(const std::string& sql) override
        {
            m_query = FakeQuery{sql, {}};
            m_rows.clear();
            m_next = 0;
        }
        void Bind(const std::string& name, const std::string& value) override
        {
            m_query.binds.Set(name, value);
        }
        void Bind(const std::string& name, int value) override
        {
            m_query.binds.Set(name, std::to_string(value));
        }
        void Execute() override
        {
            m_session->m_queries.push_back(m_query);
            const Script* script = m_session->FindScript(m_query.sql);
            if (script != nullptr && script->errorCode) {
                throw FakeServerError(*script->errorCode);
            }
            m_rows = script != nullptr ? script->rows : std::vector<FakeRow>{};
            m_next = 0;
        }
        bool Fetch() override
        {
            if (m_next >= m_rows.size()) {
                return false;
            }
            m_current = m_rows.at(m_next);
            ++m_next;
            return true;
        }

        [[nodiscard]] bool IsNull(int col) const override { return !Value(col).has_value(); }
        [[nodiscard]] bool IsNumberField(int /*col*/) const override { return m_session->m_numbers; }
        [[nodiscard]] bool IsGood(int col) const override
        {
            const FakeValue& value = Value(col);
            return !value || value->size() <= m_stringLimit;
        }
        [[nodiscard]] bool IsRecordGood() const override
        {
            for (std::size_t col = 0; col < m_current.size(); ++col) {
                if (!IsGood(static_cast<int>(col))) {
                    return false;
                }
            }
            return true;
        }
        [[nodiscard]] std::string ToString(int col, const std::string& nullValue) const override
        {
            const FakeValue& value = Value(col);
            return value ? value->substr(0, m_stringLimit) : nullValue;
        }
        [[nodiscard]] int ToInt(int col, int nullValue) const override
        {
            return IntOr(Value(col), nullValue);
        }

    private:
        [[nodiscard]] static int IntOr(const FakeValue& value, int nullValue)
        {
            return value ? std::stoi(*value) : nullValue;
        }
        [[nodiscard]] const FakeValue& Value(int col) const
        {
            return m_current.at(static_cast<std::size_t>(col));
        }

        FakeDictionarySession* m_session;
        std::size_t m_stringLimit;
        FakeQuery m_query;
        std::vector<FakeRow> m_rows;
        std::size_t m_next{0};
        FakeRow m_current;
    };

    [[nodiscard]] const Script* FindScript(const std::string& sql) const
    {
        for (const Script& script : m_scripts) {
            if (sql.find(script.sqlFragment) != std::string::npos) {
                return &script;
            }
        }
        return nullptr;
    }

    OCI8::EServerVersion m_version;
    bool m_open{true};
    bool m_numbers{false};
    std::string m_nlsLengthSemantics{"BYTE"};
    std::map<std::string, std::string> m_cookies;
    std::vector<Script> m_scripts;
    std::vector<FakeQuery> m_queries;
};
