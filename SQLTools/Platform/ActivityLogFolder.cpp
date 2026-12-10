/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2004 Aleksey Kochetov

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
*/

#include "Platform/ActivityLogFolder.h"

#include "Platform/ActivityLog.h"

#include <windows.h>

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace Platform
{

namespace
{

constexpr int KeptDays = 7;

std::wstring ExecutableFolder()
{
    std::vector<wchar_t> path(MAX_PATH);
    for (;;)
    {
        const DWORD length = ::GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length == 0)
            return {};
        if (length < path.size())
        {
            const std::wstring file(path.data(), length);
            return file.substr(0, file.find_last_of(L"\\/"));
        }
        path.resize(path.size() * 2);
    }
}

std::string Utf8(std::wstring_view text)
{
    if (text.empty())
        return {};
    const int size = ::WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0,
                                           nullptr, nullptr);
    std::string result(static_cast<std::size_t>(size), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size, nullptr,
                          nullptr);
    return result;
}

LogMoment Now()
{
    SYSTEMTIME time{};
    ::GetLocalTime(&time);
    const std::optional<LogDate> date = LogDate::Make(time.wYear, time.wMonth, time.wDay);
    const std::optional<LogMoment> moment =
        date ? LogMoment::Make(*date, time.wHour, time.wMinute, time.wSecond, time.wMilliseconds) : std::nullopt;
    if (moment)
        return *moment;
    // GetLocalTime gives a valid time; the first day of the epoch only keeps a clock set before 1970 from
    // stopping the log.
    return *LogMoment::Make(*LogDate::Make(1970, 1, 1), 0, 0, 0, 0);
}

// The files are opened for each line, in append mode and shared, so that the instances of SQLane started
// the same day write into the same file, and a reader (Notepad) can keep it open. A line that cannot be
// written is lost: the log must neither stop the program nor raise a message.
class FolderLogStore : public ActivityLogStore
{
public:
    explicit FolderLogStore(std::wstring folder) : m_folder(std::move(folder)) {}

    void Append(const std::wstring& fileName, const std::string& line) override
    {
        if (!m_folderMade)
            m_folderMade = ::CreateDirectoryW(m_folder.c_str(), nullptr) || ::GetLastError() == ERROR_ALREADY_EXISTS;

        const HANDLE file =
            ::CreateFileW((m_folder + L'\\' + fileName).c_str(), FILE_APPEND_DATA,
                          FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS,
                          FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return;
        DWORD written = 0;
        ::WriteFile(file, line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
        ::CloseHandle(file);
    }

    std::vector<std::wstring> FileNames() const override
    {
        std::vector<std::wstring> names;
        WIN32_FIND_DATAW found{};
        const HANDLE search = ::FindFirstFileW((m_folder + L"\\*.log").c_str(), &found);
        if (search == INVALID_HANDLE_VALUE)
            return names;
        do
        {
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
                names.emplace_back(found.cFileName);
        } while (::FindNextFileW(search, &found));
        ::FindClose(search);
        return names;
    }

    // A file another instance still has open is removed once it closes it (FILE_SHARE_DELETE); one that
    // cannot be removed is tried again at the next start.
    void Remove(const std::wstring& fileName) override { ::DeleteFileW((m_folder + L'\\' + fileName).c_str()); }

private:
    std::wstring m_folder;
    bool m_folderMade = false;
};

struct ProcessLog
{
    std::mutex lock;
    std::unique_ptr<FolderLogStore> store;
    std::unique_ptr<ActivityLog> log;
};

ProcessLog& TheLog()
{
    static ProcessLog processLog;
    return processLog;
}

void Write(LogLevel level, std::string_view message)
{
    ProcessLog& processLog = TheLog();
    const std::lock_guard<std::mutex> guard(processLog.lock);
    if (processLog.log)
        processLog.log->Write(level, message, ::GetCurrentThreadId());
}

} // namespace

void StartActivityLog(std::wstring_view program)
{
    ProcessLog& processLog = TheLog();
    {
        const std::lock_guard<std::mutex> guard(processLog.lock);
        if (processLog.log)
            return;
        processLog.store = std::make_unique<FolderLogStore>(ExecutableFolder() + L"\\Logs");
        processLog.log =
            std::make_unique<ActivityLog>(std::wstring(program), ::GetCurrentProcessId(), *processLog.store, Now);
        processLog.log->RemoveExpired(KeptDays);
    }
    LogInfo(L"Started: " + MaskConnectPasswords(::GetCommandLineW()));
}

void LogInfo(std::string_view message)
{
    Write(LogLevel::Info, message);
}

void LogWarning(std::string_view message)
{
    Write(LogLevel::Warning, message);
}

void LogError(std::string_view message)
{
    Write(LogLevel::Error, message);
}

void LogInfo(std::wstring_view message)
{
    Write(LogLevel::Info, Utf8(message));
}

void LogWarning(std::wstring_view message)
{
    Write(LogLevel::Warning, Utf8(message));
}

void LogError(std::wstring_view message)
{
    Write(LogLevel::Error, Utf8(message));
}

} // namespace Platform
