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

#include "stdafx.h"
#include "HealthCheck/ReportDocument.h"

#include "HealthCheck/DatabaseIdentity.h"
#include "HealthCheck/ReportLocation.h"
#include "Markdown/MarkdownPreviewFrame.h"
#include "OpenEditor/OEDocument.h"
#include "Platform/ConfigFilesLocator.h"
#include "Text/MyUtf.h"
#include "VersionInfo.rh"

#include <filesystem>
#include <fstream>
#include <system_error>

namespace HealthCheck {

namespace {

// Binary, so that the line ends the writer chose reach the file unchanged.
bool WriteReportFile(const std::filesystem::path& path, const std::string& text)
{
    std::ofstream file(path, std::ios::binary);
    file.write(text.data(), static_cast<std::streamsize>(text.size()));
    file.close();
    return !file.fail();
}

void ShowWriteFailure(const std::filesystem::path& path)
{
    ::MessageBeep(MB_ICONSTOP);
    AfxMessageBox((L"The report could not be written to\n\n" + path.wstring()).c_str(), MB_OK | MB_ICONSTOP);
}

// Reports\<database> under the settings folder, created when missing; empty, after telling the user, when it
// cannot be.
std::filesystem::path ReportFolder(const std::string& database)
{
    const std::filesystem::path folder = std::filesystem::path(Platform::ConfigFilesLocator::GetBaseFolder())
        / L"Reports" / Text::wstr(ReportFolderName(database));

    std::error_code error;
    std::filesystem::create_directories(folder, error);
    if (!error)
        return folder;
    ShowWriteFailure(folder);
    return {};
}

} // namespace

ReportStart StartReport(OraMetaDict::DictionarySession& session, const wchar_t* filePrefix)
{
    const CTime now = CTime::GetCurrentTime();
    ReportStart start;
    start.fileStem = filePrefix + std::wstring(static_cast<const wchar_t*>(now.Format(L"-%Y%m%d-%H%M%S")));
    ReadDatabaseIdentity(session, start.context);
    start.context.generatedAt = Text::str(static_cast<const wchar_t*>(now.Format(L"%Y-%m-%d %H:%M:%S")));
    start.context.product = SQLTOOLS_SEMVER_STR;
    return start;
}

void SaveAndOpenReport(const std::string& database, const std::wstring& fileStem, const std::string& markdown,
                       const std::string& measures)
{
    const std::filesystem::path folder = ReportFolder(database);
    if (folder.empty())
        return;

    const std::filesystem::path report = folder / (fileStem + L".md");
    if (!WriteReportFile(report, markdown))
    {
        ShowWriteFailure(report);
        return;
    }
    // The report is still opened without its measures: they only serve to compare reports later.
    const std::filesystem::path measuresFile = folder / (fileStem + L".json");
    if (!measures.empty() && !WriteReportFile(measuresFile, measures))
        ShowWriteFailure(measuresFile);

    // No language class knows .md, so the editor would take the default one and colour the report as PL/SQL;
    // "Text" is what the Markdown export of the grid uses for the same reason.
    if (CDocument* document = AfxGetApp()->OpenDocumentFile(report.c_str()))
        if (COEDocument* editorDocument = DYNAMIC_DOWNCAST(COEDocument, document))
        {
            editorDocument->SetClassSetting("Text");
            // A report is read more than edited: it is shown rendered as well, beside its text.
            ShowMarkdownPreview(*editorDocument);
        }
}

void SaveAndOpenScript(const std::string& database, const std::wstring& fileStem, const std::string& sql)
{
    const std::filesystem::path folder = ReportFolder(database);
    if (folder.empty())
        return;

    const std::filesystem::path script = folder / (fileStem + L".sql");
    if (!WriteReportFile(script, sql))
    {
        ShowWriteFailure(script);
        return;
    }
    AfxGetApp()->OpenDocumentFile(script.c_str());
}

} // namespace HealthCheck
