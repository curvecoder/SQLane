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
#include "ReportScope/ReportScopeDlg.h"

#include "App/ActivePrimeExecutionNote.h"
#include "App/SQLTools.h"
#include "MetaDictionary/OciDictionarySession.h"
#include "OCI8/ServerVersion.h"
#include "ReportScope/ScopePreview.h"
#include "Text/MyUtf.h"
#include "Threading/TaskQueue.h"

#include <array>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

using ReportScope::Scope;
using ReportScope::ScopeTarget;
using ReportScope::ScopeTexts;

namespace
{
    constexpr UINT WM_SCOPE_PREVIEW = WM_APP + 0x41;
    constexpr UINT_PTR PreviewTimer = 1;
    constexpr UINT PreviewDelayMs = 500;
    constexpr int PreviewLimit = 200;
    const COLORREF ErrorColor = RGB(192, 0, 0);

    enum ItemColumn { NameColumn, TypeColumn };
    enum CountColumn { FieldColumn, PatternColumn, MatchesColumn };

    struct PreviewResult
    {
        std::string error;
        ReportScope::TargetDefinition target;
        ReportScope::ScopePreview preview;
    };

    // The dictionary is read in the background thread; the dialog takes the result back in the foreground, if
    // it is still open.
    struct PreviewTask : Threading::Task
    {
        HWND m_dialog;
        ScopeTarget m_target;
        Scope m_scope;
        PreviewResult m_result;

        PreviewTask (HWND dialog, ScopeTarget target, Scope scope)
            : Threading::Task("Report scope preview", 0),
            m_dialog(dialog), m_target(target), m_scope(std::move(scope))
        {
            SetSilent(true);
        }

        void DoInBackground (OciConnect& connect) override
        {
            // As a report does, so that Stop, which is the Cancel of the application, breaks a long query.
            ActivePrimeExecutionOnOff onOff;

            OraMetaDict::OciDictionarySession session(connect);
            m_result.target = ReportScope::DefineTarget(m_target, session.GetVersion());
            try
            {
                m_result.preview = ReportScope::ReadScopePreview(session, m_result.target, m_scope, PreviewLimit);
            }
            catch (const OCI8::UserCancel&)
            {
                // The user pressed Stop: the dialog says so and stays open, where Refresh reads the preview again.
                m_result.error = "The preview was stopped.";
            }
            catch (const OCI8::Exception& x)
            {
                // A view the account cannot read, or a lost session: the dialog shows the error where the user
                // chooses the scope, rather than a message box over it.
                m_result.error = x.what();
            }
        }

        void ReturnInForeground () override
        {
            Deliver();
        }

        void ReturnErrorInForeground () override
        {
            if (m_result.error.empty())
                m_result.error = GetLastError();
            Deliver();
        }

        void Deliver ()
        {
            if (::IsWindow(m_dialog))
                ::SendMessage(m_dialog, WM_SCOPE_PREVIEW, 0, reinterpret_cast<LPARAM>(&m_result));
        }
    };

    std::string Joined (const std::vector<std::string>& values)
    {
        std::string text;
        for (const auto& value : values)
            text += (text.empty() ? "" : ",") + value;
        return text;
    }

    std::vector<std::string> Split (const std::string& text)
    {
        std::vector<std::string> values;
        std::string value;
        for (const char c : text + ",")
        {
            if (c != ',')
            {
                value += c;
                continue;
            }
            if (!value.empty())
                values.push_back(value);
            value.clear();
        }
        return values;
    }
}

class CReportScopeDlg : public CDialog
{
public:
    CReportScopeDlg (CWnd* parent, ScopeTarget target, const wchar_t* toolKey, const wchar_t* toolName)
        : CDialog(IDD_REPORT_SCOPE, parent),
        m_target(target), m_section(std::wstring(L"ReportScope\\") + toolKey), m_toolName(toolName),
        // Only the columns and the types are read here, and they do not depend on the server version.
        m_definition(ReportScope::DefineTarget(target, OCI8::esvServer19X))
    {
    }

    const Scope& GetScope () const { return m_scope; }

protected:
    BOOL OnInitDialog () override;
    void OnOK () override;

    afx_msg void OnFieldChange ();
    afx_msg void OnTimer (UINT_PTR id);
    afx_msg void OnRefresh ();
    afx_msg void OnStop ();
    afx_msg void OnClear ();
    afx_msg void OnDestroy ();
    afx_msg LRESULT OnPreview (WPARAM, LPARAM);
    afx_msg HBRUSH OnCtlColor (CDC* dc, CWnd* wnd, UINT ctlColor);
    afx_msg void OnCountsCustomDraw (NMHDR*, LRESULT*);
    DECLARE_MESSAGE_MAP()

private:
    struct Field
    {
        int id;
        const wchar_t* entry;
        std::string ScopeTexts::* text;
    };
    static const std::array<Field, 4> s_fields;

