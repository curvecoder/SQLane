/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2015,2017 Aleksey Kochetov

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

// 17.09.02 bug fix: cluster reengineering fails

#include "MetaDictionary/MetaCluster.h"

#include "MetaDictionary/DdlText.h"
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/TextOutput.h"

#include <cstddef>
#include <string>

namespace OraMetaDict {

namespace {

constexpr int clauseIndent = 2;

void WriteKeyColumns(const Cluster& cluster, TextOutput& out, const WriteSettings& settings)
{
    out.MoveIndent(clauseIndent);
    std::size_t remaining = cluster.m_Columns.size();
    std::string type;
    for (const auto& [rank, column] : cluster.m_Columns) {
        out.PutIndent();
        out.SafeWriteDBName(column->m_strColumnName);
        out.Put(" ");
        column->GetSpecString(type, settings);
        out.Put(type);
        if (--remaining != 0) {
            out.Put(",");
        }
        out.NewLine();
    }
    out.MoveIndent(-clauseIndent);
}

void PutClause(TextOutput& out, const char* keyword, const std::string& value)
{
    out.PutIndent();
    out.Put(keyword);
    out.Put(value);
    out.NewLine();
}

void WriteSizeAndHash(const Cluster& cluster, TextOutput& out)
{
    if (!cluster.m_strSize.empty()) {
        PutClause(out, "SIZE ", cluster.m_strSize);
    }
    if (!cluster.m_bIsHash) {
        return;
    }
    PutClause(out, "HASHKEYS ", cluster.m_strHashKeys);
    if (!cluster.m_strHashExpression.empty()) {
        PutClause(out, "HASH IS ", cluster.m_strHashExpression);
    }
}

} // namespace

int Cluster::Write(TextOutput& out, const WriteSettings& settings) const
{
    if (settings.m_GeneratePrompts) {
        out.PutIndent();
        out.Put("PROMPT CREATE CLUSTER ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
        out.NewLine();
    }
    out.PutIndent();
    out.Put("CREATE");
    write_header_break(out, settings.m_SQLPlusCompatibility);
    out.Put("CLUSTER ");
    out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
    out.Put(" (");
    out.NewLine();
    WriteKeyColumns(*this, out, settings);
    out.PutLine(")");

    out.MoveIndent(clauseIndent);
    WriteSizeAndHash(*this, out);
    // A cluster gets INITRANS 2 from Oracle when none is given.
    TableStorage defStorage = BuildDefault(*this, m_strTablespaceName.GetValue());
    defStorage.m_nIniTrans.SetDefault(2);
    WriteStorage(out, defStorage, settings);
    if (m_bCache) {
        out.PutLine("CACHE");
    }
    out.MoveIndent(-clauseIndent);
    out.PutLine("/");
    out.NewLine();

    for (const std::string& key : m_setIndexes) {
        GetDictionary().LookupIndex(key).Write(out, settings);
    }
    return 0;
}

} // namespace OraMetaDict
