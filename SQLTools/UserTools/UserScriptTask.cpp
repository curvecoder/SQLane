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
#include "UserTools/UserScriptTask.h"

#include "App/ActivePrimeExecutionNote.h"
#include "HealthCheck/ReportDocument.h"
#include "MetaDictionary/OciDictionarySession.h"
#include "Threading/TaskQueue.h"
#include "UserTools/UserScript.h"

#include <sstream>

namespace UserTools {

namespace {

// The dictionary is read in the background thread; the script is written and opened in the foreground, where
// a failure can be shown and the editor can take the document.
struct UserScriptTask : Threading::Task
{
    std::string m_database;
    std::string m_sql;
    std::wstring m_fileStem;
    ReportScope::Scope m_scope;

    explicit UserScriptTask(const ReportScope::Scope& scope)
        : Threading::Task("Users script", 0),
          m_scope(scope)
    {
    }

    void DoInBackground(OciConnect& connect) override
    {
        ActivePrimeExecutionOnOff onOff;

        OraMetaDict::OciDictionarySession session(connect);
        const HealthCheck::ReportStart start = HealthCheck::StartReport(session, L"users");
        m_fileStem = start.fileStem;
        m_database = start.context.database;

        HealthCheck::ReportContext context = start.context;
        context.scope = ReportScope::DescribeScope(m_scope);
        std::ostringstream sql;
        WriteUserScript(sql, context, ReadUserSetup(session, m_scope));
        m_sql = sql.str();
    }

    void ReturnInForeground() override
    {
        HealthCheck::SaveAndOpenScript(m_database, m_fileStem, m_sql);
    }
};

} // namespace

void SubmitUserScriptTask(const ReportScope::Scope& scope)
{
    Threading::BkgdRequestQueue::Get().Push(Threading::TaskPtr(new UserScriptTask(scope)));
}

} // namespace UserTools
