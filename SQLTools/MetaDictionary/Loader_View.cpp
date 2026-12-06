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
// 08.02.2004 bug fix, DDL reengineering: 64K limit for view increaced to 512M
// 17.06.2005 B#1119107 - SYS. & dba_ views for DDL reverse-engineering (tMk).
// 2017-12-31 bug fix, Oracle client version was used to control RULE hint

#include "MetaDictionary/DictionarySession.h"
#include "MetaDictionary/Loader.h"
#include "MetaDictionary/LongTextReader.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaView.h"
#include "OCI8/ServerVersion.h"
#include "Text/Substitutor.h"

#include <string>
#include <vector>

namespace OraMetaDict {

namespace {

constexpr int cn_vw_owner = 0;
constexpr int cn_vw_name = 1;
constexpr int cn_vw_text = 2;
constexpr int cn_vw_comment = 3;

constexpr const char* csz_view_sttm = "SELECT <RULE> "
                                      "v1.owner,"
                                      "v1.view_name,"
                                      "v1.text,"
                                      "v2.comments "
                                      "FROM sys.all_views v1, sys.all_tab_comments v2 "
                                      "WHERE v1.view_name <EQUAL> :name "
                                      "AND v1.owner = :owner "
                                      "AND v1.owner = v2.owner "
                                      "AND v1.view_name = v2.table_name";

constexpr int cn_col_owner = 0;
constexpr int cn_col_view_name = 1;
constexpr int cn_col_column_name = 2;
constexpr int cn_col_column_id = 3;
constexpr int cn_col_comment = 4;

constexpr const char* csz_col_sttm = "SELECT <RULE> "
                                     "v1.owner,"
                                     "v1.table_name,"
                                     "v1.column_name,"
                                     "v1.column_id,"
                                     "v2.comments "
                                     "FROM sys.all_tab_columns v1, sys.all_col_comments v2, sys.all_views v3 "
                                     "WHERE v1.owner = :owner "
                                     "AND v1.table_name <EQUAL> :name "
                                     "AND v1.owner = v2.owner "
                                     "AND v1.table_name = v2.table_name "
                                     "AND v1.column_name = v2.column_name "
                                     "AND v1.owner = v3.owner "
                                     "AND v1.table_name = v3.view_name";

constexpr const char* csz_col_comment_sttm = "SELECT comments FROM sys.all_col_comments "
                                             "WHERE owner = :owner AND table_name = :name "
                                             "AND column_name = :col_name";

constexpr int ViewTextLimit = 2 * 1024;
constexpr int ColumnPrefetch = 50;
constexpr int ColumnCommentLimit = 128;

std::string ViewStatement(OCI8::EServerVersion version, const char* statement, bool useLike)
{
    Text::Substitutor subst;
    subst.AddPair("<RULE>", (version < OCI8::esvServer10X) ? "/*+RULE*/" : "");
    subst.AddPair("<EQUAL>", useLike ? "like" : "=");
    subst << statement;
    return subst.GetResultStr();
}

struct ViewQuery {
    ObjectName object;
    bool useLike{false};
    int textLimit{0};
};

// Loads the views of the query; returns the names of those whose text overflowed the buffer.
std::vector<std::string> LoadViewsWithin(DictionarySession& session, Dictionary& dictionary,
                                         const ViewQuery& query)
{
    DictionaryQuery cur(session, ViewStatement(session.GetVersion(), csz_view_sttm, query.useLike),
                        query.useLike ? 50 : 1, query.textLimit);
    cur.Bind(":owner", std::string(query.object.owner));
    cur.Bind(":name", std::string(query.object.name));

    std::vector<std::string> overflowed;
    cur.Execute();
    while (cur.Fetch()) {
        if (!cur.IsRecordGood()) {
            overflowed.push_back(cur.ToString(cn_vw_name));
            continue;
        }
        View& view = dictionary.CreateView(cur.ToString(cn_vw_owner), cur.ToString(cn_vw_name));
        view.SetOwner(cur.ToString(cn_vw_owner));
        view.SetName(cur.ToString(cn_vw_name));
        view.m_strText = cur.ToString(cn_vw_text);
        view.m_strComments = cur.ToString(cn_vw_comment);
    }
    return overflowed;
}

void LoadViewTexts(DictionarySession& session, Dictionary& dictionary, const ViewQuery& query)
{
    ReadOverflowedTexts(LoadViewsWithin(session, dictionary, query), query.textLimit,
                        "View loading error:\n text size exceed 512K!",
                        [&](const std::string& name, int textLimit) {
                            const ViewQuery byName{{query.object.owner, name}, false, textLimit};
                            return LoadViewsWithin(session, dictionary, byName);
                        });
}

// A column comment longer than the buffer of the column query is read again alone.
std::string ReadLongColumnComment(DictionarySession& session, const DictionaryQuery& column)
{
    DictionaryQuery cur(session, csz_col_comment_sttm, 1);
    cur.Bind(":owner", column.ToString(cn_col_owner));
    cur.Bind(":name", column.ToString(cn_col_view_name));
    cur.Bind(":col_name", column.ToString(cn_col_column_name));
    cur.Execute();
    return cur.Fetch() ? cur.ToString(0) : std::string();
}

void LoadViewColumns(DictionarySession& session, Dictionary& dictionary, const ObjectName& object,
                     bool useLike)
{
    DictionaryQuery cur(session, ViewStatement(session.GetVersion(), csz_col_sttm, useLike), ColumnPrefetch,
                        ColumnCommentLimit);
    cur.Bind(":owner", std::string(object.owner));
    cur.Bind(":name", std::string(object.name));

    cur.Execute();
    while (cur.Fetch()) {
        View& view = dictionary.LookupView(cur.ToString(cn_col_owner), cur.ToString(cn_col_view_name));
        const int position = cur.ToInt(cn_col_column_id) - 1;
        view.m_Columns[position] = cur.ToString(cn_col_column_name);

        if (!cur.IsGood(cn_col_comment)) {
            view.m_mapColComments[position] = ReadLongColumnComment(session, cur);
        } else if (!cur.IsNull(cn_col_comment)) {
            view.m_mapColComments[position] = cur.ToString(cn_col_comment);
        }
    }
}

} // namespace

void Loader::LoadViews(const ObjectName& object, bool useLike, bool skipConstraints)
{
    LoadViewTexts(*m_session, *m_dictionary, ViewQuery{object, useLike, ViewTextLimit});
    LoadViewColumns(*m_session, *m_dictionary, object, useLike);

    if (!skipConstraints) {
        loadConstraints(std::string(object.owner).c_str(), std::string(object.name).c_str(), true /*byTable*/,
                        useLike);
    }
}

} // namespace OraMetaDict
