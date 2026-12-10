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

#include "Platform/ActivityLog.h"

#include <doctest/doctest.h>

#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

using Platform::ActivityLog;
using Platform::ActivityLogDateOf;
using Platform::ActivityLogFileName;
using Platform::ActivityLogLine;
using Platform::ActivityLogStore;
using Platform::ExpiredActivityLogs;
using Platform::LogDate;
using Platform::LogLevel;
using Platform::LogMoment;
using Platform::MaskConnectPasswords;

namespace {

LogDate Date(int year, int month, int day)
{
    if (const std::optional<LogDate> date = LogDate::Make(year, month, day)) {
        return *date;
    }
    throw std::invalid_argument("The date of a test does not exist.");
}

LogMoment Moment(const LogDate& date, int hour, int minute, int second, int millisecond)
{
    if (const std::optional<LogMoment> moment = LogMoment::Make(date, hour, minute, second, millisecond)) {
        return *moment;
    }
    throw std::invalid_argument("The time of a test does not exist.");
}

class RecordingStore : public ActivityLogStore {
public:
    std::map<std::wstring, std::string> files;

    void Append(const std::wstring& fileName, const std::string& line) override { files[fileName] += line; }

    [[nodiscard]] std::vector<std::wstring> FileNames() const override
    {
        std::vector<std::wstring> names;
        names.reserve(files.size());
        for (const auto& [name, content] : files) {
            names.push_back(name);
        }
        return names;
    }

    void Remove(const std::wstring& fileName) override { files.erase(fileName); }
};

} // namespace

TEST_CASE("LogDate_Make_WhenDayDoesNotExist_ReturnsNothing")
{
    CHECK_FALSE(LogDate::Make(2026, 2, 29).has_value());
    CHECK_FALSE(LogDate::Make(2026, 13, 1).has_value());
    CHECK_FALSE(LogDate::Make(2026, 4, 31).has_value());
    CHECK_FALSE(LogDate::Make(2026, 1, 0).has_value());
    CHECK(LogDate::Make(2028, 2, 29).has_value());
}

TEST_CASE("LogDate_DayNumber_AcrossAMonthAndAYear_CountsTheDays")
{
    CHECK(Date(1970, 1, 1).DayNumber() == 0);
    CHECK(Date(2026, 12, 10).DayNumber() - Date(2026, 12, 3).DayNumber() == 7);
    CHECK(Date(2027, 1, 2).DayNumber() - Date(2026, 12, 30).DayNumber() == 3);
    CHECK(Date(2028, 3, 1).DayNumber() - Date(2028, 2, 28).DayNumber() == 2);
}

TEST_CASE("LogMoment_Make_WhenTimeIsOutOfRange_ReturnsNothing")
{
    const LogDate day = Date(2026, 12, 10);

    CHECK_FALSE(LogMoment::Make(day, 24, 0, 0, 0).has_value());
    CHECK_FALSE(LogMoment::Make(day, 12, 60, 0, 0).has_value());
    CHECK_FALSE(LogMoment::Make(day, 12, 0, 60, 0).has_value());
    CHECK_FALSE(LogMoment::Make(day, 12, 0, 0, 1000).has_value());
    CHECK_FALSE(LogMoment::Make(day, -1, 0, 0, 0).has_value());
}

TEST_CASE("ActivityLogFileName_ForAProgramAndADay_NamesTheDailyFile")
{
    CHECK(ActivityLogFileName(L"SQLane", Date(2026, 1, 5)) == L"SQLane-2026-01-05.log");
    CHECK(ActivityLogFileName(L"SQLaneHub", Date(2026, 12, 10)) == L"SQLaneHub-2026-12-10.log");
}

TEST_CASE("ActivityLogDateOf_WhenFileBelongsToAnotherProgramOrIsMalformed_ReturnsNothing")
{
    CHECK(ActivityLogDateOf(L"SQLane", L"SQLane-2026-12-10.log") == Date(2026, 12, 10));
    CHECK(ActivityLogDateOf(L"SQLane", L"sqlane-2026-12-10.LOG") == Date(2026, 12, 10));
    CHECK_FALSE(ActivityLogDateOf(L"SQLane", L"SQLaneHub-2026-12-10.log").has_value());
    CHECK_FALSE(ActivityLogDateOf(L"SQLane", L"SQLane-2026-02-30.log").has_value());
    CHECK_FALSE(ActivityLogDateOf(L"SQLane", L"SQLane-2026-12-10.txt").has_value());
    CHECK_FALSE(ActivityLogDateOf(L"SQLane", L"SQLane-2026-1-10.log").has_value());
    CHECK_FALSE(ActivityLogDateOf(L"SQLane", L"SQLane-2026-12-1x.log").has_value());
    CHECK_FALSE(ActivityLogDateOf(L"SQLane", L"notes.txt").has_value());
}

