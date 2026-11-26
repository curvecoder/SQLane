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

#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace ConnectSecrets {

// How a secret stored in connections.xml (a password, the on-login block, the probe) is protected.
enum class Protection : std::uint8_t {
    // Format of the original SQLTools (AES of fcrypt, no integrity check): read only to migrate it.
    Legacy,
    // Windows DPAPI: readable only under the Windows account that wrote it.
    Dpapi,
    // AES-256-GCM under a key derived from the master password: readable on any machine with that password.
    MasterKey,
};

// A stored secret split into its protection and its payload (base64 text).
struct ProtectedValue {
    Protection protection = Protection::Legacy;
    // A view into the text given to Parse.
    std::string_view payload;

    // A legacy value is plain base64, whose alphabet has neither '-' nor ':': it never starts with these
    // prefixes.
    static constexpr std::string_view DPAPI_PREFIX = "sqlt2-dpapi:";
    static constexpr std::string_view MASTER_KEY_PREFIX = "sqlt2-key:";

    // The protection named by the prefix of a value of connections.xml, and the rest of the text. A value
    // without a known prefix, empty included, is legacy, and its payload is the whole value.
    [[nodiscard]] static ProtectedValue Parse(std::string_view stored)
    {
        if (stored.substr(0, DPAPI_PREFIX.size()) == DPAPI_PREFIX) {
            return {Protection::Dpapi, stored.substr(DPAPI_PREFIX.size())};
        }
        if (stored.substr(0, MASTER_KEY_PREFIX.size()) == MASTER_KEY_PREFIX) {
            return {Protection::MasterKey, stored.substr(MASTER_KEY_PREFIX.size())};
        }
        return {Protection::Legacy, stored};
    }

    // The stored form of a payload: behind the prefix of its protection, or unchanged when legacy.
    [[nodiscard]] static std::string Compose(Protection protection, std::string_view payload)
    {
        switch (protection) {
        case Protection::Dpapi:
            return std::string(DPAPI_PREFIX).append(payload);
        case Protection::MasterKey:
            return std::string(MASTER_KEY_PREFIX).append(payload);
        case Protection::Legacy:
            break;
        }
        return std::string(payload);
    }
};

} // namespace ConnectSecrets
