/* 
	SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 2005 Aleksey Kochetov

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
#include "ConnectData.h"
#include "TinyXml/TinyXml.h"
#include "Text/MyUtf.h"
#include "ConnectData/Base64Text.h"
#include "ConnectData/DpapiCipher.h"
#include "ConnectData/MasterKeyCipher.h"
#include <memory>
#include <variant>

    using namespace std;
    using namespace Controls;

    CMN_IMPL_PROPERTY_BINDER(ConnectEntry);
    CMN_IMPL_PROPERTY(ConnectEntry, Tag,            L"");
    CMN_IMPL_PROPERTY(ConnectEntry, User,           L"");
    CMN_IMPL_PROPERTY(ConnectEntry, Password,       "");
    CMN_IMPL_PROPERTY(ConnectEntry, Alias,          L"");
    CMN_IMPL_PROPERTY(ConnectEntry, Host,           L"");
    CMN_IMPL_PROPERTY(ConnectEntry, Port,           L"1521");
    CMN_IMPL_PROPERTY(ConnectEntry, Sid,            L"");
    CMN_IMPL_PROPERTY(ConnectEntry, Direct,         false);
    CMN_IMPL_PROPERTY(ConnectEntry, UseService,     false);
    CMN_IMPL_PROPERTY(ConnectEntry, Mode,           0);
    CMN_IMPL_PROPERTY(ConnectEntry, Safety,         0);
    CMN_IMPL_PROPERTY(ConnectEntry, LastUsage,      0);
    CMN_IMPL_PROPERTY(ConnectEntry, UsageCounter,   0);
    CMN_IMPL_PROPERTY(ConnectEntry, Slow,           false);
    CMN_IMPL_PROPERTY(ConnectEntry, Folder,         L"");
    CMN_IMPL_PROPERTY(ConnectEntry, Client,         L"");
    CMN_IMPL_PROPERTY(ConnectEntry, NlsLang,        L"");

    CMN_IMPL_PROPERTY_BINDER(ConnectData);
    CMN_IMPL_PROPERTY(ConnectData, SavePasswords,               true);
    CMN_IMPL_PROPERTY(ConnectData, OnLoginPlSqlBlock,           "");
    CMN_IMPL_PROPERTY(ConnectData, OnLoginPlSqlBlockEnabled,    false);

    CMN_IMPL_PROPERTY(ConnectData, Probe,                       "probe");
    CMN_IMPL_PROPERTY(ConnectData, KeySalt,                     "");
    CMN_IMPL_PROPERTY(ConnectData, KeyIterations,               0);
    CMN_IMPL_PROPERTY(ConnectData, SortColumn,                  0);
    CMN_IMPL_PROPERTY(ConnectData, SortDirection,               1); // 1 and -1
    CMN_IMPL_PROPERTY(ConnectData, TagFilter,                   L"");
    CMN_IMPL_PROPERTY(ConnectData, TagFilterOperation,          0); // contains
    CMN_IMPL_PROPERTY(ConnectData, UserFilter,                  L"");
    CMN_IMPL_PROPERTY(ConnectData, UserFilterOperation,         0); // contains
    CMN_IMPL_PROPERTY(ConnectData, AliasFilter,                 L"");
    CMN_IMPL_PROPERTY(ConnectData, AliasFilterOperation,        0); // contains
    CMN_IMPL_PROPERTY(ConnectData, UsageCounterFilter,          L"");
    CMN_IMPL_PROPERTY(ConnectData, UsageCounterFilterOperation, 1); // starts with
    CMN_IMPL_PROPERTY(ConnectData, LastUsageFilter,             L"");
    CMN_IMPL_PROPERTY(ConnectData, LastUsageFilterOperation,    1); // starts with

    bool is_ieql (const wstring& s1, const wstring& s2)
    {
        return !wcsicmp(s1.c_str(), s2.c_str());
    }

bool ConnectEntry::IsSignatureEql (const ConnectEntry& left, const ConnectEntry& right)
{
    if (left.GetDirect() == right.GetDirect()) 
    {
        if (!left.GetDirect()) {
            if (is_ieql(left.GetUser(), right.GetUser()) 
            && is_ieql(left.GetAlias(), right.GetAlias()))
                return true;
        } else {
            if (is_ieql(left.GetUser(), right.GetUser()) 
            && is_ieql(left.GetHost(), right.GetHost())
            && is_ieql(left.GetPort(), right.GetPort())
            && is_ieql(left.GetSid(), right.GetSid()))
                return true;
        }
    }
    return false;
}

////////////////////////////////////////////////////////////////////////////////
ConnectData::ConnectData ()
    : m_keyring(
        [] { return std::make_unique<ConnectSecrets::DpapiCipher>(); },
        [] (std::wstring_view password, const ConnectSecrets::KeyParameters& parameters) {
            return std::make_unique<ConnectSecrets::MasterKeyCipher>(password, parameters.salt, parameters.iterations);
        },
        [] (std::wstring_view password, std::string_view stored) -> std::optional<std::string> {
            try
            {
                string plain;
                LegacyDecrypt(Text::str(std::wstring(password)), string(stored), plain);
                return plain;
            }
            // A wrong password is an answer, not a failure: the caller asks for the password again. A corrupt
            // value (EncryptedDataCorrupt) still propagates.
            catch (const InvalidMasterPasswordException&) { return std::nullopt; }
        },
        &ConnectSecrets::MasterKeyCipher::NewSalt,
        ConnectSecrets::IterationCounts{ConnectSecrets::MasterKeyCipher::ITERATIONS,
                                        ConnectSecrets::MasterKeyCipher::ITERATIONS})
{
    CMN_GET_THIS_PROPERTY_BINDER.initialize(*this);
}

void ConnectData::Clear ()                             
{ 
    CMN_GET_THIS_PROPERTY_BINDER.initialize(*this);
    m_entries.clear(); 
    m_legacyFormat = false;
    m_folders.clear();
    m_oracleClients.clear();
    m_hubSectionsModified = false;
}

int ConnectData::Find (const ConnectEntry& entry)
{
    std::vector<ConnectEntry>::iterator it = m_entries.begin();

    for (int inx = 0; it != m_entries.end(); ++it, ++inx)
        if (ConnectEntry::IsSignatureEql(*it, entry))
            return inx;

    return -1;
}

bool ConnectData::GetConnectEntry (int row, ConnectEntry& entry, const wstring& password)
{
    entry = m_entries.at(row);
    try
    {
        string buff;
        Decrypt(Text::str(password), entry.m_Password, buff);
        entry.m_DecryptedPassword = Text::wstr(buff);
        return true;
    }
    // The master password was accepted by the probe, so only this value is unreadable: the profile stays
    // usable without its saved password, and the caller tells the user to type it.
    catch (const EncryptionException&)
    {
        entry.m_DecryptedPassword.clear();
        return false;
    }
}

void ConnectData::AppendConnectEntry (const ConnectEntry& _entry, const wstring& password)
{
    m_entries.push_back(_entry);
    ConnectEntry& entry = m_entries.back();
    entry.SetLastUsage(time(0));
    entry.SetUsageCounter(1);
    
    if (m_SavePasswords)
        Encrypt(Text::str(password), Text::str(entry.m_DecryptedPassword), entry.m_Password);
    else
        entry.m_Password.clear();

    entry.m_status = ConnectEntry::MODIFIED;
}

void ConnectData::SetConnectEntry (int row, const ConnectEntry& _entry, const wstring& password)
{
    ConnectEntry& entry = m_entries.at(row);
    int usageCounter = entry.GetUsageCounter() + 1;
    entry = _entry;
    entry.SetLastUsage(time(0));
    entry.SetUsageCounter(usageCounter);
    
    if (m_SavePasswords)
        Encrypt(Text::str(password), Text::str(entry.m_DecryptedPassword), entry.m_Password);
    else
        entry.m_Password.clear();

    entry.m_status = ConnectEntry::MODIFIED;
}

void ConnectData::MarkedDeleted (int row)
{
    m_entries.at(row).m_status = ConnectEntry::DELETED;
}

void ConnectData::ClearPasswords ()
{
    std::vector<ConnectEntry>::iterator it = m_entries.begin();
    for (; it != m_entries.end(); ++it)
    {
        if (!it->m_Password.empty())
        {
            it->m_status = ConnectEntry::MODIFIED;
            it->m_Password.clear();
        }
    }
}

void ConnectData::ResetPasswordsAndScriptOnLogin (const std::wstring& password)
{
    m_Probe = PROBE;
    m_OnLoginPlSqlBlock.clear();
    m_decOnLoginPlSqlBlock.clear();

    std::vector<ConnectEntry>::iterator it = m_entries.begin();
    for (; it != m_entries.end(); ++it)
    {
        it->m_Password.clear();
        it->m_DecryptedPassword.clear();
    }

    chooseKey(password);
    EncryptAll(Text::str(password));
    m_legacyFormat = false;
}

void ConnectData::ChangePassword (const std::wstring& oldPassword, const std::wstring& newPassword)
{
    // All or nothing: a failure part way would leave the probe in clear and half the values re-protected in
    // memory, and the next save would write them.
    const string probe = m_Probe;
    const string onLoginBlock = m_OnLoginPlSqlBlock;
    const string decryptedOnLoginBlock = m_decOnLoginPlSqlBlock;
    const string keySalt = m_KeySalt;
    const int keyIterations = m_KeyIterations;
    const std::vector<ConnectEntry> entries = m_entries;
    try
    {
        DecryptAll(Text::str(oldPassword));
        chooseKey(newPassword);
        EncryptAll(Text::str(newPassword));
    }
    catch (...)
    {
        m_Probe = probe;
        m_OnLoginPlSqlBlock = onLoginBlock;
        m_decOnLoginPlSqlBlock = decryptedOnLoginBlock;
        m_KeySalt = keySalt;
        m_KeyIterations = keyIterations;
        m_entries = entries;
        throw;
    }
    m_legacyFormat = false;
}

bool ConnectData::NeedsMigration () const
{
    return m_legacyFormat;
}

// A new or changed master password gets a new salt; an empty one means DPAPI, which needs no key.
void ConnectData::chooseKey (const std::wstring& password)
{
    loadKeyParameters();
    if (password.empty())
        m_keyring.ForgetKey();
    else
        m_keyring.RenewKey();
    storeKeyParameters();
}

// The streamer fills KeySalt and KeyIterations from the file: the keyring follows them before each use.
void ConnectData::loadKeyParameters () const
{
    ConnectSecrets::KeyParameters parameters;
    parameters.salt = ConnectSecrets::DecodeBase64(m_KeySalt).value_or(std::vector<unsigned char>());
    parameters.iterations = m_KeyIterations > 0 ? static_cast<unsigned long>(m_KeyIterations) : 0;

    m_keyring.SetLegacyAccepted(m_legacyFormat);
    const ConnectSecrets::KeyParameters& current = m_keyring.GetKeyParameters();
    if (current.salt != parameters.salt || current.iterations != parameters.iterations)
        m_keyring.SetKeyParameters(parameters);
}

void ConnectData::storeKeyParameters ()
{
    const ConnectSecrets::KeyParameters& parameters = m_keyring.GetKeyParameters();
    m_KeySalt = ConnectSecrets::EncodeBase64(parameters.salt);
    m_KeyIterations = static_cast<int>(parameters.iterations);
}

void ConnectData::Encrypt (const string& password, const string& in, string& out)
{
    loadKeyParameters();
    try
    {
        out = m_keyring.Seal(Text::wstr(password), in);
    }
    // DPAPI and CNG failures reach the dialogs as encryption errors, which they already report.
    catch (const ConnectSecrets::SecretCipherError& e)
    {
        throw EncryptionServiceException(e.what());
    }
    storeKeyParameters();
}

void ConnectData::Decrypt (const string& password, const string& in, string& out) const
{
    loadKeyParameters();
    std::variant<std::string, ConnectSecrets::OpenFailure> opened;
    try
    {
        opened = m_keyring.Open(Text::wstr(password), in);
    }
    catch (const ConnectSecrets::SecretCipherError& e)
    {
        throw EncryptionServiceException(e.what());
    }
    if (const std::string* plain = std::get_if<std::string>(&opened))
    {
        out = *plain;
        return;
    }
    switch (std::get<ConnectSecrets::OpenFailure>(opened))
    {
    case ConnectSecrets::OpenFailure::Unreadable:
        throw ForeignAccountException();
    case ConnectSecrets::OpenFailure::LegacyNotAccepted:
        throw LegacyValueLeftException();
    case ConnectSecrets::OpenFailure::WrongPassword:
        break;
    }
    throw InvalidMasterPasswordException();
}

bool ConnectData::TestPassword (const std::wstring& password) const
{
    try
    {
        string dummy;
        Decrypt(Text::str(password), m_Probe, dummy);
        return true;
    }
    catch (const InvalidMasterPasswordException&)
    {
        // A wrong password is the answer this test looks for: false tells the caller so.
    }

    return false;
}

bool ConnectData::DecryptOnLoginPlSqlBlock (const std::wstring& password, std::wstring& block)
{
    try
    {
        string buff;
        Decrypt(Text::str(password), m_OnLoginPlSqlBlock, buff);
        block = Text::wstr(buff);
        return true;
    }
    catch (const InvalidMasterPasswordException&)
    {
        // The block does not open with this password: false tells the caller to ask for another one.
    }

    return false;
}

void ConnectData::EncryptOnLoginPlSqlBlock (const std::wstring& password, const std::wstring& block)
{
    Encrypt(Text::str(password), Text::str(block), m_OnLoginPlSqlBlock);
}

void ConnectData::EncryptAll (const string& password)
{
    ASSERT(m_Probe == PROBE);

    Encrypt(password, m_Probe.c_str(), m_Probe);
    if (!m_decOnLoginPlSqlBlock.empty())
        Encrypt(password, m_decOnLoginPlSqlBlock, m_OnLoginPlSqlBlock);
    else
        m_OnLoginPlSqlBlock.clear();

    std::vector<ConnectEntry>::iterator it = m_entries.begin();

    for (; it != m_entries.end(); ++it)
    {
        it->m_status = ConnectEntry::MODIFIED;
        
        if (m_SavePasswords) 
            Encrypt(password, Text::str(it->m_DecryptedPassword), it->m_Password);
        else
            it->m_Password.clear();
    }
}

void ConnectData::DecryptAll (const string& password)
{
    ASSERT(m_Probe != PROBE);

    string buff;
    Decrypt(password, m_Probe.c_str(), m_Probe);
    Decrypt(password, m_OnLoginPlSqlBlock, buff);
    m_decOnLoginPlSqlBlock = buff;

    ASSERT(m_Probe == PROBE);

    std::vector<ConnectEntry>::iterator it = m_entries.begin();

    for (; it != m_entries.end(); ++it)
    {
        it->m_status = ConnectEntry::MODIFIED;
        try
        {
            Decrypt(password, it->m_Password, buff);
            it->m_DecryptedPassword = Text::wstr(buff);
        }
        // A profile the migration of an earlier version skipped kept its password in the SQLTools format, which
        // no password opens any more. The probe opened, so the master password is right: the profile loses its
        // saved password, as GetConnectEntry already treats it, rather than blocking every change of master
        // password. The user types that password at the next connection.
        catch (const LegacyValueLeftException&)
        {
            it->m_DecryptedPassword.clear();
        }
    }
}

void ConnectData::EncryptProbe (const std::wstring& password)
{
    if (m_Probe == PROBE)
        Encrypt(Text::str(password), m_Probe.c_str(), m_Probe);
}
