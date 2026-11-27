// The MFC synchronization classes and the Win32 waits used by the background parse queue
// (OpenEditor/OEParseQueue, OpenEditor/OEPlsSqlSupport, Threading/Singleton.h), for the CMake build under
// GCC and Clang, on top of the standard library (decision of 2026-11-27: the application keeps MFC).
//
// A HANDLE here is the address of a WaitableEvent. All events share one mutex and one condition variable:
// the parse queue waits on at most two of them, and one lock makes WaitForMultipleObjects exact without
// per-event bookkeeping.
#pragma once

#include "Win32Api.h"

#include <mutex>

constexpr DWORD INFINITE = 0xFFFFFFFF;
constexpr DWORD WAIT_OBJECT_0 = 0;
constexpr DWORD WAIT_TIMEOUT = 258;
constexpr DWORD WAIT_FAILED = 0xFFFFFFFF;
constexpr int THREAD_PRIORITY_NORMAL = 0;
constexpr int THREAD_PRIORITY_BELOW_NORMAL = -1;

namespace compat
{
class WaitableEvent
{
public:
    WaitableEvent(bool signaled, bool manualReset);
    WaitableEvent(const WaitableEvent&) = delete;
    WaitableEvent& operator=(const WaitableEvent&) = delete;
    ~WaitableEvent() = default;

    void Set();
    void Reset();

    // Under the shared lock: whether the event is signaled, consuming the signal of an auto-reset event.
    bool TryAcquire();

private:
    bool m_signaled;
    bool m_manualReset;
};
} // namespace compat

BOOL SetEvent(HANDLE event);
BOOL ResetEvent(HANDLE event);
DWORD WaitForSingleObject(HANDLE event, DWORD milliseconds);
DWORD WaitForMultipleObjects(DWORD count, const HANDLE* events, BOOL waitAll, DWORD milliseconds);

class CEvent
{
public:
    explicit CEvent(BOOL initiallyOwn = FALSE, BOOL manualReset = FALSE, const char* name = nullptr,
                    void* attributes = nullptr);
    CEvent(const CEvent&) = delete;
    CEvent& operator=(const CEvent&) = delete;
    ~CEvent() = default;

    BOOL SetEvent();
    BOOL ResetEvent();
    operator HANDLE() const;

private:
    mutable compat::WaitableEvent m_event;
};

// Recursive, like a Win32 critical section.
class CCriticalSection
{
public:
    BOOL Lock();
    BOOL Unlock();

private:
    std::recursive_mutex m_mutex;
};

class CSingleLock
{
public:
    explicit CSingleLock(CCriticalSection* section, BOOL initialLock = FALSE);
    CSingleLock(const CSingleLock&) = delete;
    CSingleLock& operator=(const CSingleLock&) = delete;
    ~CSingleLock();

    BOOL Lock();
    BOOL Unlock();

private:
    CCriticalSection* m_section;
    bool m_locked = false;
};

// m_hThread is signaled when the thread function returns. The thread is detached, and the object is never
// deleted: MFC deletes it when the thread ends, at a moment the caller of AfxBeginThread does not control.
class CWinThread
{
public:
    CWinThread();
    CWinThread(const CWinThread&) = delete;
    CWinThread& operator=(const CWinThread&) = delete;
    ~CWinThread() = default;

    HANDLE m_hThread;
    BOOL m_bAutoDelete = TRUE;

private:
    CEvent m_finished;
};

using AFX_THREADPROC = UINT (*)(LPVOID);

CWinThread* AfxBeginThread(AFX_THREADPROC procedure, LPVOID parameter, int priority = THREAD_PRIORITY_NORMAL);
