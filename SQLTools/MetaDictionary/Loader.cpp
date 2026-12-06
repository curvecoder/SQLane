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

/*
    16.02.2004 bug fix, temporary tables reengineering fails on 8.1.X (since build 47)
*/

#include "MetaDictionary/Loader.h"

#include "MetaDictionary/DdlText.h"
#include "MetaDictionary/DictionarySession.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"
#include "OCI8/ServerVersion.h"
#include "Text/Substitutor.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>

namespace OraMetaDict {

namespace {

// The columns of the users and tablespaces query: a user row (type 1) or a tablespace row (type 2).
constexpr int cn_init_record_type = 0;
constexpr int cn_init_username = 1;
constexpr int cn_init_def_tablespace = 2;
constexpr int cn_init_is_curr_schema = 3;

constexpr int cn_init_tbs_tablespace_name = 1;
constexpr int cn_init_tbs_initial_extent = 3;
constexpr int cn_init_tbs_next_extent = 4;
constexpr int cn_init_tbs_min_extents = 5;
constexpr int cn_init_tbs_max_extents = 6;
constexpr int cn_init_tbs_pct_increase = 7;
constexpr int cn_init_tbs_logging = 8;
constexpr int cn_init_tbs_compression = 9;

constexpr const char* csz_init_sttm =
    "SELECT <RULE> "
    "1,username, default_tablespace, Decode(username, user, 1, 0),"
    "To_Number(NULL), To_Number(NULL), To_Number(NULL), To_Number(NULL), NULL, NULL "
    "FROM user_users " // can be used dba_users
    "UNION ALL "
    "SELECT <RULE> "
    "2, tablespace_name,"
    "NULL, initial_extent, next_extent, min_extents, max_extents, pct_increase, <LOGGING>, "
    "<DEF_TAB_COMPRESSION> "
    "FROM user_tablespaces";

// The blanks of isspace in the C locale.
std::string_view SkipLeadingBlanks(std::string_view text)
{
    const std::size_t first = text.find_first_not_of(" \t\n\v\f\r");
    return first == std::string_view::npos ? std::string_view() : text.substr(first);
}

// The integer atoi reads at the start of the text (leading blanks, a sign, digits), 0 when there is none,
// held within the range of int as atoi of MSVC does.
int LeadingInteger(const std::string& text)
{
    const long long value = std::strtoll(text.c_str(), nullptr, 10);
    return static_cast<int>(
        std::clamp<long long>(value, std::numeric_limits<int>::min(), std::numeric_limits<int>::max()));
}

bool EqualsIgnoringCase(std::string_view text, std::string_view other)
{
    return text.size() == other.size() && starts_with_ignoring_case(text, other);
}

// What LoadObjects was asked for.
struct ObjectsRequest {
    std::string owner;
    std::string name;
    bool triggers{false};
    bool viewTriggers{false};
    bool grants{false};
    RelatedObjects related{false, false};
    bool useLike{false};

