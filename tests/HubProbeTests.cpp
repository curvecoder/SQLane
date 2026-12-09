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

#include "ConnectData/HubCatalog.h"
#include "ConnectData/HubProbe.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

using ConnectProfiles::ConnectionsUsing;
using ConnectProfiles::DescribeProbe;
using ConnectProfiles::HubConnection;
using ConnectProfiles::ParseProbeArguments;
using ConnectProfiles::ProbeCommandLine;
using ConnectProfiles::ProbeReport;
using ConnectProfiles::ProbeRequest;
using ConnectProfiles::ProbeTarget;
using ConnectProfiles::ReadProbeReport;
using ConnectProfiles::TargetOutcome;
using ConnectProfiles::WriteProbeReport;

namespace {

HubConnection Direct(bool useService)
{
    HubConnection connection;
    connection.signature.user = L"APP";
    connection.signature.direct = true;
    connection.signature.host = L"db01";
    connection.signature.port = L"1522";
    connection.signature.sid = L"ORCL";
    connection.useService = useService;
    return connection;
}

HubConnection ThroughAlias(const std::wstring& alias, const std::wstring& client)
{
    HubConnection connection;
    connection.signature.user = L"APP";
    connection.signature.alias = alias;
    connection.client = client;
    return connection;
}

ProbeReport Reached()
{
    ProbeReport report;
    report.ociDll = L"C:\\Apps\\instantclient_19\\oci.dll";
    report.version = L"19.21.0.0.0";
    report.targets = {
        TargetOutcome{true, 35, L""},
        TargetOutcome{false, 1200, L"ORA-12154: TNS:could not resolve\tthe connect\nidentifier \\ given"}};
    return report;
}

} // namespace

TEST_CASE("ProbeTarget_WhenConnectionUsesAnAlias_ReturnsTheAlias")
{
    CHECK(ProbeTarget(ThroughAlias(L"PROD", L"")) == L"PROD");
}

TEST_CASE("ProbeTarget_WhenConnectionIsDirect_ReturnsTheDescriptorSQLaneBuilds")
{
    CHECK(ProbeTarget(Direct(false)) == L"(DESCRIPTION=(ADDRESS_LIST=(ADDRESS=(PROTOCOL=TCP)(Host=db01)(Port="
                                        L"1522)))(CONNECT_DATA=(SID=ORCL)))");
    CHECK(ProbeTarget(Direct(true)) ==
          L"(DESCRIPTION=(ADDRESS_LIST=(ADDRESS=(PROTOCOL=TCP)(Host=db01)(Port=1522)))"
          L"(CONNECT_DATA=(SERVICE_NAME=ORCL)))");
}

TEST_CASE("ConnectionsUsing_WhenSomeConnectionsNameTheClient_ReturnsThemInOrderMatchingCase")
{
    const std::vector<HubConnection> connections = {ThroughAlias(L"A", L"IC19"), ThroughAlias(L"B", L""),
                                                    ThroughAlias(L"C", L"ic19"), ThroughAlias(L"D", L"IC23")};

    CHECK(ConnectionsUsing(connections, L"IC19") == std::vector<std::size_t>{0});
    CHECK(ConnectionsUsing(connections, L"Other").empty());
}

TEST_CASE("ParseProbeArguments_WhenCommandLineIsAProbe_ReturnsItsRequest")
{
    const std::optional<ProbeRequest> request = ParseProbeArguments(
        {L"SQLaneHub.exe", L"/probe", L"C:\\Apps\\ic 19", L"PROD", L"(DESCRIPTION=(A=1))"});

    CHECK(request == ProbeRequest{L"C:\\Apps\\ic 19", {L"PROD", L"(DESCRIPTION=(A=1))"}});
}

TEST_CASE("ParseProbeArguments_WhenCommandLineIsNotAProbe_ReturnsNothing")
{
    CHECK_FALSE(ParseProbeArguments({L"SQLaneHub.exe"}).has_value());
    CHECK_FALSE(ParseProbeArguments({L"SQLaneHub.exe", L"/profile=A@B"}).has_value());
    CHECK_FALSE(ParseProbeArguments({L"SQLaneHub.exe", L"/probe"}).has_value());
}

TEST_CASE("ProbeCommandLine_WhenFolderIsEmptyOrHasSpaces_QuotesEachArgument")
{
    CHECK(ProbeCommandLine(L"C:\\Hub\\SQLaneHub.exe", ProbeRequest{L"", {L"PROD"}}) ==
          L"\"C:\\Hub\\SQLaneHub.exe\" /probe \"\" \"PROD\"");
}

TEST_CASE("ReadProbeReport_WhenGivenWhatWriteProbeReportWrote_ReturnsTheSameReport")
{
    const ProbeReport report = Reached();

    CHECK(ReadProbeReport(WriteProbeReport(report)) == report);
}

TEST_CASE("ReadProbeReport_WhenLinesAreUnknownOrCut_KeepsWhatItKnows")
{
    const ProbeReport read = ReadProbeReport(L"oci\tC:\\\\oci.dll\r\nsomething\tnew\r\ntarget\treached\r\n"
                                             L"target\tfailed\t12\tORA-12541\r\n");

    CHECK(read.ociDll == L"C:\\oci.dll");
    CHECK(read.targets == std::vector<TargetOutcome>{TargetOutcome{false, 12, L"ORA-12541"}});
}

TEST_CASE("DescribeProbe_WhenTargetsWereTried_NamesTheClientAndEachOutcome")
{
    const std::wstring text = DescribeProbe(Reached(), {L"APP@PROD", L"APP@RECETTE", L"APP@DEV"});

    CHECK(text == L"OCI.DLL: C:\\Apps\\instantclient_19\\oci.dll\r\n"
                  L"Version: 19.21.0.0.0\r\n"
                  L"\r\n"
                  L"APP@PROD: listener reached (35 ms)\r\n"
                  L"APP@RECETTE: ORA-12154: TNS:could not resolve\tthe connect\nidentifier \\ given\r\n"
                  L"APP@DEV: not tested");
}

TEST_CASE("DescribeProbe_WhenOciDllCouldNotBeLoaded_SaysWhyAndTriesNoTarget")
{
    ProbeReport report;
    report.loadError = L"OCI.DLL was not found in C:\\Apps.";

    CHECK(DescribeProbe(report, {L"APP@PROD"}) ==
          L"OCI.DLL was not found in C:\\Apps.\r\n\r\nAPP@PROD: not tested");
}

TEST_CASE("DescribeProbe_WhenNoTargetIsGiven_DescribesOnlyTheClient")
{
    ProbeReport report;
    report.ociDll = L"oci.dll";
    report.version = L"23.6.0.24.10";

    CHECK(DescribeProbe(report, {}) == L"OCI.DLL: oci.dll\r\nVersion: 23.6.0.24.10");
}
