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

#pragma once
#include <string>
#include <afxmt.h>
#include "Platform/ExceptionHandling.h"
#include "ConnectData/SecretKeyring.h"
#include "ConnectData/ConnectionFolders.h"
#include <OpenEditor/OESettings.h>

class TiXmlElement;
class TiXmlDocument;

#define CD_SIMPLE_PROPERTY(T,N) \
    T m_##N; \
    const T& Get##N () const { return m_##N; }; \
    void  Set##N (const T& val) { m_##N = val; } 

#define CD_STREAMABLE_PROPERTY(T,N) \
    CMN_DECL_PUBLIC_PROPERTY(T,N) \
    public: \
        const T& Get##N () const { return m_##N; }; \
        void  Set##N (const T& val) { m_##N = val; } 

struct ConnectEntry 
{
    CMN_DECL_PROPERTY_BINDER(ConnectEntry);
    CD_STREAMABLE_PROPERTY(std::wstring, Tag);
    CD_STREAMABLE_PROPERTY(std::wstring, User);
    CD_STREAMABLE_PROPERTY(std::string,  Password);
    CD_STREAMABLE_PROPERTY(std::wstring, Alias);
    CD_STREAMABLE_PROPERTY(std::wstring, Host);
    CD_STREAMABLE_PROPERTY(std::wstring, Port);
    CD_STREAMABLE_PROPERTY(std::wstring, Sid);
    CD_STREAMABLE_PROPERTY(bool,         Direct);
    CD_STREAMABLE_PROPERTY(bool,         UseService);
    CD_STREAMABLE_PROPERTY(int,          Mode);
    CD_STREAMABLE_PROPERTY(int,          Safety); // changed to ReadOnly
    CD_STREAMABLE_PROPERTY(time_t,       LastUsage);
    CD_STREAMABLE_PROPERTY(int,          UsageCounter);
    CD_STREAMABLE_PROPERTY(bool,         Slow);
    // SQLane Hub (roadmap item 11): the folder of the connection, "A/B/C", empty at the root; the named
    // Oracle client it is started with; its own NLS_LANG, before the client's.
    CD_STREAMABLE_PROPERTY(std::wstring, Folder);
    CD_STREAMABLE_PROPERTY(std::wstring, Client);
    CD_STREAMABLE_PROPERTY(std::wstring, NlsLang);
    CD_SIMPLE_PROPERTY(std::wstring,     DecryptedPassword);

    enum Status { UNDEFINED, UPTODATE, MODIFIED, DELETED }; 
    mutable Status m_status;

    ConnectEntry () : m_status(UNDEFINED)
    {
        CMN_GET_THIS_PROPERTY_BINDER.initialize(*this);
    }

    static bool IsSignatureEql (const ConnectEntry& left, const ConnectEntry& right);
};

class ConnectData : private noncopyable
{
    friend class ConnectDataXmlStreamer;
    std::vector<ConnectEntry> m_entries;
public:
    typedef std::vector<ConnectEntry> Entries;
    typedef Entries::const_iterator EntriesConstIterator;

    CMN_DECL_PROPERTY_BINDER(ConnectData);
    
    CD_STREAMABLE_PROPERTY(bool,         SavePasswords);    // it will nor work if master password is empty
    CD_STREAMABLE_PROPERTY(std::string,  OnLoginPlSqlBlock);    // should be encrypted
    CD_STREAMABLE_PROPERTY(bool,         OnLoginPlSqlBlockEnabled);
    CD_STREAMABLE_PROPERTY(std::string,  Probe);            // use this value for master password verification
    CD_STREAMABLE_PROPERTY(std::string,  KeySalt);          // base64, empty unless a master password is set
    CD_STREAMABLE_PROPERTY(int,          KeyIterations);
    
    private: std::string m_decOnLoginPlSqlBlock; 
    
    // minor setting - read on startup only
    CD_STREAMABLE_PROPERTY(int,          SortColumn);
    CD_STREAMABLE_PROPERTY(int,          SortDirection); // 1 and -1
    CD_STREAMABLE_PROPERTY(std::wstring, TagFilter);
    CD_STREAMABLE_PROPERTY(int,          TagFilterOperation);
    CD_STREAMABLE_PROPERTY(std::wstring, UserFilter);
    CD_STREAMABLE_PROPERTY(int,          UserFilterOperation);
    CD_STREAMABLE_PROPERTY(std::wstring, AliasFilter);
    CD_STREAMABLE_PROPERTY(int,          AliasFilterOperation);
    CD_STREAMABLE_PROPERTY(std::wstring, UsageCounterFilter);
    CD_STREAMABLE_PROPERTY(int,          UsageCounterFilterOperation);
    CD_STREAMABLE_PROPERTY(std::wstring, LastUsageFilter);
    CD_STREAMABLE_PROPERTY(int,          LastUsageFilterOperation);

public:

