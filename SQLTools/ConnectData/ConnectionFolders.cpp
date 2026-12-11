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

#include "ConnectData/ConnectionFolders.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ConnectProfiles {

namespace {

constexpr wchar_t kSeparator = L'/';

std::wstring_view Trimmed(std::wstring_view text)
{
    const auto isSpace = [](wchar_t c) { return c == L' ' || c == L'\t'; };
    while (!text.empty() && isSpace(text.front())) {
        text.remove_prefix(1);
    }
    while (!text.empty() && isSpace(text.back())) {
        text.remove_suffix(1);
    }
    return text;
}

std::optional<std::uint8_t> HexDigit(wchar_t c)
{
    if (c >= L'0' && c <= L'9') {
        return static_cast<std::uint8_t>(c - L'0');
    }
    if (c >= L'A' && c <= L'F') {
        return static_cast<std::uint8_t>(c - L'A' + 10);
    }
    if (c >= L'a' && c <= L'f') {
        return static_cast<std::uint8_t>(c - L'a' + 10);
    }
    return std::nullopt;
}

std::optional<std::uint8_t> HexByte(std::wstring_view digits)
{
    const std::optional<std::uint8_t> high = HexDigit(digits.at(0));
    const std::optional<std::uint8_t> low = HexDigit(digits.at(1));
    if (!high || !low) {
        return std::nullopt;
    }
    return static_cast<std::uint8_t>((*high * 16) + *low);
}

// The setting of the nearest folder from `path` up to the root for which `pick` returns a value.
template <class Value, class Pick>
std::optional<Value> Inherited(const std::vector<FolderSettings>& folders, FolderPath path, Pick pick)
{
    for (;;) {
        const auto found = std::find_if(folders.begin(), folders.end(),
                                        [&path](const FolderSettings& f) { return f.path == path; });
        if (found != folders.end()) {
            if (std::optional<Value> value = pick(*found)) {
                return value;
            }
        }
        if (path.IsRoot()) {
            return std::nullopt;
        }
        path = path.Parent();
    }
}

// The node of `path` below `root`, created with its ancestors when missing.
FolderNode& NodeOf(FolderNode& root, const FolderPath& path)
{
    FolderNode* node = &root;
    for (std::size_t depth = 1; depth <= path.Names().size(); ++depth) {
        const FolderPath current = path.Ancestor(depth);
        const auto found =
            std::find_if(node->folders.begin(), node->folders.end(),
                         [&current](const FolderNode& child) { return child.path == current; });
        if (found != node->folders.end()) {
            node = &*found;
            continue;
        }
        node->folders.push_back(FolderNode{current, {}, {}});
        node = &node->folders.back();
    }
    return *node;
}

std::wstring Value(const AttributeReader& attribute, std::string_view name)
{
    return attribute(name).value_or(std::wstring());
}

void AddIfSet(Attributes& attributes, const char* name, const std::wstring& value)
{
    if (!value.empty()) {
        attributes.emplace_back(name, value);
    }
}

} // namespace

FolderPath FolderPath::Parse(std::wstring_view text)
{
    std::vector<std::wstring> names;
    while (!text.empty()) {
        const std::size_t end = text.find(kSeparator);
        const std::wstring_view name = Trimmed(text.substr(0, end));
        if (!name.empty()) {
            names.emplace_back(name);
        }
        if (end == std::wstring_view::npos) {
            break;
        }
        text.remove_prefix(end + 1);
    }
    return FolderPath(std::move(names));
}

std::wstring FolderPath::ToString() const
{
    std::wstring text;
    for (const std::wstring& name : m_names) {
        if (!text.empty()) {
            text += kSeparator;
        }
        text += name;
    }
    return text;
}

FolderPath FolderPath::Ancestor(std::size_t depth) const
{
    const std::size_t kept = std::min(depth, m_names.size());
    return FolderPath(std::vector<std::wstring>(
        m_names.begin(), std::next(m_names.begin(), static_cast<std::ptrdiff_t>(kept))));
}

FolderPath FolderPath::Parent() const
{
    if (m_names.empty()) {
        return {};
    }
    return FolderPath(std::vector<std::wstring>(m_names.begin(), std::prev(m_names.end())));
}

std::optional<FolderPath> FolderPath::Child(std::wstring_view name) const
{
    const std::wstring_view trimmed = Trimmed(name);
    if (trimmed.empty() || trimmed.find(kSeparator) != std::wstring_view::npos) {
        return std::nullopt;
    }
    std::vector<std::wstring> names = m_names;
    names.emplace_back(trimmed);
    return FolderPath(std::move(names));
}

bool FolderPath::IsWithin(const FolderPath& ancestor) const
{
    return ancestor.m_names.size() <= m_names.size() &&
           std::equal(ancestor.m_names.begin(), ancestor.m_names.end(), m_names.begin());
}

std::optional<FolderPath> FolderPath::Rebased(const FolderPath& from, const FolderPath& to) const
{
    if (!IsWithin(from)) {
        return std::nullopt;
    }
    std::vector<std::wstring> names = to.m_names;
    names.insert(names.end(), std::next(m_names.begin(), static_cast<std::ptrdiff_t>(from.m_names.size())),
                 m_names.end());
    return FolderPath(std::move(names));
}

