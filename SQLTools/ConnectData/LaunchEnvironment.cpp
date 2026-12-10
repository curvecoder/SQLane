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

#include "ConnectData/LaunchEnvironment.h"

#include "ConnectData/ClientSelection.h"
#include "ConnectData/ConnectionFolders.h"

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <vector>

namespace LaunchEnvironment {

namespace {

// Windows compares variable names in upper case, without the locale (CreateProcess documentation).
wchar_t Upper(wchar_t c)
{
    return c >= L'a' && c <= L'z' ? static_cast<wchar_t>(c - L'a' + L'A') : c;
}

bool SameName(std::wstring_view left, std::wstring_view right)
{
    return left.size() == right.size() &&
           std::equal(left.begin(), left.end(), right.begin(),
                      [](wchar_t l, wchar_t r) { return Upper(l) == Upper(r); });
}

// Two names that differ only in case keep a fixed order, so that the block does not depend on the sort.
bool NameBefore(const Variable& left, const Variable& right)
{
    const auto upperLess = [](wchar_t l, wchar_t r) { return Upper(l) < Upper(r); };
    if (std::lexicographical_compare(left.name.begin(), left.name.end(), right.name.begin(), right.name.end(),
                                     upperLess)) {
        return true;
    }
    if (std::lexicographical_compare(right.name.begin(), right.name.end(), left.name.begin(), left.name.end(),
                                     upperLess)) {
        return false;
    }
    return left.name < right.name;
}

Variable* Find(std::vector<Variable>& variables, std::wstring_view name)
{
    const auto found = std::find_if(variables.begin(), variables.end(), [name](const Variable& variable) {
        return SameName(variable.name, name);
    });
    return found == variables.end() ? nullptr : &*found;
}

void Set(std::vector<Variable>& variables, const wchar_t* name, const std::wstring& value)
{
    if (value.empty()) {
        return;
    }
    if (Variable* existing = Find(variables, name)) {
        existing->value = value;
    } else {
        variables.push_back(Variable{name, value});
    }
}

} // namespace

std::vector<Variable> ParseBlock(std::wstring_view block)
{
    std::vector<Variable> variables;
    while (!block.empty() && block.front() != L'\0') {
        const std::size_t end = block.find(L'\0');
        const std::wstring_view entry = block.substr(0, end);
        // The search starts after the first character: the name of a drive's current directory starts with
        // '='.
        const std::size_t equal = entry.find(L'=', 1);
        if (equal == std::wstring_view::npos) {
            variables.push_back(Variable{std::wstring(entry), std::wstring()});
        } else {
            variables.push_back(
                Variable{std::wstring(entry.substr(0, equal)), std::wstring(entry.substr(equal + 1))});
        }
        if (end == std::wstring_view::npos) {
            break;
        }
        block.remove_prefix(end + 1);
    }
    return variables;
}

std::vector<Variable> ForClient(std::vector<Variable> inherited, const ConnectProfiles::OracleClient& client,
                                std::wstring_view connectionNlsLang)
{
    if (!client.binFolder.empty()) {
        if (Variable* path = Find(inherited, L"PATH")) {
            path->value = path->value.empty() ? client.binFolder : client.binFolder + L';' + path->value;
        } else {
            inherited.push_back(Variable{L"PATH", client.binFolder});
        }
    }
    Set(inherited, L"ORACLE_HOME", client.oracleHome);
    Set(inherited, L"TNS_ADMIN", client.tnsAdmin);
    Set(inherited, L"NLS_LANG", connectionNlsLang.empty() ? client.nlsLang : std::wstring(connectionNlsLang));
    return inherited;
}

std::vector<Variable> NameClient(std::vector<Variable> variables, std::wstring_view clientName)
{
    if (clientName.empty()) {
        variables.erase(std::remove_if(variables.begin(), variables.end(),
                                       [](const Variable& variable) {
                                           return SameName(variable.name, ClientSelection::ClientVariable);
                                       }),
                        variables.end());
        return variables;
    }
    if (Variable* existing = Find(variables, ClientSelection::ClientVariable)) {
        existing->value = std::wstring(clientName);
    } else {
        variables.push_back(
            Variable{std::wstring(ClientSelection::ClientVariable), std::wstring(clientName)});
    }
    return variables;
}

std::wstring ToBlock(const std::vector<Variable>& variables)
{
    // Pointers are sorted rather than the variables, which are not moved around.
    std::vector<const Variable*> sorted(variables.size());
    std::transform(variables.begin(), variables.end(), sorted.begin(),
                   [](const Variable& variable) { return &variable; });
    std::sort(sorted.begin(), sorted.end(),
              [](const Variable* left, const Variable* right) { return NameBefore(*left, *right); });
    std::wstring block;
    for (const Variable* variable : sorted) {
        block += variable->name;
        block += L'=';
        block += variable->value;
        block += L'\0';
    }
    if (block.empty()) {
        block += L'\0';
    }
    block += L'\0';
    return block;
}

} // namespace LaunchEnvironment
