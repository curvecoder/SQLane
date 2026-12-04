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

#pragma once

#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"

#include <string>

namespace OraMetaDict {

class Dictionary;
class TextOutput;

/// A sequence, or the sequence behind an identity column. The values are kept as the database gives them:
/// they may not fit in 64 bits.
class Sequence : public DbObject {
public:
    explicit Sequence(Dictionary& dictionary) : DbObject(dictionary) {}

    [[nodiscard]] bool IsGrantable() const override { return true; }
    [[nodiscard]] const char* GetTypeStr() const override { return "SEQUENCE"; }
    int Write(TextOutput& out, const WriteSettings& settings) const override;

    /// The options of an identity column that differ from those Oracle takes by default, separated by
    /// blanks; empty if there is none.
    [[nodiscard]] std::string GetIdentityOptions(const WriteSettings& settings) const;

    std::string m_strMinValue;
    std::string m_strMaxValue;
    std::string m_strIncrementBy;
    std::string m_strCacheSize;
    /// Written as START WITH.
    std::string m_strLastNumber;
    bool m_bCycleFlag{false};
    bool m_bOrderFlag{false};
    bool m_bGenerated{false};
};

} // namespace OraMetaDict
