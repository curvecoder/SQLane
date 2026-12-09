// The properties of a folder: its name, the colour of the tabs of its connections and the Oracle client
// given to a connection moved into it. OK hands them to the frame, which writes them to connections.xml;
// the dialog stays open when the change is refused, so that the user can correct it.

#pragma once

#include "ConnectData/HubCatalogEdits.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

class CFolderPropertiesDlg : public CDialog
{
public:
    // True when the change was written; otherwise the frame has told the user why.
    using Apply = std::function<bool(const std::wstring& name, const ConnectProfiles::FolderLook& look)>;

    CFolderPropertiesDlg(CWnd* parent, std::wstring name, ConnectProfiles::FolderLook look,
                         std::optional<ConnectProfiles::FolderColor> parentColor,
                         std::vector<ConnectProfiles::OracleClient> clients, Apply apply);

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    afx_msg HBRUSH OnCtlColor(CDC* dc, CWnd* window, UINT type);
    afx_msg void OnChoose();
    afx_msg void OnInherited();
    DECLARE_MESSAGE_MAP()

private:
    void ShowColor();

    std::wstring m_name;
    ConnectProfiles::FolderLook m_look;
    std::optional<ConnectProfiles::FolderColor> m_parentColor;
    std::vector<ConnectProfiles::OracleClient> m_clients;
    Apply m_apply;
    CBrush m_swatch;
};
