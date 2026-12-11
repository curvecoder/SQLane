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
#include "resource.h"
#include "DatabaseBrowser/CompilationErrorsDlg.h"

#include "Platform/ClipboardTransfer.h"
#include "Text/MyUtf.h"

#include <algorithm>
#include <string>
#include <utility>

namespace
{
    // Shown for an invalid object without a recorded error: Oracle invalidated it when an object it depends on
    // changed, and records the reason only once it compiles it again.
    const char kNoRecordedError[] =
        "Oracle recorded no error. Compile the objects it depends on, then compile it again.";

    enum Column { ObjectColumn, PlaceColumn, MessageColumn };

    std::string ObjectText (const SchemaTools::CompiledObject& object, const std::string& type)
    {
        return type + " " + object.owner + "." + object.name;
    }

    // A message of ALL_ERRORS may span lines; a list row shows one.
    std::string OneLine (std::string text)
    {
        std::replace(text.begin(), text.end(), '\n', ' ');
        text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
        return text;
    }
}

BEGIN_MESSAGE_MAP(CCompilationErrorsDlg, CDialog)
    ON_BN_CLICKED(IDC_CE_COPY, OnCopy)
    ON_NOTIFY(NM_DBLCLK, IDC_CE_LIST, OnListDblClick)
    ON_NOTIFY(LVN_ITEMCHANGED, IDC_CE_LIST, OnListItemChanged)
END_MESSAGE_MAP()

CCompilationErrorsDlg::CCompilationErrorsDlg (std::vector<SchemaTools::CompilationOutcome> outcomes, CWnd* parent)
    : CDialog(IDD_COMPILATION_ERRORS, parent),
    m_outcomes(std::move(outcomes))
{
    for (const auto& outcome : m_outcomes)
    {
        if (outcome.valid)
            continue;
        if (outcome.errors.empty())
            m_rows.push_back(Row{ &outcome, std::nullopt });
        for (const auto& error : outcome.errors)
            m_rows.push_back(Row{ &outcome, error });
    }
}

BOOL CCompilationErrorsDlg::OnInitDialog ()
{
    CDialog::OnInitDialog();

    SetDlgItemText(IDC_CE_SUMMARY, Text::wstr(SchemaTools::SummarizeOutcomes(m_outcomes)).c_str());

    m_list.SubclassDlgItem(IDC_CE_LIST, this);
    m_list.SetExtendedStyle(m_list.GetExtendedStyle() | LVS_EX_FULLROWSELECT | LVS_EX_LABELTIP);

    CRect rect;
    m_list.GetClientRect(rect);
    const int width = rect.Width() - GetSystemMetrics(SM_CXVSCROLL);
    m_list.InsertColumn(ObjectColumn, L"Object", LVCFMT_LEFT, width * 30 / 100);
    m_list.InsertColumn(PlaceColumn, L"Place", LVCFMT_LEFT, width * 17 / 100);
    m_list.InsertColumn(MessageColumn, L"Message", LVCFMT_LEFT, width - width * 30 / 100 - width * 17 / 100);

    FillList();
    GetDlgItem(IDOK)->EnableWindow(SelectedRow().has_value());
    return TRUE;
}

void CCompilationErrorsDlg::FillList ()
{
    for (int index = 0; index < static_cast<int>(m_rows.size()); ++index)
    {
        const Row& row = m_rows[index];
        const std::string type = row.error ? row.error->type : row.outcome->object.type;
        m_list.InsertItem(index, Text::wstr(ObjectText(row.outcome->object, type)).c_str());
        m_list.SetItemText(index, PlaceColumn,
                           Text::wstr(row.error ? SchemaTools::ErrorPlace(*row.error) : std::string()).c_str());
        m_list.SetItemText(index, MessageColumn,
                           Text::wstr(row.error ? OneLine(row.error->text) : std::string(kNoRecordedError)).c_str());
    }
    if (!m_rows.empty())
        m_list.SetItemState(0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
}

std::optional<int> CCompilationErrorsDlg::SelectedRow () const
{
    const int item = m_list.GetNextItem(-1, LVNI_SELECTED);
    if (item < 0)
        return std::nullopt;
    return item;
}

void CCompilationErrorsDlg::OnListItemChanged (NMHDR*, LRESULT* result)
{
    *result = 0;
    GetDlgItem(IDOK)->EnableWindow(SelectedRow().has_value());
}

void CCompilationErrorsDlg::OnListDblClick (NMHDR*, LRESULT* result)
{
    *result = 0;
    OnOK();
}

// Load DDL.
void CCompilationErrorsDlg::OnOK ()
{
    const std::optional<int> row = SelectedRow();
    if (!row)
        return;
    m_objectToLoad = m_rows[*row].outcome->object;
    CDialog::OnOK();
}

void CCompilationErrorsDlg::OnCopy ()
{
    std::string text = SchemaTools::SummarizeOutcomes(m_outcomes) + "\r\n";
    for (const Row& row : m_rows)
    {
        const std::string type = row.error ? row.error->type : row.outcome->object.type;
        text += ObjectText(row.outcome->object, type);
        if (row.error)
        {
            const std::string place = SchemaTools::ErrorPlace(*row.error);
            text += (place.empty() ? std::string() : ", " + place) + ": " + OneLine(row.error->text);
        }
        else
        {
            text += std::string(": ") + kNoRecordedError;
        }
        text += "\r\n";
    }
    Platform::AppCopyTextToClipboard(CString(Text::wstr(text).c_str()));
}
