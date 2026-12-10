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

// The activity log of SQLane and SQLane Hub, added on 2026-12-10 to trace what a user cannot report: an
// action that does nothing, without a message (Load DDL opened from the Hub, at times). Each program
// writes one file a day in the Logs folder beside its executable, one line per event; the files older
// than a week are removed when the program starts. The rules (names, lines, expiry, masking) are kept
// apart from Win32, so that they are tested on Windows and on Linux; the file access is behind
// ActivityLogStore.

#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Platform {

// A day of the Gregorian calendar, checked when made.
class LogDate {
public:
    static std::optional<LogDate> Make(int year, int month, int day);

    int Year() const { return m_year; }
    int Month() const { return m_month; }
    int Day() const { return m_day; }

    // Days since 1970-01-01, so that two dates are subtracted.
    std::int64_t DayNumber() const;

    // 2026-12-10
    std::wstring Text() const;

    friend bool operator==(const LogDate& left, const LogDate& right)
    {
        return left.m_year == right.m_year && left.m_month == right.m_month && left.m_day == right.m_day;
    }

private:
    LogDate(int year, int month, int day) : m_year(year), m_month(month), m_day(day) {}

    int m_year;
    int m_month;
    int m_day;
};

// The local time of an event, to the millisecond, checked when made.
class LogMoment {
public:
    static std::optional<LogMoment> Make(const LogDate& date, int hour, int minute, int second,
                                         int millisecond);

    const LogDate& Date() const { return m_date; }

    // 2026-12-10 12:33:05.123
    std::string Text() const;

private:
    LogMoment(const LogDate& date, int hour, int minute, int second, int millisecond)
        : m_date(date), m_hour(hour), m_minute(minute), m_second(second), m_millisecond(millisecond)
    {
    }

    LogDate m_date;
    int m_hour;
    int m_minute;
    int m_second;
    int m_millisecond;
};

enum class LogLevel { Info, Warning, Error };

// SQLane-2026-12-10.log
std::wstring ActivityLogFileName(std::wstring_view program, const LogDate& date);

// The day of a file named by ActivityLogFileName for this program; none for any other file.
std::optional<LogDate> ActivityLogDateOf(std::wstring_view program, std::wstring_view fileName);

// One line in UTF-8, ended by CR LF. A message on several lines is put on one, so that a line is an event.
std::string ActivityLogLine(const LogMoment& moment, std::uint32_t processId, std::uint32_t threadId,
                            LogLevel level, std::string_view message);

// The files of this program more than keptDays days older than today. The files of the other program,
// which shares the folder, and any other file are left alone.
std::vector<std::wstring> ExpiredActivityLogs(std::wstring_view program,
                                              const std::vector<std::wstring>& fileNames,
                                              const LogDate& today, int keptDays);

// The command line with the password of each /connect=user/password@database option replaced by ***. The
// whole text between the slash and the last @ is hidden, so that a password holding an @ never shows.
std::wstring MaskConnectPasswords(std::wstring_view commandLine);

// Where the lines go: the Logs folder in the program, a recording in the tests.
class ActivityLogStore {
public:
    virtual ~ActivityLogStore() = default;

    virtual void Append(const std::wstring& fileName, const std::string& line) = 0;
    virtual std::vector<std::wstring> FileNames() const = 0;
    virtual void Remove(const std::wstring& fileName) = 0;

protected:
    ActivityLogStore() = default;
    ActivityLogStore(const ActivityLogStore&) = default;
    ActivityLogStore& operator=(const ActivityLogStore&) = default;
};

class ActivityLog {
public:
    ActivityLog(std::wstring program, std::uint32_t processId, ActivityLogStore& store,
                std::function<LogMoment()> clock);

    void Write(LogLevel level, std::string_view message, std::uint32_t threadId);

    // Removes the files of this program more than keptDays days old.
    void RemoveExpired(int keptDays);

private:
    std::wstring m_program;
    std::uint32_t m_processId;
    ActivityLogStore& m_store;
    std::function<LogMoment()> m_clock;
};

} // namespace Platform