    ConnectData ();
    void Clear ();

    const Entries& GetConnectEntries () const { return m_entries; }

    // The <Folders> and <OracleClients> sections, edited by SQLane Hub only. They are written back only once
    // set: SQLane, which reads them without changing them, leaves the file's own copy alone, so that it
    // cannot overwrite what the Hub saved since.
    const std::vector<ConnectProfiles::FolderSettings>& GetFolders () const       { return m_folders; }
    const std::vector<ConnectProfiles::OracleClient>& GetOracleClients () const   { return m_oracleClients; }
    void SetFolders (std::vector<ConnectProfiles::FolderSettings> folders)        { m_folders = std::move(folders); m_hubSectionsModified = true; }
    void SetOracleClients (std::vector<ConnectProfiles::OracleClient> clients)    { m_oracleClients = std::move(clients); m_hubSectionsModified = true; }

    int  Find (const ConnectEntry&); 
    // False when the saved password cannot be read (altered, or of another Windows account): the entry is
    // returned without it.
    bool GetConnectEntry (int row, ConnectEntry&, const std::wstring& password); 
    void AppendConnectEntry (const ConnectEntry&, const std::wstring& password); 
    void SetConnectEntry (int row, const ConnectEntry&, const std::wstring& password); 
    void MarkedDeleted (int row);

    //void ImportFromRegistry (const string& password);
    void ClearPasswords ();
    void ResetPasswordsAndScriptOnLogin (const std::wstring& password);
    void ChangePassword (const std::wstring& oldPassword, const std::wstring& newPassword);
    bool TestPassword (const std::wstring& password) const;
    // True for a file of the original SQLTools, whose secrets ChangePassword(password, password) migrates.
    bool NeedsMigration () const;
    bool DecryptOnLoginPlSqlBlock (const std::wstring& password, std::wstring& block);
    void EncryptOnLoginPlSqlBlock (const std::wstring& password, const std::wstring& block);
    void EncryptProbe (const std::wstring& password);

private:
    static const char* PROBE;

    // Holds the derived master key between calls; the read-only operations (Decrypt) use it too.
    mutable ConnectSecrets::SecretKeyring m_keyring;
    // Read from a file of the original SQLTools: its values are in the legacy format, accepted until migrated.
    bool m_legacyFormat = false;
    std::vector<ConnectProfiles::FolderSettings> m_folders;
    std::vector<ConnectProfiles::OracleClient> m_oracleClients;
    mutable bool m_hubSectionsModified = false;

    void EncryptAll (const string& password);
    void DecryptAll (const string& password);
    void chooseKey (const std::wstring& password);
    void loadKeyParameters () const;
    void storeKeyParameters ();

    static void checkAndThrowEncryptionCode (int err);
    // The format of the original SQLTools, read only to migrate it.
    static void LegacyDecrypt (const string& password, const string& in, string& out);
    void Encrypt (const string& password, const string& in, string& out);
    void Decrypt (const string& password, const string& in, string& out) const;
};

struct EncryptionException : Platform::AppException {
    EncryptionException (const char* desc) : Platform::AppException(desc) {}
};
struct UnknownEncryptionException : EncryptionException {
    UnknownEncryptionException () : EncryptionException("Unknown encryption error.") {}
};
struct EncryptedDataCorrupt : EncryptionException {
    EncryptedDataCorrupt () : EncryptionException("Encrypted data corrupt.") {}
};
struct PasswordTooLongException : EncryptionException {
    PasswordTooLongException () : EncryptionException("Password is too long.") {}
};
struct InvalidEncryptionModeException : EncryptionException {
    InvalidEncryptionModeException () : EncryptionException("Invalid encrypyon mode.") {}
};
struct InvalidMasterPasswordException : EncryptionException {
    InvalidMasterPasswordException () : EncryptionException("Master password is invalid.") {}
};
// A value still in the format of the original SQLTools in a migrated file. It derives from the wrong password
// exception so that the callers that only test the master password keep refusing it.
struct LegacyValueLeftException : InvalidMasterPasswordException {
};

struct EncryptionServiceException : EncryptionException {
    explicit EncryptionServiceException (const char* desc) : EncryptionException(desc) {}
};

struct ForeignAccountException : EncryptionException {
    ForeignAccountException () : EncryptionException("The saved passwords were protected under another Windows account, or altered, and cannot be read here.") {}
};

