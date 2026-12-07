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

#include "ConnectData/SecretKeyring.h"

#include "ConnectData/ProtectedValue.h"
#include "ConnectData/SecretCipher.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace ConnectSecrets {

SecretKeyring::SecretKeyring(DpapiFactory dpapi, MasterKeyFactory masterKey, LegacyReader legacy,
                             SaltSource salts, IterationCounts iterations)
    : m_dpapiFactory(std::move(dpapi)), m_masterKeyFactory(std::move(masterKey)),
      m_legacyReader(std::move(legacy)), m_saltSource(std::move(salts)), m_iterations(iterations)
{
}

void SecretKeyring::SetKeyParameters(KeyParameters parameters)
{
    m_parameters = std::move(parameters);
    m_masterKey.reset();
}

void SecretKeyring::RenewKey()
{
    SetKeyParameters(KeyParameters{m_saltSource(), m_iterations.forNewKeys});
}

void SecretKeyring::ForgetKey()
{
    SetKeyParameters(KeyParameters{});
}

std::string SecretKeyring::Seal(std::wstring_view password, std::string_view plain)
{
    if (password.empty()) {
        return m_dpapiFactory()->Seal(plain);
    }
    if (!HasValidKeyParameters()) {
        RenewKey();
    }
    return MasterKey(password).Seal(plain);
}

std::variant<std::string, OpenFailure> SecretKeyring::Open(std::wstring_view password,
                                                           std::string_view stored)
{
    if (stored.empty()) {
        return std::string();
    }

    std::optional<std::string> plain;
    switch (ProtectedValue::Parse(stored).protection) {
    case Protection::Dpapi:
        plain = m_dpapiFactory()->Open(stored);
        if (!plain) {
            return OpenFailure::Unreadable;
        }
        return *plain;
    case Protection::MasterKey:
        if (!password.empty() && HasValidKeyParameters()) {
            plain = MasterKey(password).Open(stored);
        }
        break;
    case Protection::Legacy:
        if (!m_legacyAccepted) {
            return OpenFailure::LegacyNotAccepted;
        }
        plain = m_legacyReader(password.empty() ? LEGACY_DEFAULT_PASSWORD : password, stored);
        break;
    }
    if (!plain) {
        return OpenFailure::WrongPassword;
    }
    return *plain;
}

bool SecretKeyring::HasValidKeyParameters() const
{
    const std::size_t saltSize = m_parameters.salt.size();
    return saltSize >= MIN_SALT_SIZE && saltSize <= MAX_SALT_SIZE &&
           m_parameters.iterations >= m_iterations.minimum &&
           m_parameters.iterations <= m_iterations.forNewKeys * MAX_ITERATIONS_FACTOR;
}

const SecretCipher& SecretKeyring::MasterKey(std::wstring_view password)
{
    if (!m_masterKey || m_masterKeyPassword != password) {
        m_masterKey = m_masterKeyFactory(password, m_parameters);
        m_masterKeyPassword = password;
    }
    return *m_masterKey;
}

} // namespace ConnectSecrets
