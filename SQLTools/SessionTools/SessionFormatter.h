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

// Text pieces shared by the session scripts, added on 2026-12-08 (roadmap item 3).

#pragma once

#include <cstddef>
#include <string>

namespace SessionTools {

// "03:04:05", or "2 d 03:04:05" from a day on.
[[nodiscard]] std::string FormatElapsed(long long seconds);

// The statement that kills the session, as a comment: a script of the tool can be run whole without killing
// anything, and the user removes the dashes of the one to run.
[[nodiscard]] std::string KillSessionStatement(int sid, int serial);

// The text on one line, its white space runs joined into single spaces, cut after maxLength characters with
// "...": a SQL text inside a comment line must not end the comment.
[[nodiscard]] std::string SingleLine(const std::string& text, std::size_t maxLength);

} // namespace SessionTools
