#include "afxmt.h"

#include <chrono>
#include <condition_variable>
#include <thread>

namespace
{
struct SharedWaitState
{
    std::mutex mutex;
    std::condition_variable changed;
};

// Never destroyed: a detached worker may still wait on it while the static objects of the test program are
// destroyed at exit.
SharedWaitState& WaitState()
{
    static auto* state = new SharedWaitState;
    return *state;
}

compat::WaitableEvent* EventOf(HANDLE handle)
{
    return static_cast<compat::WaitableEvent*>(handle);
}

// Index of the first signaled event, or -1.
int FirstSignaled(DWORD count, const HANDLE* events)
{
    for (DWORD i = 0; i < count; ++i)
    {
        if (EventOf(events[i])->TryAcquire())
            return static_cast<int>(i);
    }
    return -1;
}
} // namespace

namespace compat
{
WaitableEvent::WaitableEvent(bool signaled, bool manualReset) : m_signaled(signaled), m_manualReset(manualReset)
{
}

void WaitableEvent::Set()
{
    {
        const std::lock_guard<std::mutex> lock(WaitState().mutex);
        m_signaled = true;
    }
    WaitState().changed.notify_all();
}

void WaitableEvent::Reset()
{
    const std::lock_guard<std::mutex> lock(WaitState().mutex);
    m_signaled = false;
}

bool WaitableEvent::TryAcquire()
{
    if (!m_signaled)
        return false;
    if (!m_manualReset)
        m_signaled = false;
    return true;
}
} // namespace compat

BOOL SetEvent(HANDLE event)
{
    if (event == nullptr)
        return FALSE;
    EventOf(event)->Set();
    return TRUE;
}

BOOL ResetEvent(HANDLE event)
{
    if (event == nullptr)
        return FALSE;
    EventOf(event)->Reset();
    return TRUE;
}

DWORD WaitForSingleObject(HANDLE event, DWORD milliseconds)
{
    return WaitForMultipleObjects(1, &event, FALSE, milliseconds);
}

// waitAll is not supported: the editor only waits for the first of its events.
DWORD WaitForMultipleObjects(DWORD count, const HANDLE* events, BOOL waitAll, DWORD milliseconds)
{
    if (waitAll != FALSE || count == 0 || events == nullptr)
        return WAIT_FAILED;
    for (DWORD i = 0; i < count; ++i)
    {
        if (events[i] == nullptr)
            return WAIT_FAILED;
    }
    SharedWaitState& state = WaitState();
    std::unique_lock<std::mutex> lock(state.mutex);
    int index = -1;
    const auto ready = [&] { return (index = FirstSignaled(count, events)) >= 0; };
    if (milliseconds == INFINITE)
        state.changed.wait(lock, ready);
    else if (!state.changed.wait_for(lock, std::chrono::milliseconds(milliseconds), ready))
        return WAIT_TIMEOUT;
    return WAIT_OBJECT_0 + static_cast<DWORD>(index);
}

CEvent::CEvent(BOOL initiallyOwn, BOOL manualReset, const char* /*name*/, void* /*attributes*/)
    : m_event(initiallyOwn != FALSE, manualReset != FALSE)
{
}

BOOL CEvent::SetEvent()
{
    m_event.Set();
    return TRUE;
}

BOOL CEvent::ResetEvent()
{
    m_event.Reset();
    return TRUE;
}

CEvent::operator HANDLE() const
{
    return &m_event;
}

BOOL CCriticalSection::Lock()
{
    m_mutex.lock();
    return TRUE;
}

BOOL CCriticalSection::Unlock()
{
    m_mutex.unlock();
    return TRUE;
}

CSingleLock::CSingleLock(CCriticalSection* section, BOOL initialLock) : m_section(section)
{
    if (initialLock != FALSE)
        Lock();
}

CSingleLock::~CSingleLock()
{
    Unlock();
}

BOOL CSingleLock::Lock()
{
    if (m_section == nullptr || m_locked)
        return FALSE;
    m_section->Lock();
    m_locked = true;
    return TRUE;
}

BOOL CSingleLock::Unlock()
{
    if (m_section == nullptr || !m_locked)
        return FALSE;
    m_section->Unlock();
    m_locked = false;
    return TRUE;
}

CWinThread::CWinThread() : m_hThread(nullptr), m_finished(FALSE, TRUE)
{
    m_hThread = m_finished;
}

// The priority is ignored: below-normal only keeps the application's parse from slowing its window.
CWinThread* AfxBeginThread(AFX_THREADPROC procedure, LPVOID parameter, int /*priority*/)
{
    auto* thread = new CWinThread;
    HANDLE finished = thread->m_hThread;
    std::thread([procedure, parameter, finished] {
        procedure(parameter);
        SetEvent(finished);
    }).detach();
    return thread;
}
