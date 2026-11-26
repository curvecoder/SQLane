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

#include "ConnectData/SecretCipher.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ConnectSecrets {

// Protection by a key derived from the master password (PBKDF2-HMAC-SHA256), each value sealed with
// AES-256-GCM under its own random nonce: a wrong password or an altered value is refused, and the file
// opens on any machine with the password. Defined on Windows only (CNG).
class MasterKeyCipher final : public SecretCipher {
public:
    // PBKDF2-HMAC-SHA256 iteration count recommended by OWASP (2023). The derivation runs once per session.
    static constexpr unsigned long ITERATIONS = 600000;
    static constexpr std::size_t SALT_SIZE = 16;

    // A random salt for a file whose master password is set or changed.
    [[nodiscard]] static std::vector<unsigned char> NewSalt();

    // Derives the key; the password itself is not kept.
    MasterKeyCipher(std::wstring_view password, const std::vector<unsigned char>& salt,
                    unsigned long iterations);
    ~MasterKeyCipher() override;
    MasterKeyCipher(const MasterKeyCipher&) = delete;
    MasterKeyCipher& operator=(const MasterKeyCipher&) = delete;
    MasterKeyCipher(MasterKeyCipher&&) = delete;
    MasterKeyCipher& operator=(MasterKeyCipher&&) = delete;

    [[nodiscard]] std::string Seal(std::string_view plain) const override;
    [[nodiscard]] std::optional<std::string> Open(std::string_view stored) const override;

private:
    struct Key;
    std::unique_ptr<Key> m_key;
};

} // namespace ConnectSecrets
