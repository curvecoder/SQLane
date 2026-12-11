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
#include "SessionTools/SessionScriptTasks.h"

#include "App/ActivePrimeExecutionNote.h"
#include "HealthCheck/ReportDocument.h"
#include "MetaDictionary/OciDictionarySession.h"
#include "SessionTools/BlockingSessions.h"
#include "SessionTools/UserSessions.h"
#include "Threading/TaskQueue.h"

#include <functional>
#include <sstream>

namespace SessionTools {

namespace {

using ScriptWriter = std::function<void(std::ostream&, const HealthCheck::ReportContext&,
                                        OraMetaDict::DictionarySession&)>;

// The dynamic views are read in the background thread; the script is written and opened in the foreground,
// where a failure can be shown and the editor can take the document.
struct SessionScriptTask : Threading::Task
{
    const wchar_t* m_filePrefix;
    ScriptWriter m_writer;
    std::string m_database;
    std::string m_sql;
    std::wstring m_fileStem;

    SessionScriptTask(const char* name, const wchar_t* filePrefix, ScriptWriter writer)
        : Threading::Task(name, 0),
          m_filePrefix(filePrefix),
          m_writer(std::move(writer))
    {
    }

    void DoInBackground(OciConnect& connect) override
    {
        ActivePrimeExecutionOnOff onOff;

        OraMetaDict::OciDictionarySession session(connect);
        const HealthCheck::ReportStart start = HealthCheck::StartReport(session, m_filePrefix);
        m_fileStem = start.fileStem;
        m_database = start.context.database;

        std::ostringstream sql;
        m_writer(sql, start.context, session);
        m_sql = sql.str();
    }

    void ReturnInForeground() override
    {
        HealthCheck::SaveAndOpenScript(m_database, m_fileStem, m_sql);
    }
};

} // namespace

void SubmitSessionsScriptTask(const ReportScope::Scope& scope)
{
    Threading::BkgdRequestQueue::Get().Push(Threading::TaskPtr(new SessionScriptTask(
        "Sessions script", L"sessions",
        [scope](std::ostream& out, const HealthCheck::ReportContext& context,
                OraMetaDict::DictionarySession& session) {
            HealthCheck::ReportContext scoped = context;
            scoped.scope = ReportScope::DescribeScope(scope);
            WriteSessionsScript(out, scoped, ReadUserSessions(session, scope));
        })));
}

void SubmitBlockingScriptTask()
{
    Threading::BkgdRequestQueue::Get().Push(Threading::TaskPtr(new SessionScriptTask(
        "Blocking sessions script", L"blocking",
        [](std::ostream& out, const HealthCheck::ReportContext& context, OraMetaDict::DictionarySession& session) {
            WriteBlockingScript(out, context, ReadBlockingSessions(session));
        })));
}

} // namespace SessionTools
