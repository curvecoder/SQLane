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

#include "ConnectData/HubProbe.h"

#include "ConnectData/HubCatalog.h"
#include "ConnectData/ProfileReference.h"

#include <algorithm>
#include <cstddef>
#include <cwctype>
#include <iterator>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ConnectProfiles {

namespace {

constexpr wchar_t kSeparator = L'\t';
constexpr std::wstring_view kLineEnd = L"\r\n";

bool SameText(std::wstring_view left, std::wstring_view right)
{
    return left.size() == right.size() &&
           std::equal(left.begin(), left.end(), right.begin(), [](wchar_t a, wchar_t b) {
               return std::towlower(std::char_traits<wchar_t>::to_int_type(a)) ==
                      std::towlower(std::char_traits<wchar_t>::to_int_type(b));
           });
}

// An Oracle message spans several lines and may hold a tab: each item of the report stays on one line.
std::wstring Escaped(std::wstring_view text)
{
    std::wstring escaped;
    escaped.reserve(text.size());
    for (const wchar_t c : text) {
        switch (c) {
        case L'\\':
            escaped += L"\\\\";
            break;
        case L'\t':
            escaped += L"\\t";
            break;
        case L'\n':
            escaped += L"\\n";
            break;
        case L'\r':
            escaped += L"\\r";
            break;
        default:
            escaped.push_back(c);
        }
    }
    return escaped;
}

wchar_t Unescaped(wchar_t code)
{
    switch (code) {
    case L't':
        return L'\t';
    case L'n':
        return L'\n';
    case L'r':
        return L'\r';
    default:
        return code;
    }
}

std::wstring Unescaped(std::wstring_view text)
{
    std::wstring plain;
    plain.reserve(text.size());
    bool escape = false;
    for (const wchar_t c : text) {
        if (escape) {
            plain.push_back(Unescaped(c));
            escape = false;
        } else if (c == L'\\') {
            escape = true;
        } else {
            plain.push_back(c);
        }
    }
    return plain;
}

std::vector<std::wstring_view> Split(std::wstring_view text, wchar_t separator)
{
    std::vector<std::wstring_view> parts;
    std::size_t start = 0;
    for (std::size_t end = text.find(separator); end != std::wstring_view::npos;
         end = text.find(separator, start)) {
        parts.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    parts.push_back(text.substr(start));
    return parts;
}

std::optional<unsigned> Milliseconds(std::wstring_view text)
{
    if (text.empty() || text.size() > 9) {
        return std::nullopt;
    }
    unsigned value = 0;
    for (const wchar_t c : text) {
        if (c < L'0' || c > L'9') {
            return std::nullopt;
        }
        value = (value * 10) + static_cast<unsigned>(c - L'0');
    }
    return value;
}

void AddItem(std::wstring& text, std::wstring_view name, std::wstring_view value)
{
    if (value.empty()) {
        return;
    }
    text.append(name).append(1, kSeparator).append(Escaped(value)).append(kLineEnd);
}

std::optional<TargetOutcome> ReadTarget(const std::vector<std::wstring_view>& fields)
{
    if (fields.size() < 4) {
        return std::nullopt;
    }
    const std::optional<unsigned> milliseconds = Milliseconds(fields.at(2));
    if (!milliseconds) {
        return std::nullopt;
    }
    return TargetOutcome{fields.at(1) == L"reached", *milliseconds, Unescaped(fields.at(3))};
}

void ReadLine(ProbeReport& report, std::wstring_view line)
{
    const std::vector<std::wstring_view> fields = Split(line, kSeparator);
    if (fields.size() < 2) {
        return;
    }
    if (fields.at(0) == L"oci") {
        report.ociDll = Unescaped(fields.at(1));
    } else if (fields.at(0) == L"version") {
        report.version = Unescaped(fields.at(1));
    } else if (fields.at(0) == L"load-error") {
        report.loadError = Unescaped(fields.at(1));
    } else if (fields.at(0) == L"target") {
        if (std::optional<TargetOutcome> target = ReadTarget(fields)) {
            report.targets.push_back(std::move(*target));
        }
    }
}

std::wstring Outcome(const ProbeReport& report, std::size_t index)
{
    if (index >= report.targets.size()) {
        return L"not tested";
    }
    const TargetOutcome& target = report.targets.at(index);
    if (target.reached) {
        return L"listener reached (" + std::to_wstring(target.milliseconds) + L" ms)";
    }
    return target.message;
}

std::vector<std::wstring> ClientLines(const ProbeReport& report)
{
    if (!report.loadError.empty()) {
        return {report.loadError};
    }
    return {L"OCI.DLL: " + report.ociDll, L"Version: " + report.version};
}

} // namespace

std::wstring ProbeTarget(const HubConnection& connection)
{
    const ProfileSignature& signature = connection.signature;
    if (!signature.direct) {
        return signature.alias;
    }
    return L"(DESCRIPTION=(ADDRESS_LIST=(ADDRESS=(PROTOCOL=TCP)(Host=" + signature.host + L")(Port=" +
           signature.port + L")))(CONNECT_DATA=(" + (connection.useService ? L"SERVICE_NAME" : L"SID") +
           L"=" + signature.sid + L")))";
}

std::vector<std::size_t> ConnectionsUsing(const std::vector<HubConnection>& connections,
                                          std::wstring_view client)
{
    std::vector<std::size_t> users(connections.size());
    std::iota(users.begin(), users.end(), std::size_t{0});
    users.erase(std::remove_if(users.begin(), users.end(),
                               [&](std::size_t index) { return connections.at(index).client != client; }),
                users.end());
    return users;
}

std::wstring ProbeCommandLine(std::wstring_view executable, const ProbeRequest& request)
{
    std::wstring line = QuotedArgument(executable);
    line.append(1, L' ').append(ProbeSwitch).append(1, L' ').append(QuotedArgument(request.ociFolder));
    for (const std::wstring& target : request.targets) {
        line.append(1, L' ').append(QuotedArgument(target));
    }
    return line;
}

std::optional<ProbeRequest> ParseProbeArguments(const std::vector<std::wstring>& arguments)
{
    if (arguments.size() < 3 || !SameText(arguments.at(1), ProbeSwitch)) {
        return std::nullopt;
    }
    return ProbeRequest{arguments.at(2),
                        std::vector<std::wstring>(std::next(arguments.begin(), 3), arguments.end())};
}

std::wstring WriteProbeReport(const ProbeReport& report)
{
    std::wstring text;
    AddItem(text, L"oci", report.ociDll);
    AddItem(text, L"version", report.version);
    AddItem(text, L"load-error", report.loadError);
    for (const TargetOutcome& target : report.targets) {
        text.append(L"target").append(1, kSeparator).append(target.reached ? L"reached" : L"failed");
        text.append(1, kSeparator).append(std::to_wstring(target.milliseconds));
        text.append(1, kSeparator).append(Escaped(target.message)).append(kLineEnd);
    }
    return text;
}

ProbeReport ReadProbeReport(std::wstring_view text)
{
    ProbeReport report;
    for (std::wstring_view line : Split(text, L'\n')) {
        if (!line.empty() && line.back() == L'\r') {
            line.remove_suffix(1);
        }
        ReadLine(report, line);
    }
    return report;
}

std::wstring DescribeProbe(const ProbeReport& report, const std::vector<std::wstring>& labels)
{
    std::vector<std::wstring> lines = ClientLines(report);
    if (!labels.empty()) {
        lines.emplace_back();
    }
    for (std::size_t index = 0; index < labels.size(); ++index) {
        lines.push_back(labels.at(index) + L": " + Outcome(report, index));
    }
    std::wstring text;
    for (std::size_t index = 0; index < lines.size(); ++index) {
        if (index > 0) {
            text.append(kLineEnd);
        }
        text.append(lines.at(index));
    }
    return text;
}

} // namespace ConnectProfiles
