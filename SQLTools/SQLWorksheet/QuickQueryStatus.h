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

#pragma once

#include <string>
#include <string_view>

// The status bar text of a quick query (F11, Ctrl+F11). No MFC, so it is tested offline;
// CPLSWorksheetDoc::DoSqlQuickQuery passes it to the background task, which shows it with the result.
namespace QuickQueryStatus {

// The object the query reads, as the worksheet resolved it: a name, a subquery or the selected text. A
// type of its own, so that it cannot be passed where the message template is expected.
struct Subject {
    std::string_view text;
};

// `messageTemplate` with each <TABLE> replaced by the subject. The status bar has one line, so the subject
// is written on one: each run of blanks and line breaks becomes a single space, and those at either end
// are dropped.
std::string Format(std::string_view messageTemplate, const Subject& subject);

} // namespace QuickQueryStatus
