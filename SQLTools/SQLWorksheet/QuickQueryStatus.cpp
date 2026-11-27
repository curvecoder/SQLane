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

#include "SQLWorksheet/QuickQueryStatus.h"

#include <cstddef>
#include <string>
#include <string_view>

namespace QuickQueryStatus {

namespace {

constexpr std::string_view Placeholder = "<TABLE>";

bool IsBlank(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

std::string OnOneLine(std::string_view text)
{
    std::string line;
    bool pendingSpace = false;
    for (const char c : text) {
        if (IsBlank(c)) {
            pendingSpace = !line.empty();
            continue;
        }
        if (pendingSpace) {
            line += ' ';
        }
        pendingSpace = false;
        line += c;
    }
    return line;
}

} // namespace

std::string Format(std::string_view messageTemplate, const Subject& subject)
{
    const std::string line = OnOneLine(subject.text);
    std::string status;
    // The template is read once from left to right, so a subject that contains <TABLE> is not replaced again.
    std::size_t from = 0;
    for (std::size_t at = messageTemplate.find(Placeholder); at != std::string_view::npos;
         at = messageTemplate.find(Placeholder, from)) {
        status.append(messageTemplate.substr(from, at - from)).append(line);
        from = at + Placeholder.size();
    }
    status.append(messageTemplate.substr(from));
    return status;
}

} // namespace QuickQueryStatus
