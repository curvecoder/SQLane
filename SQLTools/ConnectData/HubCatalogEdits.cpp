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

#include "ConnectData/HubCatalogEdits.h"

#include "ConnectData/ConnectionFolders.h"
#include "ConnectData/HubCatalog.h"
#include "ConnectData/ProfileReference.h"

#include <algorithm>
#include <cstddef>
#include <cwctype>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ConnectProfiles {

namespace {

bool SameText(std::wstring_view left, std::wstring_view right)
{
    return std::equal(left.begin(), left.end(), right.begin(), right.end(), [](wchar_t one, wchar_t other) {
        return std::towlower(static_cast<std::wint_t>(one)) == std::towlower(static_cast<std::wint_t>(other));
    });
}

// The same connection for SQLane, which tells its profiles apart in the same way.
bool SameSignature(const ProfileSignature& left, const ProfileSignature& right)
{
    if (left.direct != right.direct || !SameText(left.user, right.user)) {
        return false;
    }
    if (!left.direct) {
        return SameText(left.alias, right.alias);
    }
    return SameText(left.host, right.host) && SameText(left.port, right.port) &&
           SameText(left.sid, right.sid);
}

std::wstring Trimmed(std::wstring_view text)
{
    const auto isSpace = [](wchar_t character) {
        return std::iswspace(static_cast<std::wint_t>(character)) != 0;
    };
    const std::wstring_view::const_iterator first = std::find_if_not(text.begin(), text.end(), isSpace);
    const std::wstring_view::const_iterator last =
        std::find_if_not(text.rbegin(), text.rend(), isSpace).base();
    return first < last ? std::wstring(first, last) : std::wstring();
}

std::wstring Quoted(const std::wstring& text)
{
    return L"\"" + text + L"\"";
}

std::wstring Shown(const FolderPath& folder)
{
    return folder.IsRoot() ? std::wstring(L"the root") : Quoted(folder.ToString());
}

bool IsDeclared(const HubCatalog& catalog, const FolderPath& folder)
{
    return std::any_of(catalog.folders.begin(), catalog.folders.end(),
                       [&folder](const FolderSettings& declared) { return declared.path == folder; });
}

// Declares `folder` when it is about to lose what made it shown, so that moving its content away does not
// remove it from the tree.
void KeepFolder(HubCatalog& catalog, const FolderPath& folder)
{
    if (!folder.IsRoot() && !IsDeclared(catalog, folder)) {
        catalog.folders.push_back(FolderSettings{folder, std::nullopt, L""});
    }
}

// The subfolder `name` of `parent` when it is free, or else the refusal to name it so.
struct ChildNaming {
    std::optional<FolderPath> child;
    EditRefusal refusal;
};

ChildNaming FreeChild(const HubCatalog& catalog, const FolderPath& parent, std::wstring_view name)
{
    const std::optional<FolderPath> child = parent.Child(Trimmed(name));
    if (!child) {
        return {std::nullopt, L"A folder name cannot be empty or hold a '/'."};
    }
    if (FolderExists(catalog, *child)) {
        return {std::nullopt, L"A folder named " + Quoted(child->Names().back()) + L" already exists in " +
                                  Shown(parent) + L"."};
    }
    return {child, std::nullopt};
}

// Moves `from` and everything within it to `to`, which is free.
void Rebase(HubCatalog& catalog, const FolderPath& from, const FolderPath& to)
{
    for (FolderSettings& folder : catalog.folders) {
        if (const std::optional<FolderPath> moved = folder.path.Rebased(from, to)) {
            folder.path = *moved;
        }
    }
    for (HubConnection& connection : catalog.connections) {
        if (const std::optional<FolderPath> moved = connection.folder.Rebased(from, to)) {
            connection.folder = *moved;
        }
    }
}

bool IsKnownClient(const HubCatalog& catalog, const std::wstring& name)
{
    return name.empty() || FindOracleClient(catalog.clients, name) != nullptr;
}

EditRefusal UnknownClient(const std::wstring& name)
{
    return L"The Oracle client " + Quoted(name) + L" is not in the list of Oracle clients.";
}

// The connections and folders that use the client `name`, as the user reads them.
std::vector<std::wstring> UsersOf(const HubCatalog& catalog, std::wstring_view name)
{
    std::vector<std::wstring> users;
    for (const HubConnection& connection : catalog.connections) {
        if (connection.client == name) {
            users.push_back(LabelOf(connection));
        }
    }
    for (const FolderSettings& folder : catalog.folders) {
        if (folder.defaultClient == name) {
            users.push_back(L"folder " + folder.path.ToString());
        }
    }
    return users;
}

// Another Hub, or this one before a reload, may have removed the folder since the user picked it.
std::wstring GoneFolder(const FolderPath& folder)
{
    return L"The folder " + Shown(folder) + L" is no longer in connections.xml.";
}

} // namespace

