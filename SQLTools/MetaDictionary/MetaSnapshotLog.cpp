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

#include "MetaDictionary/MetaSnapshotLog.h"

#include "MetaDictionary/DdlText.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/TextOutput.h"

namespace OraMetaDict {

int SnapshotLog::Write(TextOutput& out, const WriteSettings& settings) const
{
    if (settings.m_GeneratePrompts) {
        out.PutIndent();
        out.Put("PROMPT CREATE SNAPSHOT LOG ON ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
        out.NewLine();
    }
    out.PutIndent();
    out.Put("CREATE");
    write_header_break(out, settings.m_SQLPlusCompatibility);
    out.Put("SNAPSHOT LOG ON ");
    out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
    out.NewLine();

    constexpr int clauseIndent = 2;
    out.MoveIndent(clauseIndent);
    WriteStorage(out, BuildDefault(*this, m_strTablespaceName.GetValue()), settings);
    // The substitution variable follows the storage, as it does for an index.
    if (settings.m_StorageSubstitutedClause) {
        write_substituted_clause(out, Name());
    }
    out.MoveIndent(-clauseIndent);
    out.PutLine("/");
    out.NewLine();
    return 0;
}

} // namespace OraMetaDict
