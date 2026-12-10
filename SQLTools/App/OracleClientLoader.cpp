/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2020 Aleksey Kochetov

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

#include "stdafx.h"
#include "App/OracleClientLoader.h"

#include "ConnectData/ClientSelection.h"
#include "ConnectData/HubCatalog.h"
#include "ConnectData/LaunchEnvironment.h"
#include "ConnectData/ProfileReference.h"
#include "OCI8/Connect.h"

#include <array>
#include <cwchar>
#include <optional>

namespace
{
    using ConnectProfiles::OracleClient;
    using LaunchEnvironment::Variable;

    // The variables a client changes: the only ones Prepare sets or removes.
    const std::array<const wchar_t*, 5> kClientVariables =
        { L"PATH", L"ORACLE_HOME", L"TNS_ADMIN", L"NLS_LANG", ClientSelection::ClientVariable.data() };

    std::vector<Variable> ProcessEnvironment ()
    {
        wchar_t* strings = ::GetEnvironmentStringsW();
        if (!strings)
            return {};
        const wchar_t* end = strings;
        while (*end)
            end += wcslen(end) + 1;
        std::vector<Variable> variables = LaunchEnvironment::ParseBlock(std::wstring_view(strings, static_cast<std::size_t>(end - strings)));
        ::FreeEnvironmentStringsW(strings);
        return variables;
    }

    // Captured before Prepare first changes anything: a client applied over another would otherwise keep
    // the values the first one set and the second leaves empty.
    const std::vector<Variable>& StartEnvironment ()
    {
        static const std::vector<Variable> environment = ProcessEnvironment();
        return environment;
    }

    std::wstring Preset ()
    {
        for (const Variable& variable : StartEnvironment())
            if (_wcsicmp(variable.name.c_str(), ClientSelection::ClientVariable.data()) == 0)
                return variable.value;
        return std::wstring();
    }

    // The client this SQLane has committed to: the one given by the Hub until a connection decides.
    std::wstring& CurrentClient ()
    {
        static std::wstring current = Preset();
        return current;
    }

    std::vector<Variable> EnvironmentFor (const OracleClient& client, const std::wstring& nlsLang)
    {
        return LaunchEnvironment::NameClient(LaunchEnvironment::ForClient(StartEnvironment(), client, nlsLang), client.name);
    }

    void Apply (const std::vector<Variable>& target)
    {
        for (const wchar_t* name : kClientVariables)
        {
            const Variable* found = nullptr;
            for (const Variable& variable : target)
                if (_wcsicmp(variable.name.c_str(), name) == 0)
                    found = &variable;
            ::SetEnvironmentVariableW(name, found ? found->value.c_str() : nullptr);
        }
    }

    OracleClient ClientNamed (const std::wstring& name, const std::vector<OracleClient>& clients)
    {
        const OracleClient* found = ConnectProfiles::FindOracleClient(clients, name);
        return found ? *found : OracleClient{};
    }
}

namespace OracleClientLoader
{

std::wstring ClientNameOf (const ConnectEntry& entry, const ConnectData& data)
{
    return ConnectProfiles::EffectiveClient(entry.GetClient(), data.GetFolders(), ConnectProfiles::FolderPath::Parse(entry.GetFolder()));
}

Outcome Prepare (const ConnectEntry& entry, const ConnectData& data)
{
    const bool loaded = OciConnect::IsClientLoaded();
    const std::wstring wanted = ClientNameOf(entry, data);
    const OracleClient client = ClientNamed(wanted, data.GetOracleClients());
    const ClientSelection::Decision decision = ClientSelection::Decide(wanted, !client.name.empty(),
        loaded ? std::optional<std::wstring>(CurrentClient()) : std::nullopt, Preset());

    if (decision.step == ClientSelection::Step::OpenElsewhere)
        return Outcome::OtherClient;

    if (!loaded)
    {
        // Kept, the environment is that of the start, where the client given by the Hub already is, with
        // the NLS_LANG of the connection if it has one.
        OracleClient applied;
        if (decision.step == ClientSelection::Step::ApplyClient)
            applied = client;
        else
            applied.name = decision.clientAfter;
        Apply(EnvironmentFor(applied, entry.GetNlsLang()));
    }
    CurrentClient() = decision.clientAfter;
    return Outcome::Ready;
}

std::wstring LoadedClientLabel ()
{
    const std::wstring& current = CurrentClient();
    return current.empty() ? std::wstring(L"the Oracle client found on PATH") : L"the Oracle client \"" + current + L"\"";
}

bool OpenInNewSQLane (const ConnectEntry& entry, const ConnectData& data, std::wstring& error)
{
    ConnectProfiles::ProfileSignature signature;
    signature.user = entry.GetUser();
    signature.direct = entry.GetDirect();
    signature.alias = entry.GetAlias();
    signature.host = entry.GetHost();
    signature.port = entry.GetPort();
    signature.sid = entry.GetSid();

    wchar_t executable[MAX_PATH] = {};
    ::GetModuleFileNameW(nullptr, executable, MAX_PATH);
    std::wstring command = ConnectProfiles::SQLaneCommandLine(executable, ConnectProfiles::ProfileReference::Of(signature));
    std::wstring environment = LaunchEnvironment::ToBlock(EnvironmentFor(ClientNamed(ClientNameOf(entry, data), data.GetOracleClients()), entry.GetNlsLang()));

    STARTUPINFOW startup = {};
    startup.cb = sizeof startup;
    PROCESS_INFORMATION process = {};
    if (!::CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_UNICODE_ENVIRONMENT,
                          environment.data(), nullptr, &startup, &process))
    {
        error = L"Cannot start \"" + std::wstring(executable) + L"\" (error " + std::to_wstring(::GetLastError()) + L").";
        return false;
    }
    ::CloseHandle(process.hThread);
    ::CloseHandle(process.hProcess);
    return true;
}

}
