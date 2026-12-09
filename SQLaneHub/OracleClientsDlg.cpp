#include "stdafx.h"
#include "OracleClientsDlg.h"

#include "LauncherFileReader.h"
#include "ProbeResultDlg.h"
#include "resource.h"

#include "ConnectData/HubProbe.h"
#include "ConnectData/LauncherImport.h"

#include <algorithm>
#include <utility>

using namespace ConnectProfiles;

namespace
{
    constexpr int kFields[] = { IDC_CLIENT_NAME, IDC_CLIENT_BIN, IDC_CLIENT_BIN_BROWSE, IDC_CLIENT_HOME,
                                IDC_CLIENT_TNS, IDC_CLIENT_TNS_BROWSE, IDC_CLIENT_NLS_LANG };
    constexpr wchar_t kNewClientName[] = L"New client";

    std::wstring TextOf(const CWnd& dialog, int id)
    {
        CString text;
        dialog.GetDlgItemText(id, text);
        return std::wstring(text);
    }
}

EditRefusal ReplayClientChanges(HubCatalog& catalog, const std::vector<OracleClientChange>& changes)
{
    for (const OracleClientChange& change : changes)
    {
        EditRefusal refusal = change.remove ? RemoveOracleClient(catalog, change.originalName)
                                            : SaveOracleClient(catalog, change.originalName, change.client);
        if (refusal)
            return refusal;
    }
    return std::nullopt;
}

BEGIN_MESSAGE_MAP(COracleClientsDlg, CDialog)
    ON_NOTIFY(LVN_ITEMCHANGED, IDC_CLIENTS_LIST, &COracleClientsDlg::OnItemChanged)
    ON_CONTROL_RANGE(EN_CHANGE, IDC_CLIENT_NAME, IDC_CLIENT_NLS_LANG, &COracleClientsDlg::OnFieldChange)
    ON_BN_CLICKED(IDC_CLIENTS_ADD, &COracleClientsDlg::OnAdd)
    ON_BN_CLICKED(IDC_CLIENTS_REMOVE, &COracleClientsDlg::OnRemove)
    ON_BN_CLICKED(IDC_CLIENTS_TEST, &COracleClientsDlg::OnTest)
    ON_BN_CLICKED(IDC_CLIENTS_IMPORT, &COracleClientsDlg::OnImport)
    ON_BN_CLICKED(IDC_CLIENT_BIN_BROWSE, &COracleClientsDlg::OnBrowseBin)
    ON_BN_CLICKED(IDC_CLIENT_TNS_BROWSE, &COracleClientsDlg::OnBrowseTnsAdmin)
END_MESSAGE_MAP()

COracleClientsDlg::COracleClientsDlg(CWnd* parent, HubCatalog catalog, Apply apply)
    : CDialog(IDD_ORACLE_CLIENTS, parent), m_working(std::move(catalog)), m_apply(std::move(apply))
{
}

void COracleClientsDlg::DoDataExchange(CDataExchange* exchange)
{
    CDialog::DoDataExchange(exchange);
    DDX_Control(exchange, IDC_CLIENTS_LIST, m_list);
}

BOOL COracleClientsDlg::OnInitDialog()
{
    CDialog::OnInitDialog();
    m_list.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    CRect area;
    m_list.GetClientRect(area);
    const int nameWidth = area.Width() * 3 / 10;
    const int binWidth = area.Width() * 4 / 10;
    m_list.InsertColumn(0, L"Name", LVCFMT_LEFT, nameWidth);
    m_list.InsertColumn(1, L"OCI.DLL folder", LVCFMT_LEFT, binWidth);
    m_list.InsertColumn(2, L"TNS_ADMIN", LVCFMT_LEFT, area.Width() - nameWidth - binWidth);
    for (std::size_t row = 0; row < m_working.clients.size(); ++row)
    {
        m_list.InsertItem(static_cast<int>(row), L"");
        ShowRow(static_cast<int>(row));
    }
    ShowFields();
    if (!m_working.clients.empty())
        SelectRow(0);
    return TRUE;
}

std::optional<int> COracleClientsDlg::SelectedRow() const
{
    const int row = m_list.GetNextItem(-1, LVNI_SELECTED);
    if (row < 0 || static_cast<std::size_t>(row) >= m_working.clients.size())
        return std::nullopt;
    return row;
}

void COracleClientsDlg::ShowRow(int row)
{
    const OracleClient& client = m_working.clients[static_cast<std::size_t>(row)];
    m_list.SetItemText(row, 0, client.name.c_str());
    m_list.SetItemText(row, 1, client.binFolder.c_str());
    m_list.SetItemText(row, 2, client.tnsAdmin.c_str());
}

