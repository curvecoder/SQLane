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

// See HubCatalog.h.

#include "ConnectData/HubCatalog.h"

#include "ConnectData/ConnectionFolders.h"
#include "ConnectData/ProfileReference.h"

#include <algorithm>
#include <cstddef>
#include <cwctype>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ConnectProfiles {

namespace {

bool IsBlank(std::wstring_view text)
{
    return std::all_of(text.begin(), text.end(), [](wchar_t c) {
        return std::iswspace(std::char_traits<wchar_t>::to_int_type(c)) != 0;
    });
}

std::wstring ValueOf(const AttributeReader& attribute, std::string_view name)
{
    return attribute(name).value_or(std::wstring());
}

// ConnectEntry writes its booleans as 1 and 0.
bool FlagOf(const AttributeReader& attribute, std::string_view name)
{
    const std::wstring value = ValueOf(attribute, name);
    return value == L"1" || value == L"true";
}

bool HasTarget(const ProfileSignature& signature)
{
    if (signature.direct) {
        return !IsBlank(signature.host) && !IsBlank(signature.sid);
    }
    return !IsBlank(signature.alias);
}

std::wstring Folded(std::wstring text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](wchar_t c) {
        return static_cast<wchar_t>(std::towlower(std::char_traits<wchar_t>::to_int_type(c)));
    });
    return text;
}

} // namespace

std::wstring QuotedArgument(std::wstring_view argument)
{
    std::wstring quoted(1, L'"');
    std::size_t backslashes = 0;
    for (const wchar_t c : argument) {
        if (c == L'\\') {
            ++backslashes;
        } else {
            const std::size_t escapes = c == L'"' ? (backslashes * 2) + 1 : backslashes;
            quoted.append(escapes, L'\\');
            quoted.push_back(c);
            backslashes = 0;
        }
    }
    quoted.append(backslashes * 2, L'\\');
    quoted.push_back(L'"');
    return quoted;
}

std::optional<HubConnection> ReadHubConnection(const AttributeReader& attribute)
{
    HubConnection connection;
    connection.signature.user = ValueOf(attribute, "User");
    connection.signature.direct = FlagOf(attribute, "Direct");
    connection.signature.alias = ValueOf(attribute, "Alias");
    connection.signature.host = ValueOf(attribute, "Host");
    // SQLane's default port: ConnectEntry does not write a property that keeps it.
    connection.signature.port = attribute("Port").value_or(std::wstring(L"1521"));
    connection.signature.sid = ValueOf(attribute, "Sid");
    if (IsBlank(connection.signature.user) || !HasTarget(connection.signature)) {
        return std::nullopt;
    }
    connection.folder = FolderPath::Parse(ValueOf(attribute, "Folder"));
    connection.client = ValueOf(attribute, "Client");
    connection.nlsLang = ValueOf(attribute, "NlsLang");
    connection.useService = FlagOf(attribute, "UseService");
    return connection;
}

std::wstring LabelOf(const HubConnection& connection)
{
    return ProfileReference::Of(connection.signature).ToString();
}

FolderNode BuildHubTree(const std::vector<FolderSettings>& declaredFolders,
                        const std::vector<HubConnection>& connections)
{
    std::vector<FolderPath> connectionFolders;
    connectionFolders.reserve(connections.size());
    std::transform(connections.begin(), connections.end(), std::back_inserter(connectionFolders),
                   [](const HubConnection& connection) { return connection.folder; });
    std::vector<std::wstring> sortKeys;
    sortKeys.reserve(connections.size());
    std::transform(connections.begin(), connections.end(), std::back_inserter(sortKeys),
                   [](const HubConnection& connection) { return Folded(LabelOf(connection)); });

    FolderNode root = BuildTree(declaredFolders, connectionFolders);
    // A list of the folders still to sort rather than a recursion, which the strict rules refuse.
    std::vector<FolderNode*> pending{&root};
    while (!pending.empty()) {
        FolderNode* node = pending.back();
        pending.pop_back();
        std::stable_sort(
            node->connections.begin(), node->connections.end(),
            [&sortKeys](std::size_t left, std::size_t right) { return sortKeys[left] < sortKeys[right]; });
        std::transform(node->folders.begin(), node->folders.end(), std::back_inserter(pending),
                       [](FolderNode& folder) { return &folder; });
    }
    return root;
}

