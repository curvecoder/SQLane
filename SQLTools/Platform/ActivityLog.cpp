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

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cwctype>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Platform {

namespace {

constexpr int MonthsInYear = 12;
constexpr std::array<int, MonthsInYear> DaysInMonths{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
constexpr std::wstring_view LogExtension = L".log";
constexpr std::size_t DateLength = 10; // 2026-12-10

bool IsLeapYear(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

int DaysInMonth(int year, int month)
{
    const int days = DaysInMonths.at(static_cast<std::size_t>(month - 1));
    return month == 2 && IsLeapYear(year) ? days + 1 : days;
}

bool SameLetters(std::wstring_view left, std::wstring_view right)
{
    return std::equal(left.begin(), left.end(), right.begin(), right.end(), [](wchar_t a, wchar_t b) {
        return std::towlower(static_cast<std::wint_t>(a)) == std::towlower(static_cast<std::wint_t>(b));
    });
}

std::optional<int> DigitsValue(std::wstring_view digits)
{
    int value = 0;
    for (const wchar_t digit : digits) {
        if (digit < L'0' || digit > L'9') {
            return std::nullopt;
        }
        value = (value * 10) + (digit - L'0');
    }
    return value;
}

std::optional<LogDate> ParseDate(std::wstring_view text)
{
    if (text.size() != DateLength || text.at(4) != L'-' || text.at(7) != L'-') {
        return std::nullopt;
    }

    const std::optional<int> year = DigitsValue(text.substr(0, 4));
    const std::optional<int> month = DigitsValue(text.substr(5, 2));
    const std::optional<int> day = DigitsValue(text.substr(8, 2));
    if (!year || !month || !day) {
        return std::nullopt;
    }
    return LogDate::Make(*year, *month, *day);
}

// The value in decimal, with zeros before it up to width digits.
template <std::size_t Width> std::string Padded(int value)
{
    const std::string digits = std::to_string(value);
    return std::string(Width > digits.size() ? Width - digits.size() : 0, '0') + digits;
}

const char* LevelText(LogLevel level)
{
    switch (level) {
    case LogLevel::Warning:
        return "WARN ";
    case LogLevel::Error:
        return "ERROR";
    case LogLevel::Info:
        break;
    }
    return "INFO ";
}

// /connect=, /c=, -conn= and so on: the option takes any leading part of its name.
bool IsConnectOption(std::wstring_view token)
{
    if (token.size() < 3 || (token.front() != L'/' && token.front() != L'-')) {
        return false;
    }

    const std::size_t equal = token.find(L'=');
    if (equal == std::wstring_view::npos || equal < 2) {
        return false;
    }

    constexpr std::wstring_view Name = L"connect";
    const std::wstring_view given = token.substr(1, equal - 1);
    return given.size() <= Name.size() && SameLetters(given, Name.substr(0, given.size()));
}

std::wstring MaskedToken(std::wstring_view token)
{
    const std::size_t equal = token.find(L'=');
    const std::size_t slash = token.find(L'/', equal);
    if (slash == std::wstring_view::npos) {
        return std::wstring(token);
    }

    const std::size_t at = token.rfind(L'@');
    const std::wstring_view rest =
        at == std::wstring_view::npos || at < slash ? std::wstring_view() : token.substr(at);
    return std::wstring(token.substr(0, slash + 1)) + L"***" + std::wstring(rest);
}

} // namespace

std::optional<LogDate> LogDate::Make(int year, int month, int day)
{
    if (year < 1970 || month < 1 || month > MonthsInYear || day < 1 || day > DaysInMonth(year, month)) {
        return std::nullopt;
    }
    return LogDate(year, month, day);
}

// The civil-to-days conversion of Howard Hinnant (public domain), on a year starting in March so that the
// leap day is the last day of the year.
std::int64_t LogDate::DayNumber() const
{
    const std::int64_t year = m_month <= 2 ? m_year - 1 : m_year;
    const std::int64_t era = year / 400;
    const std::int64_t yearOfEra = year - (era * 400);
    const std::int64_t month = m_month > 2 ? m_month - 3 : m_month + 9;
    const std::int64_t dayOfYear = (((153 * month) + 2) / 5) + m_day - 1;
    const std::int64_t dayOfEra = (yearOfEra * 365) + (yearOfEra / 4) - (yearOfEra / 100) + dayOfYear;
    return (era * 146097) + dayOfEra - 719468;
}

std::wstring LogDate::Text() const
{
    const std::string text = Padded<4>(m_year) + '-' + Padded<2>(m_month) + '-' + Padded<2>(m_day);
    return {text.begin(), text.end()};
}

std::optional<LogMoment> LogMoment::Make(const LogDate& date, int hour, int minute, int second,
                                         int millisecond)
{
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59 || millisecond < 0 ||
        millisecond > 999) {
        return std::nullopt;
    }
    return LogMoment(date, hour, minute, second, millisecond);
}

std::string LogMoment::Text() const
{
    return Padded<4>(m_date.Year()) + '-' + Padded<2>(m_date.Month()) + '-' + Padded<2>(m_date.Day()) + ' ' +
           Padded<2>(m_hour) + ':' + Padded<2>(m_minute) + ':' + Padded<2>(m_second) + '.' +
           Padded<3>(m_millisecond);
}

std::wstring ActivityLogFileName(std::wstring_view program, const LogDate& date)
{
    return std::wstring(program) + L'-' + date.Text() + std::wstring(LogExtension);
}

std::optional<LogDate> ActivityLogDateOf(std::wstring_view program, std::wstring_view fileName)
{
    const std::size_t length = program.size() + 1 + DateLength + LogExtension.size();
    if (fileName.size() != length || fileName.at(program.size()) != L'-' ||
        !SameLetters(fileName.substr(0, program.size()), program) ||
        !SameLetters(fileName.substr(length - LogExtension.size()), LogExtension)) {
        return std::nullopt;
    }
    return ParseDate(fileName.substr(program.size() + 1, DateLength));
}

std::string ActivityLogLine(const LogMoment& moment, std::uint32_t processId, std::uint32_t threadId,
                            LogLevel level, std::string_view message)
{
    std::string line = moment.Text() + " pid " + std::to_string(processId) + " tid " +
                       std::to_string(threadId) + ' ' + LevelText(level) + ' ';

    std::size_t start = 0;
    while (start < message.size()) {
        std::size_t end = message.find_first_of("\r\n", start);
        if (end == std::string_view::npos) {
            end = message.size();
        }
        if (end > start) {
            if (start > 0) {
                line += " | ";
            }
            line.append(message.substr(start, end - start));
        }
        start = message.find_first_not_of("\r\n", end);
        if (start == std::string_view::npos) {
            break;
        }
    }
    return line + "\r\n";
}

std::vector<std::wstring> ExpiredActivityLogs(std::wstring_view program,
                                              const std::vector<std::wstring>& fileNames,
                                              const LogDate& today, int keptDays)
{
    std::vector<std::wstring> expired;
    for (const std::wstring& fileName : fileNames) {
        const std::optional<LogDate> date = ActivityLogDateOf(program, fileName);
        if (date && today.DayNumber() - date->DayNumber() > keptDays) {
            expired.push_back(fileName);
        }
    }
    return expired;
}

std::wstring MaskConnectPasswords(std::wstring_view commandLine)
{
    std::wstring masked;
    std::size_t start = 0;
    while (start < commandLine.size()) {
        std::size_t end = commandLine.find(L' ', start);
        if (end == std::wstring_view::npos) {
            end = commandLine.size();
        }

        const std::wstring_view token = commandLine.substr(start, end - start);
        masked += IsConnectOption(token) ? MaskedToken(token) : std::wstring(token);
        if (end < commandLine.size()) {
            masked += L' ';
        }
        start = end + 1;
    }
    return masked;
}

ActivityLog::ActivityLog(std::wstring program, std::uint32_t processId, ActivityLogStore& store,
                         std::function<LogMoment()> clock)
    : m_program(std::move(program)), m_processId(processId), m_store(store), m_clock(std::move(clock))
{
}

void ActivityLog::Write(LogLevel level, std::string_view message, std::uint32_t threadId)
{
    const LogMoment now = m_clock();
    m_store.Append(ActivityLogFileName(m_program, now.Date()),
                   ActivityLogLine(now, m_processId, threadId, level, message));
}

void ActivityLog::RemoveExpired(int keptDays)
{
    for (const std::wstring& fileName :
         ExpiredActivityLogs(m_program, m_store.FileNames(), m_clock().Date(), keptDays)) {
        m_store.Remove(fileName);
    }
}

} // namespace Platform