bool IsShownIn(std::wstring_view connectionFolder, const std::optional<FolderPath>& shown)
{
    return !shown || FolderPath::Parse(connectionFolder).IsWithin(*shown);
}

std::wstring FolderOfNewConnection(const std::optional<FolderPath>& shown, std::wstring_view derivedFrom)
{
    return shown ? shown->ToString() : std::wstring(derivedFrom);
}

std::optional<FolderColor> FolderColor::Parse(std::wstring_view text)
{
    if (text.size() != 7 || text.front() != L'#') {
        return std::nullopt;
    }
    const std::optional<std::uint8_t> red = HexByte(text.substr(1, 2));
    const std::optional<std::uint8_t> green = HexByte(text.substr(3, 2));
    const std::optional<std::uint8_t> blue = HexByte(text.substr(5, 2));
    if (!red || !green || !blue) {
        return std::nullopt;
    }
    return FolderColor{*red, *green, *blue};
}

std::wstring FolderColor::ToString() const
{
    constexpr std::wstring_view kDigits = L"0123456789ABCDEF";
    std::wstring text(1, L'#');
    for (const std::uint8_t component : {red, green, blue}) {
        text += kDigits.at(component / 16);
        text += kDigits.at(component % 16);
    }
    return text;
}

std::optional<FolderColor> InheritedColor(const std::vector<FolderSettings>& folders, const FolderPath& path)
{
    return Inherited<FolderColor>(folders, path, [](const FolderSettings& folder) { return folder.color; });
}

std::wstring EffectiveClient(std::wstring_view ownClient, const std::vector<FolderSettings>& folders,
                             const FolderPath& folder)
{
    return ownClient.empty() ? InheritedDefaultClient(folders, folder) : std::wstring(ownClient);
}

std::wstring InheritedDefaultClient(const std::vector<FolderSettings>& folders, const FolderPath& path)
{
    return Inherited<std::wstring>(folders, path,
                                   [](const FolderSettings& folder) -> std::optional<std::wstring> {
                                       if (folder.defaultClient.empty()) {
                                           return std::nullopt;
                                       }
                                       return folder.defaultClient;
                                   })
        .value_or(std::wstring());
}

FolderNode BuildTree(const std::vector<FolderSettings>& declaredFolders,
                     const std::vector<FolderPath>& connectionFolders)
{
    // Created in the order of their paths, a parent comes before its subfolders and each folder's
    // subfolders come sorted by name.
    std::vector<FolderPath> paths = connectionFolders;
    std::transform(declaredFolders.begin(), declaredFolders.end(), std::back_inserter(paths),
                   [](const FolderSettings& folder) { return folder.path; });
    std::sort(paths.begin(), paths.end());
    FolderNode root;
    for (const FolderPath& path : paths) {
        NodeOf(root, path);
    }
    for (std::size_t connection = 0; connection < connectionFolders.size(); ++connection) {
        NodeOf(root, connectionFolders.at(connection)).connections.push_back(connection);
    }
    return root;
}

std::optional<FolderSettings> ReadFolder(const AttributeReader& attribute)
{
    const std::optional<std::wstring> path = attribute("Path");
    if (!path) {
        return std::nullopt;
    }
    FolderSettings folder{FolderPath::Parse(*path), std::nullopt, Value(attribute, "DefaultClient")};
    if (folder.path.IsRoot()) {
        return std::nullopt;
    }
    if (const std::optional<std::wstring> color = attribute("Color")) {
        folder.color = FolderColor::Parse(*color);
    }
    return folder;
}

Attributes WriteFolder(const FolderSettings& folder)
{
    Attributes attributes{{"Path", folder.path.ToString()}};
    if (folder.color) {
        attributes.emplace_back("Color", folder.color->ToString());
    }
    AddIfSet(attributes, "DefaultClient", folder.defaultClient);
    return attributes;
}

std::optional<OracleClient> ReadOracleClient(const AttributeReader& attribute)
{
    const std::wstring name(Trimmed(Value(attribute, "Name")));
    if (name.empty()) {
        return std::nullopt;
    }
    return OracleClient{name, Value(attribute, "BinFolder"), Value(attribute, "OracleHome"),
                        Value(attribute, "TnsAdmin"), Value(attribute, "NlsLang")};
}

Attributes WriteOracleClient(const OracleClient& client)
{
    Attributes attributes{{"Name", client.name}};
    AddIfSet(attributes, "BinFolder", client.binFolder);
    AddIfSet(attributes, "OracleHome", client.oracleHome);
    AddIfSet(attributes, "TnsAdmin", client.tnsAdmin);
    AddIfSet(attributes, "NlsLang", client.nlsLang);
    return attributes;
}

const OracleClient* FindOracleClient(const std::vector<OracleClient>& clients, std::wstring_view name)
{
    const auto found = std::find_if(clients.begin(), clients.end(),
                                    [name](const OracleClient& client) { return client.name == name; });
    return found == clients.end() ? nullptr : &*found;
}

Attributes HubPlacementOf(const AttributeReader& element)
{
    Attributes placement;
    for (const std::string_view name : HubPlacementAttributes) {
        if (std::optional<std::wstring> value = element(name)) {
            placement.emplace_back(std::string(name), std::move(*value));
        }
    }
    return placement;
}

} // namespace ConnectProfiles