TEST_CASE("ActivityLogLine_ForAnEvent_WritesTimeProcessThreadLevelAndMessage")
{
    const LogMoment moment = Moment(Date(2026, 12, 10), 9, 3, 5, 7);

    CHECK(ActivityLogLine(moment, 25968, 4512, LogLevel::Info, "Load DDL: SQLT_LOW.LOW_T") ==
          "2026-12-10 09:03:05.007 pid 25968 tid 4512 INFO  Load DDL: SQLT_LOW.LOW_T\r\n");
    CHECK(ActivityLogLine(moment, 1, 2, LogLevel::Warning, "w") ==
          "2026-12-10 09:03:05.007 pid 1 tid 2 WARN  w\r\n");
    CHECK(ActivityLogLine(moment, 1, 2, LogLevel::Error, "e") ==
          "2026-12-10 09:03:05.007 pid 1 tid 2 ERROR e\r\n");
}

TEST_CASE("ActivityLogLine_WhenMessageHasSeveralLines_KeepsTheEventOnOneLine")
{
    const LogMoment moment = Moment(Date(2026, 12, 10), 12, 0, 0, 0);

    CHECK(ActivityLogLine(moment, 1, 2, LogLevel::Error,
                          "ORA-00942: table or view does not exist\nline 2\r\n") ==
          "2026-12-10 12:00:00.000 pid 1 tid 2 ERROR ORA-00942: table or view does not exist | line 2\r\n");
}

TEST_CASE("ExpiredActivityLogs_WhenFilesAreOlderThanAWeek_ListsOnlyThoseOfTheProgram")
{
    const std::vector<std::wstring> files{L"SQLane-2026-12-10.log",    L"SQLane-2026-12-03.log",
                                          L"SQLane-2026-12-02.log",    L"SQLane-2025-11-30.log",
                                          L"SQLaneHub-2026-11-01.log", L"readme.txt"};

    CHECK(ExpiredActivityLogs(L"SQLane", files, Date(2026, 12, 10), 7) ==
          std::vector<std::wstring>{L"SQLane-2026-12-02.log", L"SQLane-2025-11-30.log"});
    CHECK(ExpiredActivityLogs(L"SQLaneHub", files, Date(2026, 12, 10), 7) ==
          std::vector<std::wstring>{L"SQLaneHub-2026-11-01.log"});
}

TEST_CASE("MaskConnectPasswords_WhenConnectOptionHoldsAPassword_HidesIt")
{
    CHECK(MaskConnectPasswords(L"SQLane.exe /connect=scott/tiger@orcl a.sql") ==
          L"SQLane.exe /connect=scott/***@orcl a.sql");
    CHECK(MaskConnectPasswords(L"SQLane.exe -c=sys/p@ss@db@sysdba") == L"SQLane.exe -c=sys/***@sysdba");
    CHECK(MaskConnectPasswords(L"SQLane.exe /CONNECT=scott/tiger") == L"SQLane.exe /CONNECT=scott/***");
    CHECK(MaskConnectPasswords(L"\"C:\\SQLane\\SQLane.exe\" /profile=scott@orcl") ==
          L"\"C:\\SQLane\\SQLane.exe\" /profile=scott@orcl");
    CHECK(MaskConnectPasswords(L"SQLane.exe /connect=scott@orcl") == L"SQLane.exe /connect=scott@orcl");
}

TEST_CASE("ActivityLog_Write_AppendsTheLineToTheFileOfTheDay")
{
    RecordingStore store;
    ActivityLog log(L"SQLane", 42, store, [] { return Moment(Date(2026, 12, 10), 8, 0, 0, 0); });

    log.Write(LogLevel::Info, "started", 7);
    log.Write(LogLevel::Error, "failed", 7);

    REQUIRE(store.files.count(L"SQLane-2026-12-10.log") == 1);
    CHECK(store.files[L"SQLane-2026-12-10.log"] == "2026-12-10 08:00:00.000 pid 42 tid 7 INFO  started\r\n"
                                                   "2026-12-10 08:00:00.000 pid 42 tid 7 ERROR failed\r\n");
}

TEST_CASE("ActivityLog_RemoveExpired_RemovesTheOldFilesOfTheProgramOnly")
{
    RecordingStore store;
    store.files = {
        {L"SQLane-2026-12-01.log", "a"}, {L"SQLane-2026-12-09.log", "b"}, {L"SQLaneHub-2026-12-01.log", "c"}};
    ActivityLog log(L"SQLane", 42, store, [] { return Moment(Date(2026, 12, 10), 8, 0, 0, 0); });

    log.RemoveExpired(7);

    CHECK(store.FileNames() ==
          std::vector<std::wstring>{L"SQLane-2026-12-09.log", L"SQLaneHub-2026-12-01.log"});
}
