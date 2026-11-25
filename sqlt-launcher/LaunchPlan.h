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

#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// What sqlt-launcher reads and what it starts: the configuration file, the program chosen by default and
// the command line. No Win32, so the rules are tested offline; WinMain does the reading and the starting.
namespace LaunchPlan {

// The configuration next to the launcher, from the launcher's own path (GetModuleFileName), or nothing
// when that path names no folder. The current directory is never searched: the configuration names the
// programs the launcher starts, so one found in whatever folder the launcher was started from would start
// a program from that folder.
std::optional<std::string> ConfigFilePath(std::string_view launcherPath);

// The index of the program whose id equals the `default` attribute of <programs>, or nothing when that
// attribute is missing or names no program; the launcher then shows its selection dialog. A program
// without an id is never the default.
std::optional<std::size_t> DefaultProgram(std::optional<std::string_view> defaultId,
                                          const std::vector<std::optional<std::string_view>>& programIds);

// The command line that starts `executable`, quoted: CreateProcess cuts an unquoted path at its first
// space and tries `C:\Program.exe` before `C:\Program Files\...`. Nothing for an empty path or one holding
// a double quote, which no Windows file name contains.
std::optional<std::string> CommandLine(std::string_view executable);

} // namespace LaunchPlan
