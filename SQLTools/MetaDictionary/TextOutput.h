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

#pragma once

#include <cstddef>
#include <cstdio>
#include <list>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace OraMetaDict {

/// The text stream the DDL of the schema objects is written to: indentation, quoting of the database names
/// (a name that is not a plain upper-case identifier, or that is an SQL keyword, is written in double quotes)
/// and an optional count of the lines written.
class TextOutput {
public:
    explicit TextOutput(bool lowerDBName);
    TextOutput(const TextOutput&) = delete;
    TextOutput& operator=(const TextOutput&) = delete;
    TextOutput(TextOutput&&) = delete;
    TextOutput& operator=(TextOutput&&) = delete;
    virtual ~TextOutput() = default;

    /// Takes the indentation and the case of the names of another stream, to write a part of its text apart.
    void SetLike(const TextOutput& other);

    void SetLowerDBName(bool lower) { m_lowerDBName = lower; }
    [[nodiscard]] int GetLineCounter() const { return m_lineCounter; }
    /// Starts or stops counting the lines written, from zero either way.
    void EnableLineCounter(bool enable);

    [[nodiscard]] virtual int GetPosition() const = 0;

    /// Both return the previous indentation.
    int SetIndent(int indent);
    int MoveIndent(int offset);

    void PutIndent();
    void NewLine();
    void Put(const std::string& text);
    void Put(const char* text);
    void Put(const char* text, int length);

    void PutLine(const std::string& text);
    void PutLine(const char* text);
    void PutLine(const char* text, int length);
    void PutOwnerAndName(const char* owner, const char* name, bool putOwner);
    void PutOwnerAndName(const std::string& owner, const std::string& name, bool putOwner);
    void WriteColumns(const std::vector<std::string>& columns, int indent, bool safeWriteDBName = true);
    void WriteColumns(const std::list<std::string>& columns, int indent, bool safeWriteDBName = true);
    /// A column is quoted when needed unless its rank, not its key, is mapped to false in safeWriteDBName.
    void WriteColumns(const std::map<int, std::string>& columns, int indent,
                      const std::map<int, bool>& safeWriteDBName = std::map<int, bool>());
    void SafeWriteDBName(const char* name);
    void SafeWriteDBName(const std::string& name);
    void WriteSQLString(const std::string& text);

private:
    virtual void write(std::string_view text) = 0;

    template <class Columns> void writeColumnList(const Columns& columns, int indent, bool safeWriteDBName);
    void putCounted(std::string_view text);

    int m_lineCounter = 0;
    bool m_lowerDBName;
    bool m_enableLineCounter = false;
    std::string m_indent;
};

/// TextOutput on a C stream, which it does not own; a failed write throws std::runtime_error.
class TextOutputInFILE : public TextOutput {
public:
    TextOutputInFILE(std::FILE* file, bool lowerDBName);

    [[nodiscard]] int GetPosition() const override;

private:
    void write(std::string_view text) override;

    std::FILE* m_file;
};

/// TextOutput in memory: the text written so far, readable as a null-terminated string.
class TextOutputInMEM : public TextOutput {
public:
    TextOutputInMEM();
    explicit TextOutputInMEM(bool lowerDBName, int size = defaultSize);

    void Erase() { m_text.clear(); }
    void operator+=(const TextOutputInMEM& other) { m_text += other.m_text; }
    /// Removes the trailing characters found in charset.
    void TrimRight(const char* charset);

    [[nodiscard]] int GetLength() const { return static_cast<int>(m_text.size()); }
    [[nodiscard]] const char* GetData() const { return m_text.c_str(); }
    [[nodiscard]] int CountLines() const;

    [[nodiscard]] int GetPosition() const override { return GetLength(); }

private:
    static constexpr int defaultSize = 16 * 1024;

    void write(std::string_view text) override { m_text.append(text); }

    std::string m_text;
};

/// The length of name as SafeWriteDBName writes it, quotes included: the alignment of what follows a name
/// counts them.
[[nodiscard]] std::size_t WrittenDBNameLength(const std::string& name);

inline void TextOutput::PutOwnerAndName(const std::string& owner, const std::string& name, bool putOwner)
{
    PutOwnerAndName(owner.c_str(), name.c_str(), putOwner);
}

inline void TextOutput::SafeWriteDBName(const std::string& name)
{
    SafeWriteDBName(name.c_str());
}

} // namespace OraMetaDict
