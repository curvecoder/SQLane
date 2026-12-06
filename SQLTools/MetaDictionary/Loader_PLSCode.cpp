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

// 14.04.2003 bug fix, Oracle9i and UTF8 data truncation
// 26.10.2003 the serious bug since 1.4.1 build 37, a procedure/function/package code line can be truncated if
// its length > 128 17.06.2005 B#1119107 - SYS. & dba_ views for DDL reverse-engineering (tMk). 12.09.2011 bug
// fix, DDL reengineering fails on wrapped pl/sql procedure because all_source.text might contain multiple
// lines 2011.10.02 bug fix, DDL reengineering fails on altered Oracle OBJECTS/TYPES 2011.10.03 bug fix, DDL
// reengineering fails on source lines longer than 128 chars 2017-12-31 bug fix, Oracle client version was
// used to control RULE hint

#include "MetaDictionary/DdlText.h"
#include "MetaDictionary/DictionarySession.h"
#include "MetaDictionary/Loader.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaPlsCode.h"
#include "OCI8/ServerVersion.h"
#include "Text/Substitutor.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace OraMetaDict {

namespace {

constexpr int cn_name = 1;
constexpr int cn_line = 3;
constexpr int cn_text = 4;

constexpr const char* csz_enum_sttm = "SELECT DISTINCT "
                                      "owner,"
                                      "object_name,"
                                      "object_type "
                                      "FROM sys.all_objects "
                                      "WHERE owner = :owner "
                                      "AND object_name LIKE :name "
                                      "AND object_type = :type";

constexpr const char* csz_src_sttm = "SELECT "
                                     "owner,"
                                     "name,"
                                     "type,"
                                     "line,"
                                     "text "
                                     "FROM sys.all_source "
                                     "WHERE owner = :owner "
                                     "AND name = :name "
                                     "AND type = :type "
                                     "<LINE>"
                                     "ORDER BY line";

// On 9i, ALL_SOURCE may give a line of an altered type twice: the longest one is the current one.
constexpr const char* csz_src_sttm_type_9i =
    "SELECT "
    "owner,"
    "name,"
    "type,"
    "line,"
    "text "
    "FROM "
    "( "
    "SELECT v.*,"
    "Row_Number() OVER (PARTITION BY line ORDER BY Length(text) DESC) rn "
    "FROM sys.all_source v "
    "WHERE owner = :owner "
    "AND name = :name "
    "AND type = :type "
    "<LINE>"
    ") "
    "WHERE rn = 1 "
    "ORDER BY line";

// The lines are fetched with a small buffer; a longer line is read again alone with a large one.
constexpr int SourcePrefetch = 1000;
constexpr int SourceLineLimit = 192;
constexpr int LongLineLimit = 4 * 1024;

// The PL/SQL object whose source is read: the binds of every query on ALL_SOURCE.
struct SourceKey {
    std::string owner;
    std::string name;
    std::string type;

