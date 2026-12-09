#include "stdafx.h"
#include "ConnectionPropertiesDlg.h"

#include "ClientChoice.h"
#include "ProbeResultDlg.h"
#include "resource.h"

#include <cstddef>
#include <optional>
#include <string>
#include <utility>

using namespace ConnectProfiles;

BEGIN_MESSAGE_MAP(CConnectionPropertiesDlg, CDialog)
    ON_CBN_SELCHANGE(IDC_CONNECTION_CLIENT, &CConnectionPropertiesDlg::OnClientChange)
    ON_BN_CLICKED(IDC_CONNECTION_TEST, &CConnectionPropertiesDlg::OnTest)
END_MESSAGE_MAP()

CConnectionPropertiesDlg::CConnectionPropertiesDlg(CWnd* parent, HubConnection connection, std::vector<FolderPath> folders,
                                                   std::vector<OracleClient> clients, Apply apply)
    : CDialog(IDD_CONNECTION_PROPERTIES, parent),
      m_connection(std::move(connection)),
      m_folders(std::move(folders)),
      m_clients(std::move(clients)),
      m_apply(std::move(apply))
{
}

BOOL CConnectionPropertiesDlg::OnInitDialog()
{
    CDialog::OnInitDialog();
    SetDlgItemText(IDC_CONNECTION_LABEL, LabelOf(m_connection).c_str());
    FillFolders();
    SetDlgItemText(IDC_CONNECTION_NLS_LANG, m_connection.nlsLang.c_str());
    auto* client = static_cast<CComboBox*>(GetDlgItem(IDC_CONNECTION_CLIENT));
    FillClientChoice(*client, L"(Windows environment)", m_clients, m_connection.client);
    ShowInheritedNlsLang();
    return TRUE;
}

// Each folder by its full path, the item data being its place in m_folders.
void CConnectionPropertiesDlg::FillFolders()
{
    auto* list = static_cast<CComboBox*>(GetDlgItem(IDC_CONNECTION_FOLDER));
    for (std::size_t index = 0; index < m_folders.size(); ++index)
    {
        const FolderPath& folder = m_folders[index];
        const int item = list->AddString(folder.IsRoot() ? L"(no folder)" : folder.ToString().c_str());
        list->SetItemData(item, index);
        if (folder == m_connection.folder)
            list->SetCurSel(item);
    }
}

// An empty NLS_LANG takes the client's: the cue of the empty field says which it is.
void CConnectionPropertiesDlg::ShowInheritedNlsLang()
{
    const auto* list = static_cast<const CComboBox*>(GetDlgItem(IDC_CONNECTION_CLIENT));
    const std::wstring name = ChosenClient(*list);
    const OracleClient* client = name.empty() ? nullptr : FindOracleClient(m_clients, name);
    std::wstring cue = L"NLS_LANG of the Windows environment";
    if (client)
        cue = client->nlsLang.empty() ? L"NLS_LANG of the Windows environment, " + name + L" sets none" : client->nlsLang + L", from " + name;
    auto* nlsLang = static_cast<CEdit*>(GetDlgItem(IDC_CONNECTION_NLS_LANG));
    nlsLang->SetCueBanner(cue.c_str(), TRUE);
}

void CConnectionPropertiesDlg::OnClientChange()
{
    ShowInheritedNlsLang();
}

// The client and NLS_LANG as chosen in the dialog, not yet written: the user tests before confirming.
void CConnectionPropertiesDlg::OnTest()
{
    CString nlsLang;
    GetDlgItemText(IDC_CONNECTION_NLS_LANG, nlsLang);
    const auto* list = static_cast<const CComboBox*>(GetDlgItem(IDC_CONNECTION_CLIENT));
    const std::wstring name = ChosenClient(*list);
    std::optional<OracleClient> client;
    if (!name.empty())
    {
        const OracleClient* found = FindOracleClient(m_clients, name);
        if (!found)
        {
            AfxMessageBox((L"The Oracle client \"" + name + L"\" is not declared in connections.xml.").c_str(), MB_OK | MB_ICONEXCLAMATION);
            return;
        }
        client = *found;
    }
    CProbeResultDlg::Show(this, client, std::wstring(nlsLang), { m_connection });
}

void CConnectionPropertiesDlg::OnOK()
{
    CString nlsLang;
    GetDlgItemText(IDC_CONNECTION_NLS_LANG, nlsLang);
    const auto* client = static_cast<const CComboBox*>(GetDlgItem(IDC_CONNECTION_CLIENT));
    const auto* folders = static_cast<const CComboBox*>(GetDlgItem(IDC_CONNECTION_FOLDER));
    const int chosen = folders->GetCurSel();
    const FolderPath folder = chosen == CB_ERR ? m_connection.folder : m_folders[folders->GetItemData(chosen)];
    if (!m_apply(ConnectionClient{ ChosenClient(*client), std::wstring(nlsLang) }, folder))
        return;
    CDialog::OnOK();
}
