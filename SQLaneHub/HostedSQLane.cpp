#include "stdafx.h"
#include "HostedSQLane.h"

#include "SystemErrorText.h"
#include "Platform/ActivityLog.h"
#include "Platform/ActivityLogFolder.h"

#include <utility>

namespace
{
    // Whether the thread of `window` answers messages within a short wait. The Hub changes the styles and
    // owner of a SQLane window, which Windows does by sending it messages: a SQLane still connecting on its
    // interface thread would freeze the Hub until it answers.
    bool Answers(HWND window)
    {
        DWORD_PTR result = 0;
        return ::SendMessageTimeoutW(window, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 50, &result) != 0;
    }

    struct WindowSearch
    {
        DWORD processId;
        HWND found;
    };

    // The main window of SQLane: visible, without owner, of a class named after SQLane ("SQLane.MainFrame",
    // or "Automated SQLane" under /AutomatedTesting). Its dialogs are owned windows of class #32770.
    BOOL CALLBACK FindMainWindow(HWND window, LPARAM parameter)
    {
        auto* search = reinterpret_cast<WindowSearch*>(parameter);
        DWORD processId = 0;
        ::GetWindowThreadProcessId(window, &processId);
        if (processId != search->processId || !::IsWindowVisible(window) || ::GetWindow(window, GW_OWNER))
            return TRUE;
        wchar_t className[64] = {};
        ::GetClassNameW(window, className, static_cast<int>(std::size(className)));
        if (!wcsstr(className, L"SQLane"))
            return TRUE;
        search->found = window;
        return FALSE;
    }
}

std::unique_ptr<HostedSQLane> HostedSQLane::Start(const std::wstring& commandLine, const std::wstring& environment,
                                                  const ConnectProfiles::HubConnection& connection,
                                                  const ConnectProfiles::ConnectionKey& key, std::wstring& error)
{
    // CreateProcessW may write into both: each gets a copy it owns.
    std::wstring command = commandLine;
    std::wstring block = environment;
    STARTUPINFOW startup = {};
    startup.cb = sizeof startup;
    PROCESS_INFORMATION started = {};
    Platform::LogInfo(L"Starting SQLane: " + Platform::MaskConnectPasswords(commandLine));
    if (!::CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_UNICODE_ENVIRONMENT,
                          block.data(), nullptr, &startup, &started))
    {
        error = SystemErrorText(::GetLastError());
        Platform::LogError(L"SQLane not started: " + error);
        return nullptr;
    }
    Platform::LogInfo("SQLane started, pid " + std::to_string(started.dwProcessId));
    ::CloseHandle(started.hThread);
    return std::make_unique<HostedSQLane>(started.hProcess, started.dwProcessId, connection, key);
}

HostedSQLane::HostedSQLane(HANDLE process, DWORD processId, ConnectProfiles::HubConnection connection, ConnectProfiles::ConnectionKey key)
    : m_process(process), m_processId(processId), m_connection(std::move(connection)), m_key(std::move(key))
{
}

HostedSQLane::~HostedSQLane()
{
    DWORD exitCode = 0;
    if (::GetExitCodeProcess(m_process, &exitCode) && exitCode != STILL_ACTIVE)
        Platform::LogInfo("SQLane pid " + std::to_string(m_processId) + " ended, exit code " + std::to_string(exitCode));
    ::CloseHandle(m_process);
}

bool HostedSQLane::HasExited() const
{
    return ::WaitForSingleObject(m_process, 0) == WAIT_OBJECT_0;
}

bool HostedSQLane::TryAdopt(HWND host)
{
    if (m_window)
        return false;
    WindowSearch search = { m_processId, nullptr };
    ::EnumWindows(FindMainWindow, reinterpret_cast<LPARAM>(&search));
    if (!search.found || !Answers(search.found))
        return false;
    m_window = search.found;
    // A SQLane that saved itself maximized would keep that state under the Hub's placement.
    if (::IsZoomed(m_window) || ::IsIconic(m_window))
        ::ShowWindow(m_window, SW_RESTORE);
    const LONG_PTR style = ::GetWindowLongPtrW(m_window, GWL_STYLE);
    ::SetWindowLongPtrW(m_window, GWL_STYLE, style & ~static_cast<LONG_PTR>(WS_CAPTION | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX));
    ::SetWindowLongPtrW(m_window, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(host));
    ::SetWindowPos(m_window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_ASYNCWINDOWPOS);
    if (m_closeRequested)
        ::PostMessageW(m_window, WM_CLOSE, 0, 0);
    Platform::LogInfo("SQLane pid " + std::to_string(m_processId) + " hosted");
    return true;
}

void HostedSQLane::Place(const CRect& screenArea, bool visible) const
{
    if (!m_window)
        return;
    // Asynchronous: a SQLane busy with a long query must not freeze the Hub while it is moved.
    ::SetWindowPos(m_window, nullptr, screenArea.left, screenArea.top, screenArea.Width(), screenArea.Height(),
                   SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS | (visible ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
}

void HostedSQLane::Activate() const
{
    if (m_window && !::SetForegroundWindow(m_window))
        Platform::LogWarning("SQLane pid " + std::to_string(m_processId) + " could not be brought to the foreground");
}

void HostedSQLane::RequestClose()
{
    m_closeRequested = true;
    m_refusal = ConnectProfiles::CloseRefusalWatch();
    // Before its window is taken over, TryAdopt posts the request once it is.
    if (m_window)
        ::PostMessageW(m_window, WM_CLOSE, 0, 0);
}

bool HostedSQLane::RefusedToClose()
{
    if (!m_closeRequested || !m_window || !::IsWindow(m_window) || HasExited())
        return false;
    // A prompt is modal: it disables the main window while it is shown.
    const bool promptShown = !::IsWindowEnabled(m_window);
    return m_refusal.Observe(ConnectProfiles::ClosingObservation{promptShown, promptShown || Answers(m_window), ::GetTickCount64()});
}

void HostedSQLane::ForgetCloseRequest()
{
    m_closeRequested = false;
    m_refusal = ConnectProfiles::CloseRefusalWatch();
}
