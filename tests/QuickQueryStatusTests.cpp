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

#include "SQLWorksheet/QuickQueryStatus.h"

#include <doctest/doctest.h>

#include <string>

TEST_CASE("Format_WhenTheSubjectIsATableName_ReplacesThePlaceholderWithIt")
{
    const std::string status =
        QuickQueryStatus::Format("Quick query from <TABLE>", QuickQueryStatus::Subject{"dual"});

    CHECK(status == "Quick query from dual");
}

TEST_CASE("Format_WhenTheSubjectSpansSeveralLines_WritesItOnOneLine")
{
    const std::string status = QuickQueryStatus::Format(
        "Quick count query from <TABLE>", QuickQueryStatus::Subject{"\r\n  select 1 x\r\n\tfrom   dual\r\n"});

    CHECK(status == "Quick count query from select 1 x from dual");
}

TEST_CASE("Format_WhenTheTemplateHasNoPlaceholder_ReturnsItUnchanged")
{
    const std::string status = QuickQueryStatus::Format("Quick query", QuickQueryStatus::Subject{"dual"});

    CHECK(status == "Quick query");
}

TEST_CASE("Format_WhenTheTemplateHasThePlaceholderTwice_ReplacesBoth")
{
    const std::string status =
        QuickQueryStatus::Format("<TABLE> and <TABLE>", QuickQueryStatus::Subject{"dual"});

    CHECK(status == "dual and dual");
}

TEST_CASE("Format_WhenTheSubjectContainsThePlaceholder_KeepsItAsWritten")
{
    const std::string status = QuickQueryStatus::Format("from <TABLE>", QuickQueryStatus::Subject{"<TABLE>"});

    CHECK(status == "from <TABLE>");
}
