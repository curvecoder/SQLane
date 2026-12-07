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
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace ConnectSecrets {

// What a master key is derived from, stored in connections.xml next to the values it protects.
struct KeyParameters {
    // Empty while no master password is set.
    std::vector<unsigned char> salt;
    unsigned long iterations = 0;
};

// PBKDF2 iteration counts: the one given to new keys, and the lowest one a file may hold. They are kept apart
// so that raising the first later does not lock out the files written before.
struct IterationCounts {
    unsigned long forNewKeys = 0;
    unsigned long minimum = 0;
};

// Why a stored value did not open.
enum class OpenFailure : std::uint8_t {
    // A master key or legacy value read with another password: asking for the password again may help.
    WrongPassword,
    // A DPAPI value written under another Windows account, or altered: no password can open it.
    Unreadable,
    // A value in the legacy format in a file already migrated, where none should remain: no password opens
    // it, and the profile it belongs to is left without a saved password.
    LegacyNotAccepted,
};

// The secrets of connections.xml as the master password selects them: an empty password protects with
// DPAPI, any other with a key derived from it. Opens the three stored forms, the legacy one included so that
// a file of the original SQLTools can be migrated. The ciphers are given by the caller, so that the choices
// made here are tested without the system services.
class SecretKeyring {
public:
    using DpapiFactory = std::function<std::unique_ptr<SecretCipher>()>;
    using MasterKeyFactory = std::function<std::unique_ptr<SecretCipher>(std::wstring_view password,
                                                                         const KeyParameters& parameters)>;
    using LegacyReader =
        std::function<std::optional<std::string>(std::wstring_view password, std::string_view stored)>;
    using SaltSource = std::function<std::vector<unsigned char>()>;

    // The master password the original SQLTools used when none was given.
    static constexpr std::wstring_view LEGACY_DEFAULT_PASSWORD = L"none";
    // Bounds of the key parameters read from a file: below them the derivation would be weakened, above them
    // it would freeze the interface. A file outside them does not open.
    static constexpr std::size_t MIN_SALT_SIZE = 16;
    static constexpr std::size_t MAX_SALT_SIZE = 64;
    static constexpr unsigned long MAX_ITERATIONS_FACTOR = 10;

    SecretKeyring(DpapiFactory dpapi, MasterKeyFactory masterKey, LegacyReader legacy, SaltSource salts,
                  IterationCounts iterations);

    [[nodiscard]] const KeyParameters& GetKeyParameters() const { return m_parameters; }
    // The parameters read from a file, for its master key values.
    void SetKeyParameters(KeyParameters parameters);
    // A new salt and the current iteration count, for a master password that is set or changed.
    void RenewKey();
    // No master key any more: the file is protected with DPAPI.
    void ForgetKey();
    // Whether values in the legacy format are read. Only a file of the original SQLTools is, to migrate it:
    // the legacy format has no integrity check, and a value forged in it must not open in a migrated file.
    void SetLegacyAccepted(bool accepted) { m_legacyAccepted = accepted; }

    // The stored form of a plain text under the given master password (empty: DPAPI). A first master key
    // seal draws the salt. Throws SecretCipherError when the system service fails.
    [[nodiscard]] std::string Seal(std::wstring_view password, std::string_view plain);

    // The plain text of a stored value, read with the given master password whatever its protection; an
    // empty value is an empty text.
    [[nodiscard]] std::variant<std::string, OpenFailure> Open(std::wstring_view password,
                                                              std::string_view stored);

private:
    [[nodiscard]] bool HasValidKeyParameters() const;
    const SecretCipher& MasterKey(std::wstring_view password);

    DpapiFactory m_dpapiFactory;
    MasterKeyFactory m_masterKeyFactory;
    LegacyReader m_legacyReader;
    SaltSource m_saltSource;
    IterationCounts m_iterations;
    KeyParameters m_parameters;
    bool m_legacyAccepted = false;
    // The derivation costs a noticeable fraction of a second: the key is kept for the password it came from.
    std::unique_ptr<SecretCipher> m_masterKey;
    std::wstring m_masterKeyPassword;
};

} // namespace ConnectSecrets
