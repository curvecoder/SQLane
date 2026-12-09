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

// SQLane Hub replaces sqlt-launcher (roadmap item 11, lot 5, decided on 2026-12-09): the Oracle Clients
// window imports the <program> entries of an existing sqlt-launcher.xml as named Oracle clients, so that a
// user of the launcher does not type its clients again. The executable of a program is not kept: the Hub
// starts the SQLane that sits beside it.

#pragma once

#include "ConnectData/ConnectionFolders.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ConnectProfiles {

// A <program> element as a client: its name, oracle_bin_path, oracle_home, tns_admin and nls_lang; nothing
// when the name is missing or blank.
[[nodiscard]] std::optional<OracleClient> ReadLauncherProgram(const AttributeReader& attribute);

// The programs of a sqlt-launcher.xml, read by ReadLauncherProgram, in the order of the file.
struct LauncherFile {
    std::vector<OracleClient> programs;
};

// What importing programs into a list of clients gives: the clients to add, in the order of the file, and
// the names left out because the list, or an earlier program, already has them.
struct LauncherImport {
    std::vector<OracleClient> added;
    std::vector<std::wstring> skipped;

    friend bool operator==(const LauncherImport& left, const LauncherImport& right)
    {
        return left.added == right.added && left.skipped == right.skipped;
    }
};

// A client already in the list is never replaced: the user may have changed it in the Hub since.
[[nodiscard]] LauncherImport ImportLauncherPrograms(const std::vector<OracleClient>& clients,
                                                    const LauncherFile& file);

// Whether the encoding of the XML declaration is UTF-8. sqlt-launcher wrote "us-ascii" and kept the paths
// in the ANSI code page of Windows, which is how a file that does not declare UTF-8 is read.
[[nodiscard]] bool IsUtf8Encoding(std::string_view declared);

// The message the Hub shows once the import is done.
[[nodiscard]] std::wstring DescribeLauncherImport(const LauncherImport& import);

} // namespace ConnectProfiles