    ScopeTexts ReadFields ();
    void LoadFields ();
    void SaveFields ();
    void EnableFields ();
    void StartPreview ();
    void ShowPreview (const PreviewResult& result);
    void ShowError (const std::string& error);
    std::wstring OwnerLabel () const;

    ScopeTarget m_target;
    std::wstring m_section;
    std::wstring m_toolName;
    ReportScope::TargetDefinition m_definition;
    Scope m_scope;
    CCheckListBox m_types;
    CListCtrl m_items;
    CListCtrl m_counts;
    std::vector<int> m_countValues;
    bool m_running = false;
    bool m_pending = false;
};

const std::array<CReportScopeDlg::Field, 4> CReportScopeDlg::s_fields {{
    { IDC_RS_SCHEMAS, L"Schemas", &ScopeTexts::schemas },
    { IDC_RS_TABLESPACES, L"Tablespaces", &ScopeTexts::tablespaces },
    { IDC_RS_OBJECTS, L"Objects", &ScopeTexts::objects },
    { IDC_RS_EXCLUDED, L"Excluded", &ScopeTexts::excludedObjects },
}};

BEGIN_MESSAGE_MAP(CReportScopeDlg, CDialog)
    ON_EN_CHANGE(IDC_RS_SCHEMAS, OnFieldChange)
    ON_EN_CHANGE(IDC_RS_TABLESPACES, OnFieldChange)
    ON_EN_CHANGE(IDC_RS_OBJECTS, OnFieldChange)
    ON_EN_CHANGE(IDC_RS_EXCLUDED, OnFieldChange)
    ON_CLBN_CHKCHANGE(IDC_RS_TYPES, OnFieldChange)
    ON_WM_TIMER()
    ON_BN_CLICKED(IDC_RS_REFRESH, OnRefresh)
    ON_BN_CLICKED(IDC_RS_STOP, OnStop)
    ON_BN_CLICKED(IDC_RS_CLEAR, OnClear)
    ON_WM_DESTROY()
    ON_MESSAGE(WM_SCOPE_PREVIEW, OnPreview)
    ON_WM_CTLCOLOR()
    ON_NOTIFY(NM_CUSTOMDRAW, IDC_RS_COUNTS, OnCountsCustomDraw)
END_MESSAGE_MAP()

BOOL CReportScopeDlg::OnInitDialog ()
{
    CDialog::OnInitDialog();

    SetWindowText((L"Report Scope - " + m_toolName).c_str());
    SetDlgItemText(IDC_RS_SCHEMAS_LABEL, (L"&" + OwnerLabel() + L":").c_str());

    m_types.SubclassDlgItem(IDC_RS_TYPES, this);
    for (const auto& type : m_definition.types)
        m_types.AddString(Text::wstr(type).c_str());

    m_items.SubclassDlgItem(IDC_RS_ITEMS, this);
    m_items.SetExtendedStyle(m_items.GetExtendedStyle() | LVS_EX_FULLROWSELECT | LVS_EX_LABELTIP);
    m_counts.SubclassDlgItem(IDC_RS_COUNTS, this);
    m_counts.SetExtendedStyle(m_counts.GetExtendedStyle() | LVS_EX_FULLROWSELECT | LVS_EX_LABELTIP);

    CRect rect;
    m_items.GetClientRect(rect);
    int width = rect.Width() - GetSystemMetrics(SM_CXVSCROLL);
    m_items.InsertColumn(NameColumn, L"Name", LVCFMT_LEFT, width * 65 / 100);
    m_items.InsertColumn(TypeColumn, L"Type", LVCFMT_LEFT, width - width * 65 / 100);
    m_counts.GetClientRect(rect);
    width = rect.Width() - GetSystemMetrics(SM_CXVSCROLL);
    m_counts.InsertColumn(FieldColumn, L"Field", LVCFMT_LEFT, width * 30 / 100);
    m_counts.InsertColumn(PatternColumn, L"Pattern", LVCFMT_LEFT, width * 45 / 100);
    m_counts.InsertColumn(MatchesColumn, L"Matches", LVCFMT_RIGHT, width - width * 75 / 100);

    LoadFields();
    EnableFields();
    StartPreview();
    return TRUE;
}

