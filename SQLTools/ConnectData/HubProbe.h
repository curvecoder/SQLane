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

// The Test button of SQLane Hub, added on 2026-12-09 (roadmap item 11, lot 4b): a probe loads the OCI.DLL
// of an Oracle client and asks the listener of each target for a server, without opening a session, so
// that no password is needed. It runs as a separate process, "SQLaneHub /probe", started with the
// client's environment: a client loaded into the Hub could not be unloaded, and the Hub serves several
// clients. What the probe is asked and what it answers are kept apart from OCI and Win32, so that they
// are tested on Windows and on Linux.

#pragma once

#include "ConnectData/HubCatalog.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ConnectProfiles {

// The Oracle Net address of a connection, as SQLane opens it: its TNS alias, or for a direct connection
// the descriptor SQLane builds (ConnectBase::MakeTNSString).
[[nodiscard]] std::wstring ProbeTarget(const HubConnection& connection);

// The connections whose Oracle client is `client`, by index in `connections`.
[[nodiscard]] std::vector<std::size_t> ConnectionsUsing(const std::vector<HubConnection>& connections,
                                                        std::wstring_view client);

struct ProbeRequest {
    std::wstring ociFolder; // the folder of OCI.DLL; empty for the one Windows finds
    std::vector<std::wstring> targets;

    friend bool operator==(const ProbeRequest& left, const ProbeRequest& right)
    {
        return left.ociFolder == right.ociFolder && left.targets == right.targets;
    }
};

inline constexpr std::wstring_view ProbeSwitch = L"/probe";

// "<executable> /probe <OCI folder> <target>...", each argument quoted as CommandLineToArgvW reads it.
[[nodiscard]] std::wstring ProbeCommandLine(std::wstring_view executable, const ProbeRequest& request);

// The request of a command line split by CommandLineToArgvW, the program first; nothing when it is not a
// probe.
[[nodiscard]] std::optional<ProbeRequest> ParseProbeArguments(const std::vector<std::wstring>& arguments);

struct TargetOutcome {
    bool reached = false;
    unsigned milliseconds = 0;
    std::wstring message; // the Oracle error when the listener was not reached

    friend bool operator==(const TargetOutcome& left, const TargetOutcome& right)
    {
        return left.reached == right.reached && left.milliseconds == right.milliseconds &&
               left.message == right.message;
    }
};

struct ProbeReport {
    std::wstring ociDll;    // the file loaded
    std::wstring version;   // of the client, as OCIClientVersion gives it
    std::wstring loadError; // why OCI.DLL could not be loaded or set up; the targets are then not tried
    std::vector<TargetOutcome> targets; // in the order of the request

    friend bool operator==(const ProbeReport& left, const ProbeReport& right)
    {
        return left.ociDll == right.ociDll && left.version == right.version &&
               left.loadError == right.loadError && left.targets == right.targets;
    }
};

// The report as the probe writes it on its output, one line per item, read back by ReadProbeReport.
[[nodiscard]] std::wstring WriteProbeReport(const ProbeReport& report);
// Lines it does not know are skipped: an older or newer probe still gives what both know.
[[nodiscard]] ProbeReport ReadProbeReport(std::wstring_view text);

// The text the Hub shows: the client, then one line per target named by `labels` (same order). A
// target the report does not cover, the probe having stopped or been stopped, is said not tested.
[[nodiscard]] std::wstring DescribeProbe(const ProbeReport& report, const std::vector<std::wstring>& labels);

} // namespace ConnectProfiles
