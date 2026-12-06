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

// 2017-12-31 improvement, DDL reverse engineering handles 12c indentity columns

#include "MetaDictionary/DictionarySession.h"
#include "MetaDictionary/Loader.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaSequence.h"
#include "MetaDictionary/MetaTable.h"
#include "OCI8/ServerVersion.h"
#include "Text/Substitutor.h"

#include <string>

namespace OraMetaDict {

namespace {

constexpr int cn_sequence_owner = 0;
constexpr int cn_sequence_name = 1;
constexpr int cn_min_value = 2;
constexpr int cn_max_value = 3;
constexpr int cn_increment_by = 4;
constexpr int cn_cycle_flag = 5;
constexpr int cn_order_flag = 6;
constexpr int cn_cache_size = 7;
constexpr int cn_last_number = 8;
// 12c identity columns
constexpr int cn_generated = 9;
constexpr int cn_table_name = 10;
constexpr int cn_column_name = 11;
constexpr int cn_generation_type = 12;

constexpr const char* csz_seq_sttm = "SELECT <RULE> "
                                     "sequence_owner,"
                                     "sequence_name,"
                                     "min_value,"
                                     "max_value,"
                                     "increment_by,"
                                     "cycle_flag,"
                                     "order_flag,"
                                     "cache_size,"
                                     "last_number, "
                                     "'N'"
                                     "FROM sys.all_sequences "
                                     "WHERE sequence_owner = :owner "
                                     "AND sequence_name <EQUAL> :name";

constexpr const char* csz_seq_sttm_12c = "SELECT "
                                         "seq.sequence_owner,"
                                         "seq.sequence_name,"
                                         "seq.min_value,"
                                         "seq.max_value,"
                                         "seq.increment_by,"
                                         "seq.cycle_flag,"
                                         "seq.order_flag,"
                                         "seq.cache_size,"
                                         "seq.last_number,"
                                         "obj.generated "
                                         "FROM sys.all_sequences seq, sys.all_objects obj "
                                         "WHERE seq.sequence_owner = :owner "
                                         "AND obj.owner = :owner "
                                         "AND seq.sequence_name <EQUAL> :name "
                                         "AND obj.object_name <EQUAL> :name "
                                         "AND seq.sequence_owner = obj.owner "
                                         "AND seq.sequence_name = obj.object_name";

constexpr const char* csz_seq_by_tab_sttm_12c =
    "SELECT "
    "seq.sequence_owner,"
    "seq.sequence_name,"
    "seq.min_value,"
    "seq.max_value,"
    "seq.increment_by,"
    "seq.cycle_flag,"
    "seq.order_flag,"
    "seq.cache_size,"
    "seq.last_number,"
    "obj.generated,"
    "idn.table_name,"
    "idn.column_name,"
    "idn.generation_type "
    "FROM sys.all_tab_identity_cols idn, sys.all_sequences seq, sys.all_objects obj "
    "WHERE idn.owner = :owner "
    "AND seq.sequence_owner = :owner "
    "AND obj.owner = :owner "
    "AND idn.owner = seq.sequence_owner "
    "AND seq.sequence_owner = obj.owner "
    "AND idn.table_name <EQUAL> :name "
    "AND idn.sequence_name = seq.sequence_name "
    "AND seq.sequence_name = obj.object_name ";

// The identity column of the row's table takes the sequence that generates it and its generation type
// (ALWAYS, BY DEFAULT).
void AttachToIdentityColumn(const DictionaryQuery& cur, const Table& table, const Sequence& sequence)
{
    const std::string columnName = cur.ToString(cn_column_name);
    for (const auto& entry : table.m_Columns) {
        const auto& column = entry.second;
        if (column->m_strColumnName == columnName) {
            column->m_strSequenceName = sequence.Name();
            column->m_strIndentityGenerationType = cur.ToString(cn_generation_type);
        }
    }
}

} // namespace

void Loader::LoadSequences(const ObjectName& object, bool useLike)
{
    loadSequences(object, false /*byTable*/, useLike);
}

void Loader::loadSequences(const ObjectName& object, bool byTable, bool useLike)
{
    const OCI8::EServerVersion version = m_session->GetVersion();
    if (byTable && version < OCI8::esvServer12X) {
        return; // identity columns came with 12c
    }

    Text::Substitutor subst;
    subst.AddPair("<EQUAL>", useLike ? "like" : "=");
    subst.AddPair("<RULE>", (version < OCI8::esvServer10X) ? "/*+RULE*/" : "");
    if (version < OCI8::esvServer12X) {
        subst << csz_seq_sttm;
    } else {
        subst << (byTable ? csz_seq_by_tab_sttm_12c : csz_seq_sttm_12c);
    }

    DictionaryQuery cur(*m_session, subst.GetResultStr());
    cur.Bind(":owner", std::string(object.owner));
    cur.Bind(":name", std::string(object.name));

    cur.Execute();
    while (cur.Fetch()) {
        Sequence& sequence =
            m_dictionary->CreateSequence(cur.ToString(cn_sequence_owner), cur.ToString(cn_sequence_name));
        sequence.SetOwner(cur.ToString(cn_sequence_owner));
        sequence.SetName(cur.ToString(cn_sequence_name));
        sequence.m_strMinValue = cur.ToString(cn_min_value);
        sequence.m_strMaxValue = cur.ToString(cn_max_value);
        sequence.m_strIncrementBy = cur.ToString(cn_increment_by);
        sequence.m_bCycleFlag = IsYes(cur.ToString(cn_cycle_flag));
        sequence.m_bOrderFlag = IsYes(cur.ToString(cn_order_flag));
        sequence.m_bGenerated = IsYes(cur.ToString(cn_generated));
        sequence.m_strCacheSize = cur.ToString(cn_cache_size);
        sequence.m_strLastNumber = cur.ToString(cn_last_number);

        if (byTable) {
            AttachToIdentityColumn(cur, m_dictionary->LookupTable(object.owner, cur.ToString(cn_table_name)),
                                   sequence);
        }
    }
}

} // namespace OraMetaDict