std::wstring CReportScopeDlg::OwnerLabel () const
{
    switch (m_target)
    {
    case ScopeTarget::Accounts: return L"Accounts";
    case ScopeTarget::Sessions: return L"Users";
    default:                    return L"Schemas";
    }
}

ScopeTexts CReportScopeDlg::ReadFields ()
{
    ScopeTexts texts;
    for (const Field& field : s_fields)
    {
        CString text;
        GetDlgItemText(field.id, text);
        if (GetDlgItem(field.id)->IsWindowEnabled())
            texts.*field.text = Text::str(text);
    }
    for (int index = 0; index < m_types.GetCount(); ++index)
    {
        if (m_types.GetCheck(index) != BST_CHECKED)
            continue;
        CString type;
        m_types.GetText(index, type);
        texts.objectTypes.push_back(Text::str(type));
    }
    return texts;
}

void CReportScopeDlg::LoadFields ()
{
    CWinApp* app = AfxGetApp();
    for (const Field& field : s_fields)
        SetDlgItemText(field.id, app->GetProfileString(m_section.c_str(), field.entry));

    const std::vector<std::string> types = Split(Text::str(app->GetProfileString(m_section.c_str(), L"Types")));
    for (const auto& type : types)
    {
        const int index = m_types.FindStringExact(-1, Text::wstr(type).c_str());
        if (index != LB_ERR)
            m_types.SetCheck(index, BST_CHECKED);
    }
}

void CReportScopeDlg::SaveFields ()
{
    CWinApp* app = AfxGetApp();
    const ScopeTexts texts = ReadFields();
    for (const Field& field : s_fields)
        app->WriteProfileString(m_section.c_str(), field.entry, Text::wstr(texts.*field.text).c_str());
    app->WriteProfileString(m_section.c_str(), L"Types", Text::wstr(Joined(texts.objectTypes)).c_str());
}

// A field the report has no column for stays visible, grayed, so that the dialog keeps one layout for every
// report; what it holds is neither read nor kept.
void CReportScopeDlg::EnableFields ()
{
    const ReportScope::ScopeColumns& columns = m_definition.columns;
    const std::array<std::pair<std::array<int, 2>, bool>, 5> controls {{
        { { IDC_RS_SCHEMAS_LABEL, IDC_RS_SCHEMAS }, !columns.owner.empty() },
        { { IDC_RS_TABLESPACES_LABEL, IDC_RS_TABLESPACES }, !columns.tablespace.empty() },
        { { IDC_RS_OBJECTS_LABEL, IDC_RS_OBJECTS }, !columns.name.empty() },
        { { IDC_RS_EXCLUDED_LABEL, IDC_RS_EXCLUDED }, !columns.name.empty() },
        { { IDC_RS_TYPES_LABEL, IDC_RS_TYPES }, !m_definition.types.empty() },
    }};
    for (const auto& [ids, enabled] : controls)
    {
        for (const int id : ids)
            GetDlgItem(id)->EnableWindow(enabled);
    }
}

void CReportScopeDlg::OnFieldChange ()
{
    KillTimer(PreviewTimer);
    SetTimer(PreviewTimer, PreviewDelayMs, nullptr);
}

void CReportScopeDlg::OnTimer (UINT_PTR id)
{
    if (id != PreviewTimer)
    {
        CDialog::OnTimer(id);
        return;
    }
    KillTimer(PreviewTimer);
    StartPreview();
}

void CReportScopeDlg::OnRefresh ()
{
    KillTimer(PreviewTimer);
    StartPreview();
}

void CReportScopeDlg::OnStop ()
{
    theApp.DoCancel(true);
}

void CReportScopeDlg::OnClear ()
{
    for (const Field& field : s_fields)
        SetDlgItemText(field.id, L"");
    for (int index = 0; index < m_types.GetCount(); ++index)
        m_types.SetCheck(index, BST_UNCHECKED);
    OnFieldChange();
}

void CReportScopeDlg::OnDestroy ()
{
    KillTimer(PreviewTimer);
    CDialog::OnDestroy();
}

void CReportScopeDlg::ShowError (const std::string& error)
{
    SetDlgItemText(IDC_RS_ERROR, Text::wstr(error).c_str());
    GetDlgItem(IDOK)->EnableWindow(error.empty());
}

