#include "stdafx.h"
#include "ProbeResultDlg.h"

#include "ClientEnvironment.h"
#include "CodePageText.h"
#include "OciProbe.h"
#include "resource.h"

#include "ConnectData/HubProbe.h"

#include <utility>

using namespace ConnectProfiles;

namespace
{
    // A probe stopped or failed before its first line leaves the client lines empty: the text then says why.
    std::wstring Described(const ProbeEnd& end, const std::vector<std::wstring>& labels)
    {
        ProbeReport report = ReadProbeReport(DecodedText(end.output, CP_UTF8));
        if (report.ociDll.empty() && report.loadError.empty())
            report.loadError = end.stopped ? L"The Oracle client gave no answer." : L"The test ended without a report.";
        std::wstring text = DescribeProbe(report, labels);
        if (end.stopped)
            return text + L"\r\n\r\nThe test was stopped after " + std::to_wstring(HubProbeRun::kTimeLimit / 1000) + L" seconds.";
        if (end.exitCode != 0)
        {
            CString code;
            code.Format(L"0x%08X", end.exitCode);
            return text + L"\r\n\r\nThe test ended with exit code " + static_cast<const wchar_t*>(code) + L".";
        }
        return text;
    }
}

BEGIN_MESSAGE_MAP(CProbeResultDlg, CDialog)
    ON_MESSAGE(WM_HUB_PROBE_ENDED, &CProbeResultDlg::OnProbeEnded)
    ON_WM_DESTROY()
END_MESSAGE_MAP()

void CProbeResultDlg::Show(CWnd* parent, const std::optional<OracleClient>& client, std::wstring_view nlsLang,
                           const std::vector<HubConnection>& connections)
{
    ProbeRequest request{ client ? client->binFolder : std::wstring(), {} };
    std::vector<std::wstring> labels;
    for (const HubConnection& connection : connections)
    {
        request.targets.push_back(ProbeTarget(connection));
        labels.push_back(LabelOf(connection));
    }
    std::wstring title = L"Test of " + (client ? client->name : std::wstring(L"the Windows environment"));
    CProbeResultDlg dialog(parent, std::move(title), ProbeCommandLine(ModulePath(nullptr), request),
                           ClientEnvironmentBlock(client.value_or(OracleClient()), nlsLang), std::move(labels));
    if (dialog.DoModal() == -1)
        AfxMessageBox(L"Windows could not show the dialog.", MB_OK | MB_ICONERROR);
}

CProbeResultDlg::CProbeResultDlg(CWnd* parent, std::wstring title, std::wstring commandLine, std::wstring environment,
                                 std::vector<std::wstring> labels)
    : CDialog(IDD_PROBE_RESULT, parent),
      m_title(std::move(title)),
      m_commandLine(std::move(commandLine)),
      m_environment(std::move(environment)),
      m_labels(std::move(labels))
{
}

BOOL CProbeResultDlg::OnInitDialog()
{
    CDialog::OnInitDialog();
    SetWindowText(m_title.c_str());
    SetDlgItemText(IDC_PROBE_TEXT, L"Testing...");
    std::wstring error;
    m_run = HubProbeRun::Start(m_hWnd, m_commandLine, m_environment, error);
    if (!m_run)
        SetDlgItemText(IDC_PROBE_TEXT, (L"The test could not start: " + error).c_str());
    // On Close rather than in the text, whose content the edit box would select as a whole.
    GotoDlgCtrl(GetDlgItem(IDCANCEL));
    return FALSE;
}

LRESULT CProbeResultDlg::OnProbeEnded(WPARAM, LPARAM)
{
    if (!m_run)
        return 0;
    const ProbeEnd end = m_run->Finish();
    m_run.reset();
    SetDlgItemText(IDC_PROBE_TEXT, Described(end, m_labels).c_str());
    return 0;
}

void CProbeResultDlg::OnDestroy()
{
    // The probe is stopped while the window still exists: its thread is then done before the window goes.
    m_run.reset();
    CDialog::OnDestroy();
}
