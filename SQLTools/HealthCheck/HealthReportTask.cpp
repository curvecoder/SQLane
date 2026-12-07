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
#include "HealthCheck/HealthReportTask.h"

#include "App/ActivePrimeExecutionNote.h"
#include "HealthCheck/CheckRunner.h"
#include "HealthCheck/DatabaseIdentity.h"
#include "HealthCheck/HealthReportWriter.h"
#include "HealthCheck/NameMasker.h"
#include "HealthCheck/QuickChecks.h"
#include "HealthCheck/ReportLocation.h"
#include "HealthCheck/Thresholds.h"
#include "MetaDictionary/OciDictionarySession.h"
#include "OpenEditor/OEDocument.h"
#include "Platform/ConfigFilesLocator.h"
#include "Text/MyUtf.h"
#include "Threading/TaskQueue.h"
#include "VersionInfo.rh"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>

namespace HealthCheck {

namespace {

// The checks read the dictionary in the background thread; the files are written and opened in the
// foreground, where a failure can be shown and the editor can take the document.
struct HealthReportTask : Threading::Task
{
    std::string m_database;
    std::string m_markdown;
    std::string m_measures;
    std::wstring m_fileStem;

    HealthReportTask()
        : Threading::Task("Database health report", 0)
    {
    }

    void DoInBackground(OciConnect& connect) override
    {
        ActivePrimeExecutionOnOff onOff;

        // Taken when the checks start, so that the name of the file and the header of the report agree.
        const CTime now = CTime::GetCurrentTime();
        m_fileStem = static_cast<const wchar_t*>(now.Format(L"health-%Y%m%d-%H%M%S"));

        OraMetaDict::OciDictionarySession session(connect);
        ReportContext context;
        ReadDatabaseIdentity(session, context);
        context.generatedAt = Text::str(static_cast<const wchar_t*>(now.Format(L"%Y-%m-%d %H:%M:%S")));
        context.product = SQLTOOLS_SEMVER_STR;
        context.mode = CheckMode::Quick;
        m_database = context.database;

        const Thresholds thresholds;
        const std::vector<CheckResult> results = RunChecks(session, MakeQuickChecks(), thresholds);

        // The report stays on this computer, so the names are kept; masking is for a report that is shared.
        NameMasker reportNames(false);
        std::ostringstream markdown;
        WriteHealthReport(markdown, context, results, thresholds, reportNames);
        m_markdown = markdown.str();

        NameMasker measureNames(false);
        std::ostringstream measures;
        WriteHealthMeasures(measures, context, results, measureNames);
        m_measures = measures.str();
    }

    void ReturnInForeground() override
    {
        const std::filesystem::path folder = std::filesystem::path(Platform::ConfigFilesLocator::GetBaseFolder())
            / L"Reports" / Text::wstr(ReportFolderName(m_database));

        std::error_code error;
        std::filesystem::create_directories(folder, error);
        if (error)
        {
            showWriteFailure(folder);
            return;
        }

        const std::filesystem::path report = folder / (m_fileStem + L".md");
        const std::filesystem::path measures = folder / (m_fileStem + L".json");
        if (!writeFile(report, m_markdown))
        {
            showWriteFailure(report);
            return;
        }
        // The report is still opened without its measures: they only serve to compare reports later.
        if (!writeFile(measures, m_measures))
            showWriteFailure(measures);

        // No language class knows .md, so the editor would take the default one and colour the report as
        // PL/SQL; "Text" is what the Markdown export of the grid uses for the same reason.
        if (CDocument* document = AfxGetApp()->OpenDocumentFile(report.c_str()))
            if (COEDocument* editorDocument = DYNAMIC_DOWNCAST(COEDocument, document))
                editorDocument->SetClassSetting("Text");
    }

private:
    // Binary, so that the line ends the writer chose reach the file unchanged.
    static bool writeFile(const std::filesystem::path& path, const std::string& text)
    {
        std::ofstream file(path, std::ios::binary);
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
        file.close();
        return !file.fail();
    }

    static void showWriteFailure(const std::filesystem::path& path)
    {
        ::MessageBeep(MB_ICONSTOP);
        AfxMessageBox((L"The health report could not be written to\n\n" + path.wstring()).c_str(), MB_OK | MB_ICONSTOP);
    }
};

} // namespace

void SubmitHealthReportTask()
{
    Threading::BkgdRequestQueue::Get().Push(Threading::TaskPtr(new HealthReportTask));
}

} // namespace HealthCheck
