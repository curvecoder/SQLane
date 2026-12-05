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

#include "SqlValues/TimeZoneOffsetParser.h"

#include <cstddef>
#include <optional>
#include <string_view>

namespace SqlValues {

namespace {

// "+HH:MM": the sign, two digits of hours, the separator, two digits of minutes.
constexpr std::size_t offsetLength = 6;
constexpr std::size_t hoursAt = 1;
constexpr std::size_t separatorAt = 3;
constexpr std::size_t minutesAt = 4;
constexpr std::size_t fieldWidth = 2;
constexpr int decimalBase = 10;
constexpr int minutesPerHour = 60;

bool IsDigit(char c)
{
    return c >= '0' && c <= '9';
}

std::optional<int> ReadTwoDigits(std::string_view field)
{
    if (!IsDigit(field.front()) || !IsDigit(field.back())) {
        return std::nullopt;
    }

    return ((field.front() - '0') * decimalBase) + (field.back() - '0');
}

} // namespace

std::optional<TimeZoneOffset> ParseTimeZoneOffset(std::string_view text)
{
    if (text.size() != offsetLength || text.at(separatorAt) != ':') {
        return std::nullopt;
    }

    const char sign = text.front();
    if (sign != '+' && sign != '-') {
        return std::nullopt;
    }

    const std::optional<int> hours = ReadTwoDigits(text.substr(hoursAt, fieldWidth));
    const std::optional<int> minutes = ReadTwoDigits(text.substr(minutesAt, fieldWidth));
    if (!hours || !minutes || *minutes >= minutesPerHour) {
        return std::nullopt;
    }

    const int direction = sign == '-' ? -1 : 1;
    return TimeZoneOffset{static_cast<signed char>(direction * *hours),
                          static_cast<signed char>(direction * *minutes)};
}

} // namespace SqlValues
