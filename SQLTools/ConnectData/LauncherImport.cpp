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

#include "ConnectData/LauncherImport.h"

#include "ConnectData/ConnectionFolders.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ConnectProfiles {

namespace {

std::wstring ValueOf(const AttributeReader& attribute, std::string_view name)
{
    return attribute(name).value_or(std::wstring());
}

std::wstring Trimmed(const std::wstring& text)
{
    constexpr std::wstring_view blanks = L" \t\r\n";
    const std::size_t first = text.find_first_not_of(blanks);
    if (first == std::wstring::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(blanks) - first + 1);
}

bool Listed(const std::vector<OracleClient>& clients, const std::wstring& name)
{
    return FindOracleClient(clients, name) != nullptr;
}

std::wstring Joined(const std::vector<std::wstring>& names)
{
    std::wstring text;
    for (const std::wstring& name : names) {
        text.append(text.empty() ? L"" : L", ").append(name);
    }
    return text;
}

std::vector<std::wstring> NamesOf(const std::vector<OracleClient>& clients)
{
    std::vector<std::wstring> names;
    names.reserve(clients.size());
    std::transform(clients.begin(), clients.end(), std::back_inserter(names),
                   [](const OracleClient& client) { return client.name; });
    return names;
}

} // namespace

std::optional<OracleClient> ReadLauncherProgram(const AttributeReader& attribute)
{
    std::wstring name = Trimmed(ValueOf(attribute, "name"));
    if (name.empty()) {
        return std::nullopt;
    }
    return OracleClient{std::move(name), ValueOf(attribute, "oracle_bin_path"),
                        ValueOf(attribute, "oracle_home"), ValueOf(attribute, "tns_admin"),
                        ValueOf(attribute, "nls_lang")};
}

LauncherImport ImportLauncherPrograms(const std::vector<OracleClient>& clients, const LauncherFile& file)
{
    LauncherImport import;
    for (const OracleClient& program : file.programs) {
        if (Listed(clients, program.name) || Listed(import.added, program.name)) {
            import.skipped.push_back(program.name);
        } else {
            import.added.push_back(program);
        }
    }
    return import;
}

bool IsUtf8Encoding(std::string_view declared)
{
    constexpr std::string_view utf8 = "utf-8";
    return declared.size() == utf8.size() &&
           std::equal(declared.begin(), declared.end(), utf8.begin(), [](char left, char right) {
               return std::tolower(static_cast<unsigned char>(left)) == static_cast<unsigned char>(right);
           });
}

std::wstring DescribeLauncherImport(const LauncherImport& import)
{
    if (import.added.empty() && import.skipped.empty()) {
        return L"The file holds no <program> entry with a name.";
    }
    std::wstring text = import.added.empty() ? L"No client imported."
                                             : L"Clients imported: " + Joined(NamesOf(import.added)) + L".";
    if (!import.skipped.empty()) {
        text += L"\r\nAlready in the list, left as they were: " + Joined(import.skipped) + L".";
    }
    return text;
}

} // namespace ConnectProfiles