ConnectionKey KeyOf(const HubCatalog& catalog, std::size_t index)
{
    const ProfileSignature& signature = catalog.connections.at(index).signature;
    const auto end = catalog.connections.begin() + static_cast<std::ptrdiff_t>(index);
    const auto occurrence =
        std::count_if(catalog.connections.begin(), end, [&signature](const HubConnection& connection) {
            return SameSignature(connection.signature, signature);
        });
    return ConnectionKey{signature, static_cast<std::size_t>(occurrence)};
}

std::optional<std::size_t> FindConnection(const HubCatalog& catalog, const ConnectionKey& key)
{
    std::size_t seen = 0;
    for (std::size_t index = 0; index < catalog.connections.size(); ++index) {
        if (!SameSignature(catalog.connections.at(index).signature, key.signature)) {
            continue;
        }
        if (seen == key.occurrence) {
            return index;
        }
        ++seen;
    }
    return std::nullopt;
}

bool FolderExists(const HubCatalog& catalog, const FolderPath& folder)
{
    return folder.IsRoot() ||
           std::any_of(
               catalog.connections.begin(), catalog.connections.end(),
               [&folder](const HubConnection& connection) { return connection.folder.IsWithin(folder); }) ||
           std::any_of(catalog.folders.begin(), catalog.folders.end(),
                       [&folder](const FolderSettings& declared) { return declared.path.IsWithin(folder); });
}

std::vector<FolderPath> ShownFolders(const HubCatalog& catalog)
{
    const FolderNode root = BuildHubTree(catalog.folders, catalog.connections);
    std::vector<FolderPath> folders;
    // A list of the folders still to visit rather than a recursion, which the strict rules refuse; the
    // subfolders go in backwards, so that the first is taken next.
    std::vector<const FolderNode*> pending{&root};
    while (!pending.empty()) {
        const FolderNode* node = pending.back();
        pending.pop_back();
        folders.push_back(node->path);
        std::transform(node->folders.rbegin(), node->folders.rend(), std::back_inserter(pending),
                       [](const FolderNode& folder) { return &folder; });
    }
    return folders;
}

std::vector<MoveTarget> ConnectionMoveTargets(const HubCatalog& catalog, const FolderPath& current)
{
    const std::vector<FolderPath> folders = ShownFolders(catalog);
    std::vector<MoveTarget> targets;
    targets.reserve(folders.size());
    std::transform(folders.begin(), folders.end(), std::back_inserter(targets),
                   [&current](const FolderPath& folder) { return MoveTarget{folder, folder == current}; });
    return targets;
}

std::vector<MoveTarget> FolderMoveTargets(const HubCatalog& catalog, const FolderPath& folder)
{
    std::vector<MoveTarget> targets = ConnectionMoveTargets(catalog, folder.Parent());
    targets.erase(
        std::remove_if(targets.begin(), targets.end(),
                       [&folder](const MoveTarget& target) { return target.folder.IsWithin(folder); }),
        targets.end());
    return targets;
}

EditRefusal CreateFolder(HubCatalog& catalog, const FolderPath& parent, std::wstring_view name)
{
    const ChildNaming naming = FreeChild(catalog, parent, name);
    if (!naming.child) {
        return naming.refusal;
    }
    catalog.folders.push_back(FolderSettings{*naming.child, std::nullopt, L""});
    return std::nullopt;
}

EditRefusal RenameFolder(HubCatalog& catalog, const FolderPath& folder, std::wstring_view name)
{
    if (folder.IsRoot()) {
        return L"The root cannot be renamed.";
    }
    if (!FolderExists(catalog, folder)) {
        return GoneFolder(folder);
    }
    if (folder.Names().back() == Trimmed(name)) {
        return std::nullopt;
    }
    const ChildNaming naming = FreeChild(catalog, folder.Parent(), name);
    if (!naming.child) {
        return naming.refusal;
    }
    Rebase(catalog, folder, *naming.child);
    return std::nullopt;
}

EditRefusal MoveFolder(HubCatalog& catalog, const FolderPath& folder, const FolderPath& parent)
{
    if (folder.IsRoot()) {
        return L"The root cannot be moved.";
    }
    if (!FolderExists(catalog, folder)) {
        return GoneFolder(folder);
    }
    if (parent.IsWithin(folder)) {
        return L"A folder cannot be moved into itself.";
    }
    if (parent == folder.Parent()) {
        return std::nullopt;
    }
    const ChildNaming naming = FreeChild(catalog, parent, folder.Names().back());
    if (!naming.child) {
        return naming.refusal;
    }
    KeepFolder(catalog, folder.Parent());
    KeepFolder(catalog, folder);
    Rebase(catalog, folder, *naming.child);
    return std::nullopt;
}