FolderNode BuildHubTree(const std::vector<FolderSettings>& declaredFolders,
                        const std::vector<HubConnection>& connections, std::wstring_view search)
{
    const auto blank = [](wchar_t c) {
        return std::iswspace(std::char_traits<wchar_t>::to_int_type(c)) != 0;
    };
    std::size_t first = 0;
    std::size_t end = search.size();
    while (first < end && blank(search[first])) {
        ++first;
    }
    while (end > first && blank(search[end - 1])) {
        --end;
    }
    if (first == end) {
        return BuildHubTree(declaredFolders, connections);
    }
    const std::wstring wanted = Folded(std::wstring(search.substr(first, end - first)));
    std::vector<std::size_t> kept;
    std::vector<HubConnection> matching;
    for (std::size_t index = 0; index < connections.size(); ++index) {
        const HubConnection& connection = connections[index];
        if (Folded(LabelOf(connection)).find(wanted) != std::wstring::npos ||
            Folded(connection.folder.ToString()).find(wanted) != std::wstring::npos) {
            kept.push_back(index);
            matching.push_back(connection);
        }
    }
    // The declared folders are left out: an empty folder holds nothing that was searched for.
    FolderNode root = BuildHubTree({}, matching);
    std::vector<FolderNode*> pending{&root};
    while (!pending.empty()) {
        FolderNode* node = pending.back();
        pending.pop_back();
        std::transform(node->connections.begin(), node->connections.end(), node->connections.begin(),
                       [&kept](std::size_t index) { return kept[index]; });
        std::transform(node->folders.begin(), node->folders.end(), std::back_inserter(pending),
                       [](FolderNode& folder) { return &folder; });
    }
    return root;
}

int SplitPosition(int requested, const SplitBounds& bounds)
{
    const int widest = (std::max)(bounds.minimumPane, bounds.available - bounds.minimumPane);
    return std::clamp(requested, bounds.minimumPane, widest);
}

std::wstring SQLaneCommandLine(std::wstring_view executable, const ProfileReference& reference)
{
    return QuotedArgument(executable) + L" " + QuotedArgument(L"/profile=" + reference.ToString());
}

std::optional<std::wstring> ConnectionsFile(const SettingsFolders& folders, const FileExists& exists)
{
    for (const std::wstring* folder : {&folders.userFolder, &folders.programFolder}) {
        if (!folder->empty() && exists(*folder + L"\\settings.xml")) {
            return *folder + L"\\connections.xml";
        }
    }
    return std::nullopt;
}

std::optional<std::size_t> TabAfterClose(const TabClosing& closing)
{
    if (closing.count <= 1) {
        return std::nullopt;
    }
    const std::size_t left = closing.count - 1;
    if (!closing.selected.has_value()) {
        return 0;
    }
    const std::size_t selected = *closing.selected;
    if (closing.closed < selected) {
        return selected - 1;
    }
    if (closing.closed > selected) {
        return selected;
    }
    return std::min(selected, left - 1);
}

bool CloseRefusalWatch::Observe(const ClosingObservation& observation)
{
    if (observation.promptShown) {
        m_sawPrompt = true;
        m_idleSince.reset();
        return false;
    }
    if (!m_sawPrompt || !observation.responsive) {
        m_idleSince.reset();
        return false;
    }
    if (!m_idleSince.has_value()) {
        m_idleSince = observation.nowMs;
    }
    return observation.nowMs - *m_idleSince >= RefusalDelayMs;
}

} // namespace ConnectProfiles