// One preview at a time: a change made while one runs is read once it ends, so that typing does not queue a
// query per key.
void CReportScopeDlg::StartPreview ()
{
    const ReportScope::ScopeReading reading = ReportScope::ReadScopeTexts(ReadFields());
    ShowError(reading.error);
    if (!reading.error.empty())
        return;
    if (!theApp.GetConnectOpen())
    {
        SetDlgItemText(IDC_RS_SUMMARY, L"Not connected: the preview reads the database.");
        return;
    }
    if (m_running)
    {
        m_pending = true;
        return;
    }
    m_running = true;
    GetDlgItem(IDC_RS_STOP)->EnableWindow(TRUE);
    SetDlgItemText(IDC_RS_SUMMARY, L"Reading the preview...");
    Threading::BkgdRequestQueue::Get().Push(
        Threading::TaskPtr(new PreviewTask(m_hWnd, m_target, reading.scope)));
}

LRESULT CReportScopeDlg::OnPreview (WPARAM, LPARAM lParam)
{
    m_running = false;
    GetDlgItem(IDC_RS_STOP)->EnableWindow(FALSE);
    if (m_pending)
    {
        m_pending = false;
        StartPreview();
        return 0;
    }
    ShowPreview(*reinterpret_cast<const PreviewResult*>(lParam));
    return 0;
}

void CReportScopeDlg::ShowPreview (const PreviewResult& result)
{
    if (!result.error.empty())
    {
        SetDlgItemText(IDC_RS_SUMMARY, Text::wstr("The preview failed: " + result.error).c_str());
        return;
    }
    SetDlgItemText(IDC_RS_SUMMARY,
                   Text::wstr(ReportScope::PreviewSummary(result.preview, result.target)).c_str());

    m_items.SetRedraw(FALSE);
    m_items.DeleteAllItems();
    for (int index = 0; index < static_cast<int>(result.preview.items.size()); ++index)
    {
        const auto& item = result.preview.items.at(index);
        m_items.InsertItem(index, Text::wstr(item.name).c_str());
        m_items.SetItemText(index, TypeColumn, Text::wstr(item.type).c_str());
    }
    m_items.SetRedraw(TRUE);

    m_counts.SetRedraw(FALSE);
    m_counts.DeleteAllItems();
    m_countValues.clear();
    for (int index = 0; index < static_cast<int>(result.preview.counts.size()); ++index)
    {
        const auto& count = result.preview.counts.at(index);
        const std::wstring field = count.field == "Schemas" ? OwnerLabel() : Text::wstr(count.field);
        m_counts.InsertItem(index, field.c_str());
        m_counts.SetItemText(index, PatternColumn, Text::wstr(count.pattern).c_str());
        m_counts.SetItemText(index, MatchesColumn, std::to_wstring(count.count).c_str());
        m_countValues.push_back(count.count);
    }
    m_counts.SetRedraw(TRUE);
}

// A pattern that matches nothing is most often a typing error: its row is red.
void CReportScopeDlg::OnCountsCustomDraw (NMHDR* header, LRESULT* result)
{
    auto* draw = reinterpret_cast<NMLVCUSTOMDRAW*>(header);
    *result = CDRF_DODEFAULT;
    if (draw->nmcd.dwDrawStage == CDDS_PREPAINT)
    {
        *result = CDRF_NOTIFYITEMDRAW;
        return;
    }
    if (draw->nmcd.dwDrawStage != CDDS_ITEMPREPAINT)
        return;
    const auto item = static_cast<std::size_t>(draw->nmcd.dwItemSpec);
    if (item < m_countValues.size() && m_countValues.at(item) == 0)
        draw->clrText = ErrorColor;
}

HBRUSH CReportScopeDlg::OnCtlColor (CDC* dc, CWnd* wnd, UINT ctlColor)
{
    HBRUSH brush = CDialog::OnCtlColor(dc, wnd, ctlColor);
    if (wnd->GetDlgCtrlID() == IDC_RS_ERROR)
        dc->SetTextColor(ErrorColor);
    return brush;
}

void CReportScopeDlg::OnOK ()
{
    const ReportScope::ScopeReading reading = ReportScope::ReadScopeTexts(ReadFields());
    ShowError(reading.error);
    if (!reading.error.empty())
        return;
    SaveFields();
    m_scope = reading.scope;
    CDialog::OnOK();
}

namespace ReportScope {

bool AskReportScope (CWnd* parent, ScopeTarget target, const wchar_t* toolKey, const wchar_t* toolName,
                     Scope& scope)
{
    CReportScopeDlg dialog(parent, target, toolKey, toolName);
    if (dialog.DoModal() != IDOK)
        return false;
    scope = dialog.GetScope();
    return true;
}

} // namespace ReportScope