    [[nodiscard]] ObjectName Object() const { return {owner, name}; }
};

struct CodeType {
    std::string_view type;
    PlsCode& (*create)(Dictionary&, const ObjectName&){nullptr};
};

constexpr std::array<CodeType, 7> CodeTypes{{
    {"FUNCTION",
     [](Dictionary& dictionary, const ObjectName& object) -> PlsCode& {
         return dictionary.CreateFunction(object.owner, object.name);
     }},
    {"PROCEDURE",
     [](Dictionary& dictionary, const ObjectName& object) -> PlsCode& {
         return dictionary.CreateProcedure(object.owner, object.name);
     }},
    {"PACKAGE",
     [](Dictionary& dictionary, const ObjectName& object) -> PlsCode& {
         return dictionary.CreatePackage(object.owner, object.name);
     }},
    {"PACKAGE BODY",
     [](Dictionary& dictionary, const ObjectName& object) -> PlsCode& {
         return dictionary.CreatePackageBody(object.owner, object.name);
     }},
    {"TYPE",
     [](Dictionary& dictionary, const ObjectName& object) -> PlsCode& {
         return dictionary.CreateType(object.owner, object.name);
     }},
    {"TYPE BODY",
     [](Dictionary& dictionary, const ObjectName& object) -> PlsCode& {
         return dictionary.CreateTypeBody(object.owner, object.name);
     }},
    {"JAVA SOURCE",
     [](Dictionary& dictionary, const ObjectName& object) -> PlsCode& {
         return dictionary.CreateJavaSource(object.owner, object.name);
     }},
}};

PlsCode& CreateCode(Dictionary& dictionary, const SourceKey& key)
{
    // An index, not an iterator: the iterator of std::array is a pointer for GCC and a class for MSVC, which
    // no single declaration of it satisfies on both.
    const auto index = std::distance(
        CodeTypes.begin(), std::find_if(CodeTypes.begin(), CodeTypes.end(), [&key](const CodeType& entry) {
            return equals_ignoring_case(key.type, entry.type);
        }));
    if (index == static_cast<std::ptrdiff_t>(CodeTypes.size())) {
        throw std::runtime_error("Code loading error:\nUnknown Error!");
    }
    return CodeTypes.at(static_cast<std::size_t>(index)).create(dictionary, key.Object());
}

std::string SourceStatement(OCI8::EServerVersion version, std::string_view type, const char* lineCondition)
{
    const bool typeOn9i = version == OCI8::esvServer9X && equals_ignoring_case(type, "TYPE");
    Text::Substitutor subst;
    subst.AddPair("<LINE>", lineCondition);
    subst << (typeOn9i ? csz_src_sttm_type_9i : csz_src_sttm);
    return subst.GetResultStr();
}

void BindKey(DictionaryQuery& cur, const SourceKey& key)
{
    cur.Bind(":owner", key.owner);
    cur.Bind(":name", key.name);
    cur.Bind(":type", key.type);
}

std::string ReadLongLine(DictionarySession& session, const SourceKey& key, int line)
{
    DictionaryQuery cur(session, SourceStatement(session.GetVersion(), key.type, "AND line = :line "), 1,
                        LongLineLimit);
    BindKey(cur, key);
    cur.Bind(":line", line);
    cur.Execute();
    if (!cur.Fetch() || !cur.IsGood(cn_text)) {
        throw std::runtime_error("Code loading error:\nUnknown Error!");
    }
    return cur.ToString(cn_text);
}

// A row of ALL_SOURCE holds one line ended by \n, or several for wrapped code: the \r of a CRLF is dropped.
void AppendSourceLines(const std::string& text, std::string& code)
{
    std::istringstream lines(text);
    std::string line;
    bool firstLine = true;
    while (std::getline(lines, line)) {
        if (!firstLine) {
            code += '\n';
        }
        firstLine = false;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        code += line;
    }
    if (!text.empty() && (text.back() == '\r' || text.back() == '\n')) {
        code += '\n';
    }
}

void LoadCode(DictionarySession& session, Dictionary& dictionary, const SourceKey& key)
{
    DictionaryQuery cur(session, SourceStatement(session.GetVersion(), key.type, ""), SourcePrefetch,
                        SourceLineLimit);
    BindKey(cur, key);
    cur.Execute();

    std::string code;
    bool found = false;
    while (cur.Fetch()) {
        found = true;
        AppendSourceLines(cur.IsGood(cn_text) ? cur.ToString(cn_text)
                                              : ReadLongLine(session, key, cur.ToInt(cn_line)),
                          code);
    }
    if (!found) {
        return;
    }

    PlsCode& plsCode = CreateCode(dictionary, key);
    plsCode.SetOwner(key.owner);
    plsCode.SetName(key.name);
    plsCode.m_strType = key.type;
    plsCode.m_strText = code;
}

} // namespace

void Loader::loadPlsCodes(const ObjectName& object, std::string_view type, bool useLike)
{
    if (!useLike) {
        LoadCode(*m_session, *m_dictionary,
                 SourceKey{std::string(object.owner), std::string(object.name), std::string(type)});
        return;
    }

    DictionaryQuery cur(*m_session, csz_enum_sttm);
    cur.Bind(":owner", std::string(object.owner));
    cur.Bind(":name", std::string(object.name));
    cur.Bind(":type", std::string(type));
    cur.Execute();
    while (cur.Fetch()) {
        LoadCode(*m_session, *m_dictionary,
                 SourceKey{std::string(object.owner), cur.ToString(cn_name), std::string(type)});
    }
}

} // namespace OraMetaDict
