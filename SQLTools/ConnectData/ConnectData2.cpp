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
#include "Cryptography/fileenc.h"
#include "base64.h"

    using namespace std;

    const char* ConnectData::PROBE = "probe";

void ConnectData::checkAndThrowEncryptionCode (int err)
{
    switch (err)
    {
    case GOOD_RETURN:       break;
    case PASSWORD_TOO_LONG: throw PasswordTooLongException();
    case BAD_MODE:          throw InvalidEncryptionModeException();
    default:                throw UnknownEncryptionException();
    }
}

// The original SQLTools sealed with fcrypt (AES-256 in counter mode, PBKDF2-SHA1 at 1 000 iterations, a 2-byte
// password verifier, no integrity check). Its values are only read now, to migrate them.
void ConnectData::LegacyDecrypt (const string& password, const string& in, string& out)
{
    if (in.empty())
    {
        out.clear();
        return;
    }

    unsigned long offset = 0;
    vector<unsigned char> buffer;
    CBase64Codec::decode(in, buffer);

    int mode = 3 ; // see fileenc.h
    unsigned char salt[16];
    if (offset + SALT_LENGTH(mode) > buffer.size())
        throw EncryptedDataCorrupt();
    memcpy(salt, &buffer.at(offset), SALT_LENGTH(mode));
    offset += SALT_LENGTH(mode);

    unsigned char org_pwd_ver[PWD_VER_LENGTH];
    if (offset + sizeof(org_pwd_ver) > buffer.size())
        throw EncryptedDataCorrupt();
    memcpy(org_pwd_ver, &buffer.at(offset), sizeof(org_pwd_ver));
    offset += sizeof(org_pwd_ver);

    fcrypt_ctx zcx[1];
    unsigned char pwd_ver[PWD_VER_LENGTH];
    int err = fcrypt_init(mode, (const unsigned char*)password.c_str(), password.length(), salt, pwd_ver, zcx);
    checkAndThrowEncryptionCode(err);

    if (memcmp(org_pwd_ver, pwd_ver, PWD_VER_LENGTH))
        throw InvalidMasterPasswordException();

    if (unsigned int size = buffer.size() - offset)
    {
        fcrypt_decrypt(&buffer.at(offset), size, zcx);
        out.assign((const char*)&buffer.at(offset), buffer.size() - offset);
    }
    else
        out.clear();
}