    [[nodiscard]] ObjectName Object() const { return {owner, name}; }
};

void LoadGrants(Loader& loader, const ObjectsRequest& request)
{
    if (request.grants) {
        loader.LoadGrantByGrantors(request.Object(), request.useLike);
    }
}

void LoadTables(Loader& loader, const ObjectsRequest& request)
{
    loader.LoadTables(request.owner.c_str(), request.name.c_str(), request.useLike);
    if (request.triggers) {
        loader.LoadTriggers(request.owner.c_str(), request.name.c_str(), true /*byTable*/, request.useLike);
    }
    LoadGrants(loader, request);
}

void LoadViews(Loader& loader, const ObjectsRequest& request)
{
    loader.LoadViews(request.owner.c_str(), request.name.c_str(), request.useLike);
    if (request.viewTriggers) {
        loader.LoadTriggers(request.owner.c_str(), request.name.c_str(), true /*byTable*/, request.useLike);
    }
    LoadGrants(loader, request);
}

void LoadPackages(Loader& loader, const ObjectsRequest& request)
{
    loader.LoadPackages(request.owner.c_str(), request.name.c_str(), request.useLike);
    if (request.related.specWithBody) {
        loader.LoadPackageBodies(request.owner.c_str(), request.name.c_str(), request.useLike);
    }
    LoadGrants(loader, request);
}

void LoadPackageBodies(Loader& loader, const ObjectsRequest& request)
{
    if (request.related.bodyWithSpec) {
        loader.LoadPackages(request.owner.c_str(), request.name.c_str(), request.useLike);
    }
    loader.LoadPackageBodies(request.owner.c_str(), request.name.c_str(), request.useLike);
}

void LoadTypes(Loader& loader, const ObjectsRequest& request)
{
    loader.LoadTypes(request.owner.c_str(), request.name.c_str(), request.useLike);
    if (request.related.specWithBody) {
        loader.LoadTypeBodies(request.owner.c_str(), request.name.c_str(), request.useLike);
    }
    LoadGrants(loader, request);
}

void LoadTypeBodies(Loader& loader, const ObjectsRequest& request)
{
    if (request.related.bodyWithSpec) {
        loader.LoadTypes(request.owner.c_str(), request.name.c_str(), request.useLike);
    }
    loader.LoadTypeBodies(request.owner.c_str(), request.name.c_str(), request.useLike);
}

struct ObjectTypeLoad {
    std::string_view type;
    void (*load)(Loader&, const ObjectsRequest&){nullptr};
};

// The object types LoadObjects knows. The grants of a Java source are not loaded, as in the original.
constexpr std::array<ObjectTypeLoad, 20> ObjectTypeLoads{{
    {"CLUSTER",
     [](Loader& loader, const ObjectsRequest& request) {
         loader.LoadClusters(request.owner.c_str(), request.name.c_str(), request.useLike);
     }},
    {"TABLE", LoadTables},
    {"VIEW", LoadViews},
    {"TRIGGER",
     [](Loader& loader, const ObjectsRequest& request) {
         loader.LoadTriggers(request.owner.c_str(), request.name.c_str(), false /*byTable*/, request.useLike);
     }},
    {"PACKAGE", LoadPackages},
    {"PACKAGE BODY", LoadPackageBodies},
    {"FUNCTION",
     [](Loader& loader, const ObjectsRequest& request) {
         loader.LoadFunctions(request.owner.c_str(), request.name.c_str(), request.useLike);
         LoadGrants(loader, request);
     }},
    {"PROCEDURE",
     [](Loader& loader, const ObjectsRequest& request) {
         loader.LoadProcedures(request.owner.c_str(), request.name.c_str(), request.useLike);
         LoadGrants(loader, request);
     }},
    {"JAVA SOURCE",
     [](Loader& loader, const ObjectsRequest& request) {
         loader.LoadJavaSources(request.owner.c_str(), request.name.c_str(), request.useLike);
     }},
    {"SEQUENCE",
     [](Loader& loader, const ObjectsRequest& request) {
         loader.LoadSequences(request.Object(), request.useLike);
         LoadGrants(loader, request);
     }},
    {"SYNONYM",
     [](Loader& loader, const ObjectsRequest& request) {
         loader.LoadSynonyms(request.Object(), request.useLike);
     }},
    {"GRANTOR",
     [](Loader& loader, const ObjectsRequest& request) {
         loader.LoadGrantByGrantors(request.Object(), request.useLike);
     }},
    {"GRANTEE",
     [](Loader& loader, const ObjectsRequest& request) {
         loader.LoadGrantByGranteies(request.Object(), request.useLike);
     }},
    {"DATABASE LINK",
     [](Loader& loader, const ObjectsRequest& request) {
         loader.LoadDBLinks(request.Object(), request.useLike);
     }},
    {"SNAPSHOT LOG",
     [](Loader& loader, const ObjectsRequest& request) {
         loader.LoadSnapshotLogs(request.Object(), request.useLike);
     }},
    {"TYPE", LoadTypes},
    {"TYPE BODY", LoadTypeBodies},
    {"INDEX",
     [](Loader& loader, const ObjectsRequest& request) {
         loader.LoadIndexes(request.owner.c_str(), request.name.c_str(), request.useLike);
     }},
    // The type of the constraint is not known here: the index of a primary or unique key is loaded with it.
    {"CONSTRAINT",
     [](Loader& loader, const ObjectsRequest& request) {
         loader.LoadConstraints(request.owner.c_str(), request.name.c_str(), request.useLike);
         loader.LoadIndexes(request.owner.c_str(), request.name.c_str(), request.useLike);
     }},
}};

} // namespace

bool Loader::IsYes(std::string_view text)
{
    const std::string_view flag = SkipLeadingBlanks(text);
    return !flag.empty() && (flag.front() == 'Y' || flag.front() == 'y');
}

void Loader::Read(const DictionaryQuery& cur, int col, Variable<int>& value)
{
    if (cur.IsNull(col)) {
        value.SetNull();
        return;
    }
    if (cur.IsNumberField(col)) {
        value.Set(cur.ToInt(col));
        return;
    }
    if (const int number = LeadingInteger(cur.ToString(col)); number != 0) {
        value.Set(number);
    } else {
        value.SetNull();
    }
}

void Loader::Read(const DictionaryQuery& cur, int col, Variable<std::string>& value)
{
    if (cur.IsNull(col)) {
        value.SetNull();
    } else {
        value.Set(cur.ToString(col));
    }
}

void Loader::ReadYes(const DictionaryQuery& cur, int col, Variable<bool>& value)
{
    if (cur.IsNull(col)) {
        value.SetNull();
    } else {
        value.Set(IsYes(cur.ToString(col)));
    }
}

void Loader::Read(const DictionaryQuery& cur, int col, Variable<bool>& value, std::string_view trueValue)
{
    if (cur.IsNull(col)) {
        value.SetNull();
    } else {
        value.Set(cur.ToString(col) == trueValue);
    }
}

// TODO: change this logic because loading thousands of tablespaces can take a while
void Loader::Init()
{
    if (!m_session->IsOpen()) {
        throw std::runtime_error("Connect isn't open!");
    }

    const OCI8::EServerVersion version = m_session->GetVersion();
    Text::Substitutor subst;
    subst.AddPair("<RULE>", (version < OCI8::esvServer10X) ? "/*+RULE*/" : "");
    subst.AddPair("<LOGGING>", (version > OCI8::esvServer73X) ? "logging" : "'YES'");
    subst.AddPair("<DEF_TAB_COMPRESSION>",
                  (version > OCI8::esvServer9X) ? "def_tab_compression" : "'DISABLED'");
    subst << csz_init_sttm;

    DictionaryQuery cur(*m_session, subst.GetResultStr());
    cur.Execute();
    while (cur.Fetch()) {
        if (cur.ToInt(cn_init_record_type) == 1) {
            User& user = m_dictionary->CreateUser(cur.ToString(cn_init_username));
            user.SetName(cur.ToString(cn_init_username));
            user.m_strDefTablespace = cur.ToString(cn_init_def_tablespace);
            if (cur.ToInt(cn_init_is_curr_schema) == 1) {
                m_strCurSchema = user.Name();
            }
            continue;
        }
        Tablespace& tablespace = m_dictionary->CreateTablespace(cur.ToString(cn_init_tbs_tablespace_name));
        Read(cur, cn_init_tbs_tablespace_name, tablespace.m_strTablespaceName);
        Read(cur, cn_init_tbs_initial_extent, tablespace.m_nInitialExtent);
        Read(cur, cn_init_tbs_next_extent, tablespace.m_nNextExtent);
        Read(cur, cn_init_tbs_min_extents, tablespace.m_nMinExtents);
        Read(cur, cn_init_tbs_max_extents, tablespace.m_nMaxExtents);
        Read(cur, cn_init_tbs_pct_increase, tablespace.m_nPctIncrease);
        Read(cur, cn_init_tbs_logging, tablespace.m_bLogging, "LOGGING");
        Read(cur, cn_init_tbs_compression, tablespace.m_bCompression, "ENABLED");
    }
}

void Loader::LoadObjects(const ObjectName& object, std::string_view type, const WriteSettings& settings,
                         RelatedObjects related, bool useLike)
{
    // An index, not an iterator: the iterator of std::array is a pointer for GCC and a class for MSVC, which
    // no single declaration of it satisfies on both.
    const auto index = std::distance(
        ObjectTypeLoads.begin(),
        std::find_if(ObjectTypeLoads.begin(), ObjectTypeLoads.end(),
                     [type](const ObjectTypeLoad& entry) { return EqualsIgnoringCase(type, entry.type); }));
    if (index == static_cast<std::ptrdiff_t>(ObjectTypeLoads.size())) {
        return;
    }
    const ObjectsRequest request{std::string(object.owner),
                                 std::string(object.name),
                                 settings.m_Triggers,
                                 settings.m_ViewWithTriggers,
                                 settings.m_Grants,
                                 related,
                                 useLike};
    ObjectTypeLoads.at(static_cast<std::size_t>(index)).load(*this, request);
}

} // namespace OraMetaDict
