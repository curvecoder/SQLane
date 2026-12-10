#include "stdafx.h"
#include "StartedSQLane.h"

#include "SystemErrorText.h"
#include "Platform/ActivityLog.h"
#include "Platform/ActivityLogFolder.h"

#include <utility>

namespace
{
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

std::unique_ptr<StartedSQLane> StartedSQLane::Start(const std::wstring& commandLine, const std::wstring& environment,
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
    return std::make_unique<StartedSQLane>(started.hProcess, started.dwProcessId, connection, key);
}

StartedSQLane::StartedSQLane(HANDLE process, DWORD processId, ConnectProfiles::HubConnection connection, ConnectProfiles::ConnectionKey key)
    : m_process(process), m_processId(processId), m_connection(std::move(connection)), m_key(std::move(key))
{
}

StartedSQLane::~StartedSQLane()
{
    DWORD exitCode = 0;
    if (::GetExitCodeProcess(m_process, &exitCode) && exitCode != STILL_ACTIVE)
        Platform::LogInfo("SQLane pid " + std::to_string(m_processId) + " ended, exit code " + std::to_string(exitCode));
    ::CloseHandle(m_process);
}

bool StartedSQLane::HasExited() const
{
    return ::WaitForSingleObject(m_process, 0) == WAIT_OBJECT_0;
}

void StartedSQLane::Activate() const
{
    WindowSearch search = { m_processId, nullptr };
    ::EnumWindows(FindMainWindow, reinterpret_cast<LPARAM>(&search));
    if (!search.found)
        return;
    // Asynchronous: a SQLane busy with a long query must not freeze the Hub while it is restored.
    if (::IsIconic(search.found))
        ::ShowWindowAsync(search.found, SW_RESTORE);
    // Windows lets the Hub give the foreground away: the double click that asked for it was the last input.
    if (!::SetForegroundWindow(search.found))
        Platform::LogWarning("SQLane pid " + std::to_string(m_processId) + " could not be brought to the foreground");
}
