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

// An argument as CommandLineToArgvW reads it back: between quotes, a quote escaped by a backslash, and the
// backslashes before a quote, or before the closing one, doubled.
std::wstring Quoted(std::wstring_view argument)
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

} // namespace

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

std::wstring SQLaneCommandLine(std::wstring_view executable, const ProfileReference& reference)
{
    return Quoted(executable) + L" " + Quoted(L"/profile=" + reference.ToString());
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
