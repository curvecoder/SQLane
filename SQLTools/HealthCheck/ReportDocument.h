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

// What the administration reports share in the application: when a report starts and where it goes. Taken
// out of the health report task on 2026-12-07 when the space usage report came to need the same.

#pragma once

#include "HealthCheck/HealthReportWriter.h"
#include "MetaDictionary/DictionarySession.h"

#include <filesystem>
#include <functional>
#include <string>

namespace HealthCheck {

// The name of the report files without extension ("<prefix>-YYYYmmdd-HHMMSS") and the context of the report,
// taken at the same moment so that the name of the files and the header of the report agree.
struct ReportStart
{
    std::wstring fileStem;
    ReportContext context;
};

// Reads the identity of the database and the time; to be called in the background, where the session is.
ReportStart StartReport(OraMetaDict::DictionarySession& session, const wchar_t* filePrefix);

// Writes the report, and its measures unless they are empty, under Reports\<database> in the settings folder,
// then opens the report in an editor tab. When a report of the same kind is already there, the user chooses to
// refresh the last one, to write a new one, or to keep neither. A file that cannot be written is shown to the user. To be called in
// the foreground.
void SaveAndOpenReport(const std::string& database, const std::wstring& fileStem, const std::string& markdown,
                       const std::string& measures);

// Runs a report again on the open connection. The target, when not empty, is the report to rewrite in place.
using ReportRerun = std::function<void(const std::filesystem::path& target)>;

// The same, for a report that can be run again: the file written is remembered with the way to run it, until
// SQLane exits. A target in the folder of the database rewrites that file without asking which one.
void SaveAndOpenReport(const std::string& database, const std::wstring& fileStem, const std::string& markdown,
                       const std::string& measures, const ReportRerun& rerun, const std::filesystem::path& target);

// Whether the file is a report written in this run of SQLane, which can then be run again.
bool CanRerunReport(const std::filesystem::path& file);

// Runs the report written to the file again and rewrites it, once connected; tells the user otherwise.
void RerunReport(const std::filesystem::path& file);

// Writes a SQL script under Reports\<database> in the settings folder, then opens it in an editor tab, where
// the user reads it and runs what they choose. A script of the same kind already there is handled as above. To be called in the foreground.
void SaveAndOpenScript(const std::string& database, const std::wstring& fileStem, const std::string& sql);

} // namespace HealthCheck
