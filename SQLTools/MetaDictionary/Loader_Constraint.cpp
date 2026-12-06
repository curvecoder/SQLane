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
// 17.06.2005 B#1119107 - SYS. & dba_ views for DDL reverse-engineering (tMk).
// 2017-12-31 bug fix, Oracle client version was used to control RULE hint

#include "MetaDictionary/DictionarySession.h"
#include "MetaDictionary/Loader.h"
#include "MetaDictionary/MetaConstraint.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaTable.h"
#include "MetaDictionary/MetaView.h"
#include "OCI8/ServerVersion.h"
#include "Text/StringTransforms.h"
#include "Text/Substitutor.h"

#include <stdexcept>
#include <string>

namespace OraMetaDict {

namespace {

constexpr int cn_cons_owner = 0;
constexpr int cn_cons_table_name = 1;
constexpr int cn_cons_constraint_type = 2;
constexpr int cn_cons_constraint_name = 3;
constexpr int cn_cons_r_owner = 4;
constexpr int cn_cons_r_constraint_name = 5;
constexpr int cn_cons_delete_rule = 6;
constexpr int cn_cons_status = 7;
constexpr int cn_cons_search_condition = 8;
constexpr int cn_cons_generated = 9;
constexpr int cn_cons_deferrable = 10;
constexpr int cn_cons_deferred = 11;
constexpr int cn_cons_validate = 12;
constexpr int cn_cons_relay = 13;
constexpr int cn_cons_view_related = 14;

constexpr int cn_col_owner = 0;
constexpr int cn_col_constraint_name = 1;
constexpr int cn_col_column_name = 2;
constexpr int cn_col_position = 3;

constexpr const char* csz_tab_constraints = "SELECT <RULE> " // table constraints
                                            "owner,"
                                            "table_name,"
                                            "constraint_type,"
                                            "constraint_name,"
                                            "r_owner,"
                                            "r_constraint_name,"
                                            "delete_rule,"
                                            "status,"
                                            "search_condition,"
                                            "<GENERATED>,"
                                            "<DEFERRABLE>,"
                                            "<DEFERRED>,"
                                            "<VALIDATED>,"
                                            "<RELY>,"
                                            "<VIEW_RELATED> "
                                            "FROM sys.all_constraints "
                                            "WHERE owner = :owner AND <NAME> <EQUAL> :name "

                                            "UNION ALL "
                                            "SELECT <RULE> " // primary keys for references
                                            "v2.owner,"
                                            "v2.table_name,"
                                            "v2.constraint_type,"
                                            "v2.constraint_name,"
                                            "v2.r_owner,"
                                            "v2.r_constraint_name,"
                                            "v2.delete_rule,"
                                            "v2.status,"
                                            "v2.search_condition,"
                                            "<V2_GENERATED>,"
                                            "<V2_DEFERRABLE>,"
                                            "<V2_DEFERRED>,"
                                            "<V2_VALIDATED>,"
                                            "<V2_RELY>,"
                                            "<V2_VIEW_RELATED> "
                                            "FROM sys.all_constraints v1, sys.all_constraints v2 "
                                            "WHERE v2.owner = v1.r_owner "
                                            "AND v2.constraint_name = v1.r_constraint_name "
                                            "AND v1.owner = :owner AND v1.<NAME> <EQUAL> :name";

constexpr const char* csz_tab_ref_constraints = "SELECT <RULE> " // referenced foreign keys
                                                "v2.owner,"
                                                "v2.table_name,"
                                                "v2.constraint_type,"
                                                "v2.constraint_name,"
                                                "v2.r_owner,"
                                                "v2.r_constraint_name,"
                                                "v2.delete_rule,"
                                                "v2.status,"
                                                "v2.search_condition,"
                                                "<V2_GENERATED>,"
                                                "<V2_DEFERRABLE>,"
                                                "<V2_DEFERRED>,"
                                                "<V2_VALIDATED>,"
                                                "<V2_RELY>,"
                                                "<V2_VIEW_RELATED> "
                                                "FROM sys.all_constraints v1, sys.all_constraints v2 "
                                                "WHERE v2.r_owner = v1.owner "
                                                "AND v2.r_constraint_name = v1.constraint_name "
                                                "AND v1.owner = :owner AND v1.table_name <EQUAL> :name";

constexpr const char* csz_const_columns =
    "SELECT <RULE> " // table constraint columns,
    "v1.owner,"
    "v1.constraint_name,"
    "v1.column_name,"
    "v1.position "
    // join with all_constraints because a column may exist without a constraint!
    "FROM sys.all_cons_columns v1, sys.all_constraints v2 "
    "WHERE v1.owner = :owner AND v1.<NAME> <EQUAL> :name "
    "AND v1.owner = v2.owner AND v1.constraint_name = v2.constraint_name "

