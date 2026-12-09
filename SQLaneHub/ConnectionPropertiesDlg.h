// The properties of a connection that the Hub owns: its folder, its Oracle client and its own NLS_LANG.
// User, alias and password stay in SQLane's Connect dialog. OK hands them to the frame, which writes them
// to connections.xml and moves the connection into the folder chosen; the dialog stays open when the
// change is refused.

#pragma once

#include "ConnectData/HubCatalogEdits.h"

#include <functional>
#include <vector>

class CConnectionPropertiesDlg : public CDialog
{
public:
    // True when the change was written; otherwise the frame has told the user why.
    using Apply = std::function<bool(const ConnectProfiles::ConnectionClient& setting,
                                     const ConnectProfiles::FolderPath& folder)>;

    // `folders` are those the connection may go to, as ShownFolders lists them.
    CConnectionPropertiesDlg(CWnd* parent, ConnectProfiles::HubConnection connection,
                             std::vector<ConnectProfiles::FolderPath> folders,
                             std::vector<ConnectProfiles::OracleClient> clients, Apply apply);

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    afx_msg void OnClientChange();
    afx_msg void OnTest();
    DECLARE_MESSAGE_MAP()

private:
    void ShowInheritedNlsLang();

    void FillFolders();

    ConnectProfiles::HubConnection m_connection;
    std::vector<ConnectProfiles::FolderPath> m_folders;
    std::vector<ConnectProfiles::OracleClient> m_clients;
    Apply m_apply;
};
