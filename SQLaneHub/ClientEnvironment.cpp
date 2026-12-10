#include "stdafx.h"
#include "ClientEnvironment.h"

#include "ConnectData/LaunchEnvironment.h"

#include <cwchar>
#include <utility>
#include <vector>

std::wstring ClientEnvironmentBlock(const ConnectProfiles::OracleClient& client, std::wstring_view connectionNlsLang)
{
    wchar_t* strings = ::GetEnvironmentStringsW();
    if (!strings)
        return LaunchEnvironment::ToBlock(LaunchEnvironment::NameClient(LaunchEnvironment::ForClient({}, client, connectionNlsLang), client.name));
    const wchar_t* end = strings;
    while (*end)
        end += wcslen(end) + 1;
    std::vector<LaunchEnvironment::Variable> inherited = LaunchEnvironment::ParseBlock(std::wstring_view(strings, static_cast<std::size_t>(end - strings)));
    ::FreeEnvironmentStringsW(strings);
    return LaunchEnvironment::ToBlock(LaunchEnvironment::NameClient(LaunchEnvironment::ForClient(std::move(inherited), client, connectionNlsLang), client.name));
}
