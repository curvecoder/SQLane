// The properties of a connection that the Hub owns: its Oracle client and its own NLS_LANG. User, alias
// and password stay in SQLane's Connect dialog. OK hands them to the frame, which writes them to
// connections.xml; the dialog stays open when the change is refused.

#pragma once

#include "ConnectData/HubCatalogEdits.h"

#include <functional>
#include <vector>

class CConnectionPropertiesDlg : public CDialog
{
public:
    // True when the change was written; otherwise the frame has told the user why.
    using Apply = std::function<bool(const ConnectProfiles::ConnectionClient& setting)>;

    CConnectionPropertiesDlg(CWnd* parent, ConnectProfiles::HubConnection connection,
                             std::vector<ConnectProfiles::OracleClient> clients, Apply apply);

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    afx_msg void OnClientChange();
    afx_msg void OnTest();
    DECLARE_MESSAGE_MAP()

private:
    void ShowInheritedNlsLang();

    ConnectProfiles::HubConnection m_connection;
    std::vector<ConnectProfiles::OracleClient> m_clients;
    Apply m_apply;
};
