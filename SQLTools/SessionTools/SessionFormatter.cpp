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

#include "SessionTools/SessionFormatter.h"

#include <cctype>
#include <cstddef>
#include <string>

namespace SessionTools {

namespace {

constexpr long long SecondsPerDay = 86400;

std::string TwoDigits(long long value)
{
    return (value < 10 ? "0" : "") + std::to_string(value);
}

} // namespace

std::string FormatElapsed(long long seconds)
{
    const long long days = seconds / SecondsPerDay;
    const long long rest = seconds % SecondsPerDay;
    const std::string clock =
        TwoDigits(rest / 3600) + ":" + TwoDigits(rest / 60 % 60) + ":" + TwoDigits(rest % 60);
    return days == 0 ? clock : std::to_string(days) + " d " + clock;
}

std::string KillSessionStatement(int sid, int serial)
{
    return "-- ALTER SYSTEM KILL SESSION '" + std::to_string(sid) + "," + std::to_string(serial) +
           "' IMMEDIATE;";
}

std::string SingleLine(const std::string& text, std::size_t maxLength)
{
    std::string line;
    bool pendingSpace = false;
    for (const char c : text) {
        if (std::isspace(static_cast<unsigned char>(c)) != 0) {
            pendingSpace = !line.empty();
            continue;
        }
        if (pendingSpace) {
            line += ' ';
            pendingSpace = false;
        }
        line += c;
    }
    if (line.size() <= maxLength) {
        return line;
    }
    return line.substr(0, maxLength) + "...";
}

} // namespace SessionTools