void COracleClientsDlg::SelectRow(int row)
{
    m_list.SetItemState(row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    m_list.EnsureVisible(row, FALSE);
}

void COracleClientsDlg::ShowFields()
{
    const std::optional<int> row = SelectedRow();
    const OracleClient client = row ? m_working.clients[static_cast<std::size_t>(*row)] : OracleClient();
    m_filling = true;
    SetDlgItemText(IDC_CLIENT_NAME, client.name.c_str());
    SetDlgItemText(IDC_CLIENT_BIN, client.binFolder.c_str());
    SetDlgItemText(IDC_CLIENT_HOME, client.oracleHome.c_str());
    SetDlgItemText(IDC_CLIENT_TNS, client.tnsAdmin.c_str());
    SetDlgItemText(IDC_CLIENT_NLS_LANG, client.nlsLang.c_str());
    m_filling = false;
    ShowRefusal(std::nullopt);
    for (const int field : kFields)
        GetDlgItem(field)->EnableWindow(row.has_value());
    GetDlgItem(IDC_CLIENTS_REMOVE)->EnableWindow(row.has_value());
}

OracleClient COracleClientsDlg::FieldValues() const
{
    return OracleClient{ TextOf(*this, IDC_CLIENT_NAME), TextOf(*this, IDC_CLIENT_BIN), TextOf(*this, IDC_CLIENT_HOME),
                         TextOf(*this, IDC_CLIENT_TNS), TextOf(*this, IDC_CLIENT_NLS_LANG) };
}

void COracleClientsDlg::OnItemChanged(NMHDR* header, LRESULT* result)
{
    *result = 0;
    const auto* change = reinterpret_cast<const NMLISTVIEW*>(header);
    if ((change->uChanged & LVIF_STATE) == 0 || ((change->uNewState ^ change->uOldState) & LVIS_SELECTED) == 0)
        return;
    ShowFields();
}

// Each key typed changes the client in the copy, so that a refusal shows while the user types.
void COracleClientsDlg::OnFieldChange(UINT /*id*/)
{
    if (m_filling)
        return;
    const std::optional<int> row = SelectedRow();
    if (!row)
        return;
    const std::wstring original = m_working.clients[static_cast<std::size_t>(*row)].name;
    const EditRefusal refusal = SaveOracleClient(m_working, original, FieldValues());
    ShowRefusal(refusal);
    if (refusal)
        return;
    Record(OracleClientChange{ false, original, m_working.clients[static_cast<std::size_t>(*row)] });
    ShowRow(*row);
}

void COracleClientsDlg::Record(OracleClientChange change)
{
    // The changes typed into one client follow each other: they make a single change from its first name.
    OracleClientChange* last = m_changes.empty() ? nullptr : &m_changes.back();
    if (!change.remove && last && !last->remove && last->client.name == change.originalName)
    {
        last->client = std::move(change.client);
        return;
    }
    m_changes.push_back(std::move(change));
}

void COracleClientsDlg::ShowRefusal(const EditRefusal& refusal)
{
    SetDlgItemText(IDC_CLIENT_REFUSAL, refusal ? refusal->c_str() : L"");
    // Until the fields are accepted, the client shown cannot be left nor the dialog confirmed: what was
    // typed would be lost.
    const BOOL accepted = refusal ? FALSE : TRUE;
    m_list.EnableWindow(accepted);
    GetDlgItem(IDC_CLIENTS_ADD)->EnableWindow(accepted);
    GetDlgItem(IDC_CLIENTS_IMPORT)->EnableWindow(accepted);
    GetDlgItem(IDC_CLIENTS_REMOVE)->EnableWindow(accepted);
    // A refused client is not the one the user typed: testing it would test something else.
    GetDlgItem(IDC_CLIENTS_TEST)->EnableWindow(accepted && SelectedRow().has_value());
    GetDlgItem(IDOK)->EnableWindow(accepted);
}

std::wstring COracleClientsDlg::FreeName() const
{
    std::wstring name = kNewClientName;
    for (int number = 2; FindOracleClient(m_working.clients, name); ++number)
        name = std::wstring(kNewClientName) + L" (" + std::to_wstring(number) + L")";
    return name;
}

void COracleClientsDlg::OnAdd()
{
    OracleClient client;
    client.name = FreeName();
    if (const EditRefusal refusal = SaveOracleClient(m_working, L"", client))
    {
        AfxMessageBox(refusal->c_str(), MB_OK | MB_ICONEXCLAMATION);
        return;
    }
    Record(OracleClientChange{ false, L"", client });
    const int row = static_cast<int>(m_working.clients.size()) - 1;
    m_list.InsertItem(row, L"");
    ShowRow(row);
    SelectRow(row);
    GotoDlgCtrl(GetDlgItem(IDC_CLIENT_NAME));
}

void COracleClientsDlg::AppendImported(const std::vector<OracleClient>& added)
{
    const int first = static_cast<int>(m_working.clients.size());
    for (const OracleClient& client : added)
    {
        // The names were checked against this list by the import; a refusal here would be a bug of the import.
        if (const EditRefusal refusal = SaveOracleClient(m_working, L"", client))
        {
            AfxMessageBox(refusal->c_str(), MB_OK | MB_ICONEXCLAMATION);
            break;
        }
        Record(OracleClientChange{ false, L"", client });
        const int row = static_cast<int>(m_working.clients.size()) - 1;
        m_list.InsertItem(row, L"");
        ShowRow(row);
    }
    if (static_cast<int>(m_working.clients.size()) > first)
        SelectRow(first);
}

// Nothing reaches connections.xml before OK, as for the other edits of this window.
void COracleClientsDlg::OnImport()
{
    if (!GetDlgItem(IDC_CLIENTS_IMPORT)->IsWindowEnabled())
        return;
    CFileDialog picker(TRUE, L"xml", L"sqlt-launcher.xml", OFN_FILEMUSTEXIST | OFN_HIDEREADONLY,
                       L"sqlt-launcher configuration (*.xml)|*.xml|All files (*.*)|*.*||", this);
    if (picker.DoModal() != IDOK)
        return;
    const LauncherFileReading reading = ReadLauncherFile(std::wstring(picker.GetPathName()));
    if (!reading.error.empty())
    {
        AfxMessageBox(reading.error.c_str(), MB_OK | MB_ICONEXCLAMATION);
        return;
    }
    const LauncherImport import = ImportLauncherPrograms(m_working.clients, reading.file);
    AppendImported(import.added);
    AfxMessageBox(DescribeLauncherImport(import).c_str(), MB_OK | MB_ICONINFORMATION);
}

void COracleClientsDlg::OnRemove()
{
    const std::optional<int> row = SelectedRow();
    if (!row)
        return;
    const std::wstring name = m_working.clients[static_cast<std::size_t>(*row)].name;
    if (const EditRefusal refusal = RemoveOracleClient(m_working, name))
    {
        AfxMessageBox(refusal->c_str(), MB_OK | MB_ICONEXCLAMATION);
        return;
    }
    Record(OracleClientChange{ true, name, OracleClient() });
    m_list.DeleteItem(*row);
    if (m_working.clients.empty())
    {
        ShowFields();
        GotoDlgCtrl(GetDlgItem(IDC_CLIENTS_ADD));
        return;
    }
    SelectRow((std::min)(*row, static_cast<int>(m_working.clients.size()) - 1));
}

// The client as its fields show it, not yet written, on the connections that use it under its current name.
void COracleClientsDlg::OnTest()
{
    const std::optional<int> row = SelectedRow();
    if (!row || !GetDlgItem(IDC_CLIENTS_TEST)->IsWindowEnabled())
        return;
    const OracleClient client = m_working.clients[static_cast<std::size_t>(*row)];
    std::vector<HubConnection> users;
    for (const std::size_t index : ConnectionsUsing(m_working.connections, client.name))
        users.push_back(m_working.connections[index]);
    CProbeResultDlg::Show(this, client, L"", users);
}

void COracleClientsDlg::Browse(int field)
{
    const std::wstring current = TextOf(*this, field);
    CFolderPickerDialog dialog(current.empty() ? nullptr : current.c_str(), 0, this);
    if (dialog.DoModal() != IDOK)
        return;
    // Through the field, whose change notification records it like a typed one.
    SetDlgItemText(field, dialog.GetPathName());
}

void COracleClientsDlg::OnBrowseBin()
{
    Browse(IDC_CLIENT_BIN);
}

void COracleClientsDlg::OnBrowseTnsAdmin()
{
    Browse(IDC_CLIENT_TNS);
}

void COracleClientsDlg::OnOK()
{
    if (!GetDlgItem(IDOK)->IsWindowEnabled())
        return;
    if (!m_changes.empty() && !m_apply(m_changes))
        return;
    CDialog::OnOK();
}
