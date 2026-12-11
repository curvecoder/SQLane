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

#include "SpaceTools/ReclaimScriptTask.h"

#include "App/ActivePrimeExecutionNote.h"
#include "App/SQLTools.h"
#include "HealthCheck/Finding.h"
#include "HealthCheck/ReportDocument.h"
#include "MetaDictionary/OciDictionarySession.h"
#include "SpaceTools/ReclaimScriptWriter.h"
#include "SpaceTools/ReclaimableSpace.h"
#include "Threading/TaskQueue.h"

#include <sstream>

namespace SpaceTools {

namespace {

// The dictionary is read in the background thread; the script is written and opened in the foreground, where
// a failure can be shown and the editor can take the document.
struct ReclaimScriptTask : Threading::Task {
    HealthCheck::CheckMode m_mode;
    std::string m_database;
    std::string m_sql;
    std::wstring m_fileStem;
    ReclaimLimits m_limits;
    ReportScope::Scope m_scope;

    // Built in the foreground: the settings are read here, never from the background thread.
    ReclaimScriptTask(HealthCheck::CheckMode mode, const ReportScope::Scope& scope)
        : Threading::Task("Reclaimable space script", 0), m_mode(mode), m_scope(scope)
    {
        const SQLToolsSettings& settings = GetSQLToolsSettings();
        ReclaimSettings limits;
        limits.minimumSegmentMegabytes = settings.GetAdminReclaimMinimumSegmentMegabytes();
        limits.minimumReclaimablePercent = settings.GetAdminReclaimMinimumPercent();
        limits.minimumFileGainMegabytes = settings.GetAdminReclaimMinimumFileGainMegabytes();
        m_limits = ReclaimLimitsFromSettings(limits);
    }

    void DoInBackground(OciConnect& connect) override
    {
        ActivePrimeExecutionOnOff onOff;

        OraMetaDict::OciDictionarySession session(connect);
        const HealthCheck::ReportStart start = HealthCheck::StartReport(session, L"reclaim");
        m_fileStem = start.fileStem;
        m_database = start.context.database;

        HealthCheck::ReportContext context = start.context;
        context.scope = ReportScope::DescribeScope(m_scope);
        std::ostringstream sql;
        WriteReclaimScript(sql, context, ReadReclaimableSpace(session, m_mode, m_limits, m_scope), m_limits);
        m_sql = sql.str();
    }

    void ReturnInForeground() override { HealthCheck::SaveAndOpenScript(m_database, m_fileStem, m_sql); }
};

} // namespace

void SubmitReclaimScriptTask(const ReportScope::Scope& scope)
{
    const int answer =
        AfxMessageBox(L"Measure the segments exactly with DBMS_SPACE?\n\n"
                      L"Yes: full mode, tables and indexes, slower on a large database.\n"
                      L"No: quick mode, tables only, estimated from their optimizer statistics.",
                      MB_YESNOCANCEL | MB_ICONQUESTION);
    if (answer == IDCANCEL)
        return;

    const HealthCheck::CheckMode mode =
        answer == IDYES ? HealthCheck::CheckMode::Full : HealthCheck::CheckMode::Quick;
    Threading::BkgdRequestQueue::Get().Push(Threading::TaskPtr(new ReclaimScriptTask(mode, scope)));
}

} // namespace SpaceTools
