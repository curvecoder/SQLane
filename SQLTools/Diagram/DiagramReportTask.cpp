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
#include "Diagram/DiagramReportTask.h"

#include "App/ActivePrimeExecutionNote.h"
#include "Diagram/DiagramReportWriter.h"
#include "Diagram/SchemaDiagram.h"
#include "HealthCheck/ReportDocument.h"
#include "HealthCheck/ReportLocation.h"
#include "MetaDictionary/OciDictionarySession.h"
#include "Text/MyUtf.h"
#include "Threading/TaskQueue.h"

#include <sstream>

namespace Diagram {

namespace {

// Past this many tables a diagram of the whole schema is no longer read: Mermaid lays it out in a tangle, and
// slowly. The most linked tables are kept, and the others are listed below the diagram.
const std::size_t SchemaTableLimit = 60;

// The dictionary is read in the background thread; the report is written and opened in the foreground, where
// a failure can be shown and the editor can take the document.
struct DiagramReportTask : Threading::Task
{
    std::string m_owner;
    std::vector<std::string> m_tables;
    std::string m_database;
    std::string m_markdown;
    std::wstring m_fileStem;
    std::filesystem::path m_target;

    DiagramReportTask (const std::string& owner, const std::vector<std::string>& tables,
                       const std::filesystem::path& target)
        : Threading::Task(tables.empty() ? "Schema diagram" : "Table diagram", 0),
          m_owner(owner),
          m_tables(tables),
          m_target(target)
    {
    }

    // "diagram-<schema>" or "diagram-<schema>-<table>": a refresh finds the last diagram of the same subject.
    std::wstring FilePrefix () const
    {
        std::string prefix = "diagram-" + HealthCheck::ReportFolderName(m_owner);
        if (m_tables.size() == 1)
            prefix += "-" + HealthCheck::ReportFolderName(m_tables.front());
        else if (!m_tables.empty())
            prefix += "-tables";
        return Text::wstr(prefix);
    }

    std::string Subject () const
    {
        if (m_tables.empty())
            return "schema " + m_owner;
        if (m_tables.size() == 1)
            return m_owner + "." + m_tables.front() + " and its neighbours";
        return std::to_string(m_tables.size()) + " tables of " + m_owner + " and their neighbours";
    }

    void DoInBackground (OciConnect& connect) override
    {
        ActivePrimeExecutionOnOff onOff;

        OraMetaDict::OciDictionarySession session(connect);
        if (m_owner.empty())
            m_owner = ReadCurrentSchema(session);

        const std::wstring prefix = FilePrefix();
        const HealthCheck::ReportStart start = HealthCheck::StartReport(session, prefix.c_str());
        m_fileStem = start.fileStem;
        m_database = start.context.database;

        const DiagramContent content = m_tables.empty()
            ? ReadSchemaDiagram(session, m_owner, SchemaTableLimit)
            : ReadNeighboursDiagram(session, m_owner, m_tables);
        std::ostringstream markdown;
        WriteDiagramReport(markdown, start.context, Subject(), content);
        m_markdown = markdown.str();
    }

    void ReturnInForeground () override
    {
        // Run again, the schema diagram draws the schema it drew, even if the current schema has changed since.
        const std::string owner = m_owner;
        const std::vector<std::string> tables = m_tables;
        HealthCheck::SaveAndOpenReport(m_database, m_fileStem, m_markdown, std::string(),
                                       [owner, tables](const std::filesystem::path& target)
                                       { SubmitTableDiagramTask(owner, tables, target); },
                                       m_target);
    }
};

} // namespace

void SubmitSchemaDiagramTask (const std::string& owner)
{
    Threading::BkgdRequestQueue::Get().Push(
        Threading::TaskPtr(new DiagramReportTask(owner, {}, std::filesystem::path())));
}

void SubmitTableDiagramTask (const std::string& owner, const std::vector<std::string>& tables,
                             const std::filesystem::path& target)
{
    Threading::BkgdRequestQueue::Get().Push(Threading::TaskPtr(new DiagramReportTask(owner, tables, target)));
}

} // namespace Diagram
