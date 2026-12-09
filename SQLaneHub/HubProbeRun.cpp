#include "stdafx.h"
#include "HubProbeRun.h"

#include "CodePageText.h"
#include "SystemErrorText.h"

#include <system_error>
#include <utility>

namespace
{
    // A handle closed when it goes out of scope, unless it was handed over.
    class OwnedHandle
    {
    public:
        explicit OwnedHandle(HANDLE handle = nullptr) : m_handle(handle == INVALID_HANDLE_VALUE ? nullptr : handle) {}
        ~OwnedHandle()
        {
            if (m_handle)
                ::CloseHandle(m_handle);
        }
        OwnedHandle(const OwnedHandle&) = delete;
        OwnedHandle& operator=(const OwnedHandle&) = delete;

        HANDLE Get() const { return m_handle; }
        HANDLE* Out() { return &m_handle; }
        HANDLE Release() { return std::exchange(m_handle, nullptr); }

    private:
        HANDLE m_handle;
    };

    std::wstring Failure(const wchar_t* step)
    {
        return std::wstring(step) + L": " + SystemErrorText(::GetLastError());
    }
}

std::unique_ptr<HubProbeRun> HubProbeRun::Start(HWND window, const std::wstring& commandLine, const std::wstring& environment,
                                                std::wstring& error)
{
    // The Hub's end is not inherited, and its copy of the probe's end is closed once the probe has its
    // own: the end of file then comes when the probe ends.
    SECURITY_ATTRIBUTES inheritable = { sizeof inheritable, nullptr, TRUE };
    OwnedHandle readEnd;
    OwnedHandle writeEnd;
    if (!::CreatePipe(readEnd.Out(), writeEnd.Out(), &inheritable, 0) || !::SetHandleInformation(readEnd.Get(), HANDLE_FLAG_INHERIT, 0))
    {
        error = Failure(L"No pipe for the probe");
        return nullptr;
    }
    const OwnedHandle input(::CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inheritable, OPEN_EXISTING, 0, nullptr));
    STARTUPINFOW startup = {};
    startup.cb = sizeof startup;
    // No busy cursor: the probe opens no window that would end it.
    startup.dwFlags = STARTF_USESTDHANDLES | STARTF_FORCEOFFFEEDBACK;
    startup.hStdInput = input.Get();
    startup.hStdOutput = writeEnd.Get();
    startup.hStdError = writeEnd.Get();
    // CreateProcessW may write into both: each gets a copy it owns.
    std::wstring command = commandLine;
    std::wstring block = environment;
    PROCESS_INFORMATION started = {};
    if (!::CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT,
                          block.data(), nullptr, &startup, &started))
    {
        error = SystemErrorText(::GetLastError());
        return nullptr;
    }
    ::CloseHandle(started.hThread);
    auto run = std::make_unique<HubProbeRun>(window, started.hProcess, readEnd.Release());
    if (!run->Watch(error))
        return nullptr;
    return run;
}

HubProbeRun::HubProbeRun(HWND window, HANDLE process, HANDLE output) : m_process(process), m_output(output), m_window(window)
{
}

bool HubProbeRun::Watch(std::wstring& error)
{
    if (!::RegisterWaitForSingleObject(&m_wait, m_process, &HubProbeRun::OnTimeLimit, this, kTimeLimit, WT_EXECUTEONLYONCE))
    {
        m_wait = nullptr;
        error = Failure(L"No watch on the time of the probe");
        return false;
    }
    try
    {
        m_reader = std::thread(&HubProbeRun::Read, this);
    }
    catch (const std::system_error& failure)
    {
        error = L"No thread to read the probe: " + DecodedText(failure.what(), CP_ACP);
        return false;
    }
    return true;
}

// Called by the thread pool, when the probe ends or at the time limit (`timedOut`).
void CALLBACK HubProbeRun::OnTimeLimit(void* context, BOOLEAN timedOut)
{
    if (!timedOut)
        return;
    auto* run = static_cast<HubProbeRun*>(context);
    run->m_stopped = true;
    ::TerminateProcess(run->m_process, ERROR_TIMEOUT);
}

void HubProbeRun::Read()
{
    char buffer[4096];
    DWORD read = 0;
    // ReadFile fails with ERROR_BROKEN_PIPE once the probe has ended and its end of the pipe is closed.
    while (::ReadFile(m_output, buffer, static_cast<DWORD>(sizeof buffer), &read, nullptr) && read > 0)
        m_bytes.append(buffer, read);
    // A probe that closed its output would still be stopped at the time limit, the wait being kept.
    ::WaitForSingleObject(m_process, INFINITE);
    ::UnregisterWaitEx(m_wait, INVALID_HANDLE_VALUE);
    m_wait = nullptr;
    const std::lock_guard<std::mutex> lock(m_windowLock);
    if (m_window)
        ::PostMessageW(m_window, WM_HUB_PROBE_ENDED, 0, 0);
}

ProbeEnd HubProbeRun::Finish()
{
    if (m_reader.joinable())
        m_reader.join();
    ProbeEnd end;
    end.output = std::move(m_bytes);
    end.stopped = m_stopped;
    ::GetExitCodeProcess(m_process, &end.exitCode);
    return end;
}

HubProbeRun::~HubProbeRun()
{
    {
        const std::lock_guard<std::mutex> lock(m_windowLock);
        m_window = nullptr;
    }
    // Without effect on a probe that has ended.
    ::TerminateProcess(m_process, ERROR_CANCELLED);
    if (m_reader.joinable())
        m_reader.join();
    if (m_wait)
        ::UnregisterWaitEx(m_wait, INVALID_HANDLE_VALUE);
    ::CloseHandle(m_output);
    ::CloseHandle(m_process);
}
