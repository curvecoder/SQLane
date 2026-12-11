#include "stdafx.h"

#include "HubFrame.h"
#include "OciProbe.h"
#include "resource.h"
#include "Platform/ActivityLogFolder.h"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

// Version 6 of the common controls: the themed tree of Windows, as SQLane uses it.
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace
{
    // The Hub holds the tree of the connections only: each SQLane opens in its own window.
    constexpr int kInitialWidth = 400;
    constexpr int kInitialHeight = 760;

    // The probe request of the command line, when the Hub was started by its own Test button.
    std::optional<ConnectProfiles::ProbeRequest> ProbeRequestOfCommandLine()
    {
        int count = 0;
        wchar_t** arguments = ::CommandLineToArgvW(::GetCommandLineW(), &count);
        if (!arguments)
            return std::nullopt;
        const std::vector<std::wstring> split(arguments, arguments + count);
        ::LocalFree(arguments);
        return ConnectProfiles::ParseProbeArguments(split);
    }
}

// Asks the Hub already running to show itself, hidden in the notification area as it may be. Windows lets it
// take the foreground only if this process, started by the user, hands over that right.
static BOOL CALLBACK ShowHubWindow(HWND window, LPARAM)
{
    if (!::GetPropW(window, kHubFrameProperty))
        return TRUE;
    DWORD processId = 0;
    ::GetWindowThreadProcessId(window, &processId);
    ::AllowSetForegroundWindow(processId);
    ::PostMessageW(window, ::RegisterWindowMessageW(kHubShowMessage), 0, 0);
    return FALSE;
}

static void ShowRunningHub()
{
    ::EnumWindows(ShowHubWindow, 0);
}

class CHubApp : public CWinApp
{
public:
    BOOL InitInstance() override;
    int ExitInstance() override;

private:
    HANDLE m_instance = nullptr;
};

CHubApp theApp;

BOOL CHubApp::InitInstance()
{
    // FALSE ends the probe before any window, with exit code 0: its outcome is in the report it wrote.
    if (const std::optional<ConnectProfiles::ProbeRequest> probe = ProbeRequestOfCommandLine())
    {
        RunOciProbe(*probe);
        return FALSE;
    }
    Platform::StartActivityLog(L"SQLaneHub");
    // One Hub at a time: it holds the global shortcut and may be hidden in the notification area, where a
    // user starting it again expects to find it.
    m_instance = ::CreateMutexW(nullptr, FALSE, L"Local\\SQLaneHub.Instance");
    if (m_instance && ::GetLastError() == ERROR_ALREADY_EXISTS)
    {
        Platform::LogInfo("Already running: the running Hub is shown");
        ShowRunningHub();
        return FALSE;
    }
    CWinApp::InitInstance();
    // HKCU\Software\SQLane\<application>, beside the settings of SQLane: the Hub keeps its layout there.
    SetRegistryKey(L"SQLane");
    INITCOMMONCONTROLSEX controls = { sizeof controls, ICC_TREEVIEW_CLASSES | ICC_BAR_CLASSES };
    ::InitCommonControlsEx(&controls);

    auto* frame = new CHubFrame;
    m_pMainWnd = frame;
    // No FWS_ADDTOTITLE: the title stays "SQLane Hub", with no document name.
    // WS_CLIPCHILDREN: the frame paints its white background and rules around the panes, not over them.
    if (!frame->LoadFrame(IDR_MAINFRAME, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN))
        return FALSE;
    const UINT dpi = ::GetDpiForWindow(frame->m_hWnd);
    // In the middle of the work area of the screen under the mouse, where the Hub was started from, and
    // never taller than that area.
    POINT cursor = {};
    ::GetCursorPos(&cursor);
    MONITORINFO monitor = { sizeof monitor };
    ::GetMonitorInfoW(::MonitorFromPoint(cursor, MONITOR_DEFAULTTOPRIMARY), &monitor);
    const CRect work(monitor.rcWork);
    const int width = (std::min)(::MulDiv(kInitialWidth, static_cast<int>(dpi), USER_DEFAULT_SCREEN_DPI), work.Width());
    const int height = (std::min)(::MulDiv(kInitialHeight, static_cast<int>(dpi), USER_DEFAULT_SCREEN_DPI), work.Height());
    frame->SetWindowPos(nullptr, work.left + (work.Width() - width) / 2, work.top + (work.Height() - height) / 2, width, height, SWP_NOZORDER);
    frame->ShowWindow(m_nCmdShow);
    frame->UpdateWindow();
    return TRUE;
}

int CHubApp::ExitInstance()
{
    if (m_instance)
        ::CloseHandle(m_instance);
    Platform::LogInfo("Exiting");
    return CWinApp::ExitInstance();
}