EditRefusal DeleteFolder(HubCatalog& catalog, const FolderPath& folder)
{
    if (folder.IsRoot()) {
        return L"The root cannot be deleted.";
    }
    if (!FolderExists(catalog, folder)) {
        return GoneFolder(folder);
    }
    const FolderPath parent = folder.Parent();
    KeepFolder(catalog, parent);
    std::vector<FolderSettings> kept;
    kept.reserve(catalog.folders.size());
    // A subfolder that meets a folder of the same name merges with it, which keeps its own settings.
    const auto isTaken = [&catalog, &folder, &kept](const FolderPath& path) {
        const auto samePath = [&path](const FolderSettings& settings) { return settings.path == path; };
        return std::any_of(kept.begin(), kept.end(), samePath) ||
               std::any_of(catalog.folders.begin(), catalog.folders.end(),
                           [&folder, &samePath](const FolderSettings& other) {
                               return !other.path.IsWithin(folder) && samePath(other);
                           });
    };
    for (const FolderSettings& declared : catalog.folders) {
        const std::optional<FolderPath> moved = declared.path.Rebased(folder, parent);
        if (!moved) {
            kept.push_back(declared);
        } else if (declared.path != folder && !isTaken(*moved)) {
            kept.push_back(FolderSettings{*moved, declared.color, declared.defaultClient});
        }
    }
    catalog.folders = std::move(kept);
    for (HubConnection& connection : catalog.connections) {
        if (const std::optional<FolderPath> moved = connection.folder.Rebased(folder, parent)) {
            connection.folder = *moved;
        }
    }
    return std::nullopt;
}

EditRefusal MoveConnection(HubCatalog& catalog, std::size_t index, const FolderPath& folder)
{
    if (index >= catalog.connections.size()) {
        return L"The connection is no longer in connections.xml.";
    }
    HubConnection& connection = catalog.connections.at(index);
    if (connection.folder == folder) {
        return std::nullopt;
    }
    KeepFolder(catalog, connection.folder);
    connection.folder = folder;
    if (connection.client.empty()) {
        connection.client = InheritedDefaultClient(catalog.folders, folder);
    }
    return std::nullopt;
}

EditRefusal SetFolderLook(HubCatalog& catalog, const FolderPath& folder, const FolderLook& look)
{
    if (folder.IsRoot() || !FolderExists(catalog, folder)) {
        return GoneFolder(folder);
    }
    if (!IsKnownClient(catalog, look.defaultClient)) {
        return UnknownClient(look.defaultClient);
    }
    KeepFolder(catalog, folder);
    for (FolderSettings& declared : catalog.folders) {
        if (declared.path == folder) {
            declared.color = look.color;
            declared.defaultClient = look.defaultClient;
        }
    }
    return std::nullopt;
}

EditRefusal SetConnectionClient(HubCatalog& catalog, std::size_t index, const ConnectionClient& setting)
{
    if (index >= catalog.connections.size()) {
        return L"The connection is no longer in connections.xml.";
    }
    if (!IsKnownClient(catalog, setting.client)) {
        return UnknownClient(setting.client);
    }
    HubConnection& connection = catalog.connections.at(index);
    connection.client = setting.client;
    connection.nlsLang = Trimmed(setting.nlsLang);
    return std::nullopt;
}

EditRefusal SaveOracleClient(HubCatalog& catalog, std::wstring_view originalName, const OracleClient& client)
{
    OracleClient saved = client;
    saved.name = Trimmed(client.name);
    if (saved.name.empty()) {
        return L"An Oracle client needs a name.";
    }
    const auto original =
        std::find_if(catalog.clients.begin(), catalog.clients.end(),
                     [originalName](const OracleClient& known) { return known.name == originalName; });
    if (!originalName.empty() && original == catalog.clients.end()) {
        return L"The Oracle client " + Quoted(std::wstring(originalName)) +
               L" is no longer in connections.xml.";
    }
    if (saved.name != originalName && FindOracleClient(catalog.clients, saved.name) != nullptr) {
        return L"An Oracle client named " + Quoted(saved.name) + L" already exists.";
    }
    if (originalName.empty()) {
        catalog.clients.push_back(saved);
        return std::nullopt;
    }
    *original = saved;
    for (HubConnection& connection : catalog.connections) {
        connection.client = connection.client == originalName ? saved.name : connection.client;
    }
    for (FolderSettings& folder : catalog.folders) {
        folder.defaultClient = folder.defaultClient == originalName ? saved.name : folder.defaultClient;
    }
    return std::nullopt;
}

EditRefusal RemoveOracleClient(HubCatalog& catalog, std::wstring_view name)
{
    const auto found = std::find_if(catalog.clients.begin(), catalog.clients.end(),
                                    [name](const OracleClient& known) { return known.name == name; });
    if (found == catalog.clients.end()) {
        return L"The Oracle client " + Quoted(std::wstring(name)) + L" is no longer in connections.xml.";
    }
    const std::vector<std::wstring> users = UsersOf(catalog, name);
    if (!users.empty()) {
        std::wstring refusal = L"The Oracle client " + Quoted(std::wstring(name)) + L" is still used by:";
        for (const std::wstring& user : users) {
            refusal += L"\n- " + user;
        }
        return refusal;
    }
    catalog.clients.erase(found);
    return std::nullopt;
}

} // namespace ConnectProfiles
