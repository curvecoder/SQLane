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
#include "SpaceTools/SpaceUsageReportTask.h"

#include "App/ActivePrimeExecutionNote.h"
#include "HealthCheck/ReportDocument.h"
#include "MetaDictionary/OciDictionarySession.h"
#include "SpaceTools/SpaceUsage.h"
#include "SpaceTools/SpaceUsageReportWriter.h"
#include "Threading/TaskQueue.h"

#include <sstream>

namespace SpaceTools {

namespace {

// The dictionary is read in the background thread; the report is written and opened in the foreground, where
// a failure can be shown and the editor can take the document.
struct SpaceUsageReportTask : Threading::Task
{
    std::string m_database;
    std::string m_markdown;
    std::wstring m_fileStem;
    std::filesystem::path m_target;

    explicit SpaceUsageReportTask(const std::filesystem::path& target)
        : Threading::Task("Space usage report", 0),
          m_target(target)
    {
    }

    void DoInBackground(OciConnect& connect) override
    {
        ActivePrimeExecutionOnOff onOff;

        OraMetaDict::OciDictionarySession session(connect);
        const HealthCheck::ReportStart start = HealthCheck::StartReport(session, L"space");
        m_fileStem = start.fileStem;
        m_database = start.context.database;

        std::ostringstream markdown;
        WriteSpaceUsageReport(markdown, start.context, ReadSpaceUsage(session, DefaultLargestSegments));
        m_markdown = markdown.str();
    }

    void ReturnInForeground() override
    {
        HealthCheck::SaveAndOpenReport(m_database, m_fileStem, m_markdown, std::string(),
                                       &SubmitSpaceUsageReportTask, m_target);
    }
};

} // namespace

void SubmitSpaceUsageReportTask(const std::filesystem::path& target)
{
    Threading::BkgdRequestQueue::Get().Push(Threading::TaskPtr(new SpaceUsageReportTask(target)));
}

} // namespace SpaceTools
