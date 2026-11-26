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

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace ConnectSecrets {

// A failure of the system service behind a cipher (DPAPI, CNG), as opposed to a value that does not open.
class SecretCipherError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// One way of protecting the secrets of connections.xml (passwords, on-login block, probe).
class SecretCipher {
public:
    virtual ~SecretCipher() = default;
    SecretCipher(const SecretCipher&) = delete;
    SecretCipher& operator=(const SecretCipher&) = delete;
    SecretCipher(SecretCipher&&) = delete;
    SecretCipher& operator=(SecretCipher&&) = delete;

    // The stored form of a plain text, prefixed with its protection (see ProtectedValue).
    // Throws SecretCipherError when the system service fails.
    [[nodiscard]] virtual std::string Seal(std::string_view plain) const = 0;

    // The plain text of a stored value, or nothing when the value is not of this protection, has been
    // altered, or was sealed under another key (another master password, another Windows account).
    [[nodiscard]] virtual std::optional<std::string> Open(std::string_view stored) const = 0;

protected:
    SecretCipher() = default;
};

} // namespace ConnectSecrets