    "UNION ALL "
    "SELECT <RULE> " // columns of primary keys for references
    "v3.owner,"
    "v3.constraint_name,"
    "v3.column_name,"
    "v3.position "
    "FROM sys.all_constraints v1, sys.all_constraints v2, sys.all_cons_columns v3 "
    "WHERE v2.owner = v1.r_owner "
    "AND v2.constraint_name = v1.r_constraint_name "
    "AND v3.owner = v2.owner "
    "AND v3.table_name = v2.table_name "
    "AND v3.constraint_name = v2.constraint_name "
    "AND v1.owner = :owner AND v1.<NAME> <EQUAL> :name";

constexpr const char* csz_ref_const_columns = // columns of referenced foreign keys
    "SELECT <RULE> "
    "v3.owner,"
    "v3.constraint_name,"
    "v3.column_name,"
    "v3.position "
    "FROM sys.all_cons_columns v3,"
    "( "
    "SELECT "
    "v2.owner,"
    "v2.table_name,"
    "v2.constraint_type,"
    "v2.constraint_name,"
    "v2.r_owner,"
    "v2.r_constraint_name,"
    "v2.delete_rule,"
    "v2.status,"
    "v2.search_condition "
    "FROM sys.all_constraints v1, sys.all_constraints v2 "
    "WHERE v2.r_owner = v1.owner "
    "AND v2.r_constraint_name = v1.constraint_name "
    "AND v1.owner = :owner AND v1.<NAME> <EQUAL> :name "
    ") v0 "
    "WHERE v3.owner = v0.owner "
    "AND v3.table_name = v0.table_name "
    "AND v3.constraint_name = v0.constraint_name";

constexpr const char* csz_search_condition_sttm =
    "SELECT search_condition FROM sys.all_constraints WHERE owner = :owner AND constraint_name = :name ";

constexpr int ConstraintPrefetch = 300;
constexpr int ColumnPrefetch = 50;
constexpr int NameLimit = 128;
constexpr int SearchConditionLimit = 4 * 1024;

// The statements of one load: the constraints, then their columns.
struct ConstraintStatements {
    const char* constraints{nullptr};
    const char* columns{nullptr};
};

struct ConstraintQuery {
    ObjectName object;
    bool byTable{false};
    bool useLike{false};
};

std::string ConstraintStatement(OCI8::EServerVersion version, const char* statement,
                                const ConstraintQuery& query)
{
    const bool above73 = version > OCI8::esvServer73X;
    const bool from81 = version >= OCI8::esvServer81X;
    const bool from9 = version >= OCI8::esvServer9X;

    Text::Substitutor subst;
    subst.AddPair("<EQUAL>", query.useLike ? "like" : "=");
    subst.AddPair("<NAME>", query.byTable ? "table_name" : "constraint_name");
    subst.AddPair("<RULE>", (version < OCI8::esvServer10X) ? "/*+RULE*/" : "");

    subst.AddPair("<GENERATED>", above73 ? "generated" : "NULL");
    subst.AddPair("<DEFERRABLE>", above73 ? "deferrable" : "NULL");
    subst.AddPair("<DEFERRED>", above73 ? "deferred" : "NULL");
    subst.AddPair("<VALIDATED>", from81 ? "validated" : "NULL");
    subst.AddPair("<RELY>", from81 ? "rely" : "NULL");
    subst.AddPair("<VIEW_RELATED>", from9 ? "view_related" : "NULL");

    subst.AddPair("<V2_GENERATED>", above73 ? "v2.generated" : "NULL");
    subst.AddPair("<V2_DEFERRABLE>", above73 ? "v2.deferrable" : "NULL");
    subst.AddPair("<V2_DEFERRED>", above73 ? "v2.deferred" : "NULL");
    subst.AddPair("<V2_VALIDATED>", from81 ? "v2.validated" : "NULL");
    subst.AddPair("<V2_RELY>", from81 ? "v2.rely" : "NULL");
    subst.AddPair("<V2_VIEW_RELATED>", from9 ? "v2.view_related" : "NULL");

    subst << statement;
    return subst.GetResultStr();
}

void PrepareCursor(DictionaryQuery& cur, const char* statement, const ConstraintQuery& query)
{
    cur.Prepare(ConstraintStatement(cur.Session().GetVersion(), statement, query));
    cur.Bind(":owner", std::string(query.object.owner));
    cur.Bind(":name", std::string(query.object.name));
}

// A search condition longer than the buffer of the constraint query is read again alone, in a 4K buffer.
std::string ReadLongSearchCondition(DictionarySession& session, const Constraint& constraint)
{
    DictionaryQuery cur(session, csz_search_condition_sttm, 1, SearchConditionLimit);
    cur.Bind(":owner", constraint.Owner());
    cur.Bind(":name", constraint.Name());
    cur.Execute();
    if (!cur.Fetch() || !cur.IsGood(0)) {
        throw std::runtime_error("Constraint search condition loading error:\nsize exceed 4K!");
    }
    return cur.ToString(0);
}

View* LoadedView(Dictionary& dictionary, const Constraint& constraint)
{
    try {
        return &dictionary.LookupView(constraint.Owner(), constraint.m_strTableName);
    } catch (const XNotFound&) {
        // The constraint's table is neither a loaded table nor a loaded view: it stays unattached, and the
        // DDL of the loaded objects does not list it.
        return nullptr;
    }
}

// A view keeps its WITH CHECK OPTION (V) or WITH READ ONLY (O) constraint apart from the others.
void AttachToView(Dictionary& dictionary, const Constraint& constraint)
{
    View* view = LoadedView(dictionary, constraint);
    if (view == nullptr) {
        return;
    }
    if (constraint.m_strType == "O" || constraint.m_strType == "V") {
        view->m_strViewConstraint = constraint.Name();
    } else {
        view->m_setConstraints.insert(constraint.Name());
    }
}

// The DDL of a table or a view lists its constraints.
void AttachToTableOrView(Dictionary& dictionary, const Constraint& constraint)
{
    try {
        dictionary.LookupTable(constraint.Owner(), constraint.m_strTableName)
            .m_setConstraints.insert(constraint.Name());
    } catch (const XNotFound&) {
        // Dictionary tells an absent object only by XNotFound: the constraint may be on a view.
        AttachToView(dictionary, constraint);
    }
}

void ReadConstraint(const DictionaryQuery& cur, Constraint& constraint)
{
    constraint.SetOwner(cur.ToString(cn_cons_owner));
    constraint.SetName(cur.ToString(cn_cons_constraint_name));
    constraint.m_strTableName = cur.ToString(cn_cons_table_name);
    constraint.m_strType = cur.ToString(cn_cons_constraint_type);
    constraint.m_strROwner = cur.ToString(cn_cons_r_owner);
    constraint.m_strRConstraintName = cur.ToString(cn_cons_r_constraint_name);
    constraint.m_strDeleteRule = cur.ToString(cn_cons_delete_rule);
    constraint.m_strStatus = cur.ToString(cn_cons_status);

    constraint.m_bGenerated = cur.ToString(cn_cons_generated) == "GENERATED NAME";
    constraint.m_bDeferrable = cur.ToString(cn_cons_deferrable) == "DEFERRABLE";
    constraint.m_bDeferred = cur.ToString(cn_cons_deferred) == "DEFERRED";
    constraint.m_bRely = cur.ToString(cn_cons_relay) == "RELY";
    constraint.m_bNoValidate = cur.ToString(cn_cons_validate) == "NOT VALIDATED";
    constraint.m_bOnView = cur.ToString(cn_cons_view_related) == "DEPEND ON VIEW";

    constraint.m_strSearchCondition = cur.IsGood(cn_cons_search_condition)
                                          ? cur.ToString(cn_cons_search_condition)
                                          : ReadLongSearchCondition(cur.Session(), constraint);
    Text::trim_symmetric(constraint.m_strSearchCondition);
}

void LoadConstraintBody(const DictionaryQuery& cur, Dictionary& dictionary)
{
    Constraint* constraint = nullptr;
    try {
        constraint =
            &dictionary.CreateConstraint(cur.ToString(cn_cons_owner), cur.ToString(cn_cons_constraint_name));
    } catch (const XAlreadyExists&) {
        // A primary or unique key comes back once per foreign key of the loaded tables that references it,
        // and once more when it belongs to a loaded table: the first row has loaded it, the others are the
        // same.
        return;
    }
    ReadConstraint(cur, *constraint);
    AttachToTableOrView(dictionary, *constraint);
}

void LoadConstraintColumn(const DictionaryQuery& cur, Dictionary& dictionary)
{
    Constraint& constraint =
        dictionary.LookupConstraint(cur.ToString(cn_col_owner), cur.ToString(cn_col_constraint_name));
    constraint.m_Columns[cur.ToInt(cn_col_position, 1) - 1] = cur.ToString(cn_col_column_name);
}

void LoadConstraintsOf(DictionarySession& session, Dictionary& dictionary, ConstraintStatements statements,
                       const ConstraintQuery& query)
{
    {
        DictionaryQuery cur(session, ConstraintPrefetch, NameLimit);
        PrepareCursor(cur, statements.constraints, query);
        cur.Execute();
        while (cur.Fetch()) {
            LoadConstraintBody(cur, dictionary);
        }
    }
    DictionaryQuery cur(session, ColumnPrefetch, NameLimit);
    PrepareCursor(cur, statements.columns, query);
    cur.Execute();
    while (cur.Fetch()) {
        LoadConstraintColumn(cur, dictionary);
    }
}

} // namespace

void Loader::LoadConstraints(const ObjectName& object, bool useLike)
{
    loadConstraints(object, false /*byTable*/, useLike);
}

void Loader::loadConstraints(const ObjectName& object, bool byTable, bool useLike)
{
    LoadConstraintsOf(*m_session, *m_dictionary, ConstraintStatements{csz_tab_constraints, csz_const_columns},
                      ConstraintQuery{object, byTable, useLike});
}

void Loader::LoadRefFkConstraints(const ObjectName& object, bool useLike)
{
    LoadConstraintsOf(*m_session, *m_dictionary,
                      ConstraintStatements{csz_tab_ref_constraints, csz_ref_const_columns},
                      ConstraintQuery{object, true /*byTable*/, useLike});
}

} // namespace OraMetaDict
