// The dialog of the Test button: the probe runs while it is open, it shows "Testing..." until the probe
// has ended, then what the probe found, as text the user can select and copy. Closing it stops a probe
// still running.

#pragma once

#include "HubProbeRun.h"

#include "ConnectData/HubCatalog.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

class CProbeResultDlg : public CDialog
{
public:
    // Tests `client` (none: the Windows environment) with the NLS_LANG `nlsLang` (empty: the client's) on
    // the targets of `connections`, which may be none: the client alone is then tested.
    static void Show(CWnd* parent, const std::optional<ConnectProfiles::OracleClient>& client, std::wstring_view nlsLang,
                     const std::vector<ConnectProfiles::HubConnection>& connections);

    CProbeResultDlg(CWnd* parent, std::wstring title, std::wstring commandLine, std::wstring environment,
                    std::vector<std::wstring> labels);

protected:
    BOOL OnInitDialog() override;
    afx_msg LRESULT OnProbeEnded(WPARAM, LPARAM);
    afx_msg void OnDestroy();
    DECLARE_MESSAGE_MAP()

private:
    std::wstring m_title;
    std::wstring m_commandLine;
    std::wstring m_environment;
    std::vector<std::wstring> m_labels;
    std::unique_ptr<HubProbeRun> m_run;
};
