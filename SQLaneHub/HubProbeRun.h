// A probe started by the Test button: SQLaneHub.exe itself, in probe mode (OciProbe.h), with the
// environment of the client tested. A thread reads its output to the end and tells the window that
// asked for it; a probe that runs longer than the time limit is stopped, and so is one whose window
// closes first.

#pragma once

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

// Posted to the window of the run once the probe has ended; the window then calls Finish.
constexpr UINT WM_HUB_PROBE_ENDED = WM_APP + 4;

struct ProbeEnd
{
    std::string output; // as the probe wrote it, in UTF-8
    bool stopped = false; // by the time limit
    DWORD exitCode = 0;
};

class HubProbeRun
{
public:
    static constexpr DWORD kTimeLimit = 60000;

    // Starts `commandLine` with the environment block `environment`; nothing, with `error` set, when
    // Windows refuses.
    static std::unique_ptr<HubProbeRun> Start(HWND window, const std::wstring& commandLine, const std::wstring& environment,
                                              std::wstring& error);

    HubProbeRun(HWND window, HANDLE process, HANDLE output);
    // Stops the probe if it still runs; the window is no longer told.
    ~HubProbeRun();
    HubProbeRun(const HubProbeRun&) = delete;
    HubProbeRun& operator=(const HubProbeRun&) = delete;

    // What the probe gave, once WM_HUB_PROBE_ENDED arrived.
    ProbeEnd Finish();

private:
    bool Watch(std::wstring& error);
    void Read();
    static void CALLBACK OnTimeLimit(void* context, BOOLEAN timedOut);

    HANDLE m_process;
    HANDLE m_output;          // the end of the pipe the Hub reads
    HANDLE m_wait = nullptr;  // the wait on the time limit
    std::mutex m_windowLock;
    HWND m_window;            // null once the run is being destroyed
    std::atomic<bool> m_stopped{ false };
    std::string m_bytes;
    std::thread m_reader;
};
