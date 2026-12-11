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
#include <cstdint>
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
        std::stable_sort(node->connections.begin(), node->connections.end(),
                         [&sortKeys](std::size_t left, std::size_t right) {
                             return sortKeys.at(left) < sortKeys.at(right);
                         });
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
    while (first < end && blank(search.at(first))) {
        ++first;
    }
    while (end > first && blank(search.at(end - 1))) {
        --end;
    }
    if (first == end) {
        return BuildHubTree(declaredFolders, connections);
    }
    const std::wstring wanted = Folded(std::wstring(search.substr(first, end - first)));
    std::vector<std::size_t> kept;
    std::vector<HubConnection> matching;
    for (std::size_t index = 0; index < connections.size(); ++index) {
        const HubConnection& connection = connections.at(index);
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
                       [&kept](std::size_t index) { return kept.at(index); });
        std::transform(node->folders.begin(), node->folders.end(), std::back_inserter(pending),
                       [](FolderNode& folder) { return &folder; });
    }
    return root;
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

std::optional<std::wstring> SQLaneTitleConnection(std::wstring_view title)
{
    // The title starts with the connection, user@database, or with "SQLane" when not connected; the parts
    // after it (workspace, document) are joined by " - ". The SQLanes before the short title wrote
    // "<connection> - SQLane <version>", read the same way.
    const std::wstring_view first = title.substr(0, title.find(L" - "));
    if (first.find(L'@') == std::wstring_view::npos) {
        return std::nullopt;
    }
    return std::wstring(first);
}

std::wstring SQLaneFrameTitle(std::wstring_view connection, std::wstring_view workspace, bool automated)
{
    std::wstring title(connection.empty() ? std::wstring_view(L"SQLane") : connection);
    if (!workspace.empty()) {
        title.append(L" - {").append(workspace).append(L"}");
    }
    if (automated) {
        title.append(L" (Automated)");
    }
    return title;
}

std::vector<SessionRow> SessionRows(const std::vector<SessionWindow>& windows,
                                    const std::vector<StartedSession>& started)
{
    const auto windowOf = [&windows](std::uint32_t processId) {
        return std::find_if(windows.begin(), windows.end(), [processId](const SessionWindow& window) {
            return window.processId == processId;
        });
    };
    std::vector<SessionRow> rows;
    rows.reserve(windows.size() + started.size());
    for (const StartedSession& session : started) {
        const auto window = windowOf(session.processId);
        const std::optional<std::wstring> connection =
            window != windows.end() ? SQLaneTitleConnection(window->title) : std::nullopt;
        rows.push_back(SessionRow{session.processId, connection.value_or(session.label), session.color});
    }
    std::vector<SessionWindow> others;
    std::copy_if(
        windows.begin(), windows.end(), std::back_inserter(others), [&started](const SessionWindow& window) {
            return std::none_of(started.begin(), started.end(), [&window](const StartedSession& session) {
                return session.processId == window.processId;
            });
        });
    std::sort(others.begin(), others.end(), [](const SessionWindow& left, const SessionWindow& right) {
        return left.processId < right.processId;
    });
    std::transform(others.begin(), others.end(), std::back_inserter(rows), [](const SessionWindow& window) {
        return SessionRow{window.processId,
                          SQLaneTitleConnection(window.title).value_or(L"SQLane (not connected)"),
                          std::nullopt};
    });
    return rows;
}

std::vector<SessionRow> FilterSessionRows(const std::vector<SessionRow>& rows, std::wstring_view filter)
{
    std::vector<std::wstring> words;
    std::wstring word;
    for (const wchar_t c : filter) {
        if (std::iswspace(std::char_traits<wchar_t>::to_int_type(c)) == 0) {
            word += c;
            continue;
        }
        if (!word.empty()) {
            words.push_back(Folded(word));
            word.clear();
        }
    }
    if (!word.empty()) {
        words.push_back(Folded(word));
    }
    std::vector<SessionRow> kept;
    std::copy_if(rows.begin(), rows.end(), std::back_inserter(kept), [&words](const SessionRow& row) {
        const std::wstring label = Folded(row.label);
        return std::all_of(words.begin(), words.end(), [&label](const std::wstring& part) {
            return label.find(part) != std::wstring::npos;
        });
    });
    return kept;
}

} // namespace ConnectProfiles
