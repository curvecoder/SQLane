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
#include "HealthCheck/HealthReportWriter.h"
#include "HealthCheck/NameMasker.h"
#include "HealthCheck/QuickChecks.h"
#include "App/SQLTools.h"
#include "HealthCheck/ReportDocument.h"
#include "HealthCheck/Thresholds.h"
#include "MetaDictionary/OciDictionarySession.h"
#include "Threading/TaskQueue.h"

#include <sstream>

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
    std::filesystem::path m_target;
    ReportScope::Scope m_scope;
    Thresholds m_thresholds;

    // Built in the foreground: the settings are read here, never from the background thread.
    HealthReportTask(const ReportScope::Scope& scope, const std::filesystem::path& target)
        : Threading::Task("Database health report", 0),
          m_target(target),
          m_scope(scope)
    {
        const SQLToolsSettings& settings = GetSQLToolsSettings();
        Thresholds thresholds;
        thresholds.tablespaceWarningPercent = settings.GetAdminTablespaceWarningPercent();
        thresholds.tablespaceCriticalPercent = settings.GetAdminTablespaceCriticalPercent();
        thresholds.passwordExpiryWarningDays = settings.GetAdminPasswordExpiryWarningDays();
        m_thresholds = UsableThresholds(thresholds);
    }

    void DoInBackground(OciConnect& connect) override
    {
        ActivePrimeExecutionOnOff onOff;

        OraMetaDict::OciDictionarySession session(connect);
        ReportStart start = StartReport(session, L"health");
        start.context.mode = CheckMode::Quick;
        start.context.scope = ReportScope::DescribeScope(m_scope);
        m_fileStem = start.fileStem;
        m_database = start.context.database;

        const std::vector<CheckResult> results = RunChecks(session, MakeQuickChecks(m_scope), m_thresholds);

        // The report stays on this computer, so the names are kept; masking is for a report that is shared.
        NameMasker reportNames(false);
        std::ostringstream markdown;
        WriteHealthReport(markdown, start.context, results, m_thresholds, reportNames);
        m_markdown = markdown.str();

        NameMasker measureNames(false);
        std::ostringstream measures;
        WriteHealthMeasures(measures, start.context, results, measureNames);
        m_measures = measures.str();
    }

    void ReturnInForeground() override
    {
        // Run again, the report keeps the scope it was written with.
        const ReportScope::Scope scope = m_scope;
        SaveAndOpenReport(
            m_database, m_fileStem, m_markdown, m_measures,
            [scope](const std::filesystem::path& target) { SubmitHealthReportTask(scope, target); }, m_target);
    }
};

} // namespace

void SubmitHealthReportTask(const ReportScope::Scope& scope, const std::filesystem::path& target)
{
    Threading::BkgdRequestQueue::Get().Push(Threading::TaskPtr(new HealthReportTask(scope, target)));
}

} // namespace HealthCheck
