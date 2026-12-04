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

// 2017-12-31 improvement, DDL reverse engineering handles 12c indentity columns

#include "MetaDictionary/MetaSequence.h"

#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/TextOutput.h"

#include <string>
#include <vector>

namespace OraMetaDict {

namespace {

void WriteOptions(const Sequence& sequence, TextOutput& out, const WriteSettings& settings)
{
    out.PutLine("MINVALUE " + sequence.m_strMinValue);
    out.PutLine("MAXVALUE " + sequence.m_strMaxValue);
    out.PutLine("INCREMENT BY " + sequence.m_strIncrementBy);
    if (settings.m_SequnceWithStart) {
        out.PutLine("START WITH " + sequence.m_strLastNumber);
    }
    out.PutLine(sequence.m_bCycleFlag ? "CYCLE" : "NOCYCLE");
    out.PutLine(sequence.m_bOrderFlag ? "ORDER" : "NOORDER");
    out.PutLine(sequence.m_strCacheSize == "0" ? std::string("NOCACHE") : "CACHE " + sequence.m_strCacheSize);
}

std::string JoinedByBlanks(const std::vector<std::string>& words)
{
    std::string text;
    for (const std::string& word : words) {
        if (!text.empty()) {
            text += ' ';
        }
        text += word;
    }
    return text;
}

} // namespace

int Sequence::Write(TextOutput& out, const WriteSettings& settings) const
{
    if (settings.m_GeneratePrompts) {
        out.PutIndent();
        out.Put("PROMPT CREATE SEQUENCE ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
        out.NewLine();
    }

    out.PutIndent();
    out.Put("CREATE");
    if (settings.m_SQLPlusCompatibility) {
        out.Put(" ");
    } else {
        out.NewLine();
        out.PutIndent();
    }
    out.Put("SEQUENCE ");
    out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
    out.NewLine();

    out.MoveIndent(2);
    WriteOptions(*this, out, settings);
    out.MoveIndent(-2);

    out.PutLine("/");
    out.NewLine();
    return 0;
}

std::string Sequence::GetIdentityOptions(const WriteSettings& settings) const
{
    std::vector<std::string> options;
    if (m_strMinValue != "1") {
        options.push_back("MINVALUE " + m_strMinValue);
    }
    if (m_strMaxValue != "9999999999999999999999999999") {
        options.push_back("MAXVALUE " + m_strMaxValue);
    }
    if (m_strIncrementBy != "1") {
        options.push_back("INCREMENT BY " + m_strIncrementBy);
    }
    if (settings.m_SequnceWithStart && m_strLastNumber != "1") {
        options.push_back("START WITH " + m_strLastNumber);
    }
    if (m_bCycleFlag) {
        options.emplace_back("CYCLE");
    }
    if (m_bOrderFlag) {
        options.emplace_back("ORDER");
    }
    if (m_strCacheSize == "0") {
        options.emplace_back("NOCACHE");
    } else if (m_strCacheSize != "20") {
        options.push_back("CACHE " + m_strCacheSize);
    }
    return JoinedByBlanks(options);
}

} // namespace OraMetaDict
