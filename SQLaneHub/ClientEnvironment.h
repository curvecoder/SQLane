// The environment block of a process the Hub starts for an Oracle client: a SQLane on a connection, or
// the probe of the Test button, which must find the client as that SQLane would.

#pragma once

#include "ConnectData/ConnectionFolders.h"

#include <string>
#include <string_view>

// The Hub's own environment with the variables of `client` (an empty client keeps them all), the
// connection's NLS_LANG before the client's, and the name of the client for the SQLane to know it, as
// CreateProcessW takes it with CREATE_UNICODE_ENVIRONMENT.
[[nodiscard]] std::wstring ClientEnvironmentBlock(const ConnectProfiles::OracleClient& client, std::wstring_view connectionNlsLang);
