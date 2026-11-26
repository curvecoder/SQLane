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

// DPAPI exists on Windows only: under Linux, where the strict files are also built, this file compiles to
// nothing.
#ifdef _WIN32

#include "ConnectData/DpapiCipher.h"

#include "ConnectData/Base64Text.h"
#include "ConnectData/ProtectedValue.h"
#include "ConnectData/SecretCipher.h"

#include <windows.h>
// Uses the types of windows.h: kept out of the sorted block so that it stays after it.
#include <dpapi.h>

#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#pragma comment(lib, "crypt32.lib")

namespace ConnectSecrets {

namespace {

// Ties the values to this use: a DPAPI blob made by another program of the same account does not open here.
constexpr std::string_view ENTROPY = "SQLTools connections.xml";

// A blob that DPAPI allocated with LocalAlloc; it may hold a plain text, so it is wiped before it is freed.
struct LocalBlob {
    DATA_BLOB blob{};

    LocalBlob() = default;
    ~LocalBlob()
    {
        if (blob.pbData != nullptr) {
            SecureZeroMemory(blob.pbData, blob.cbData);
            LocalFree(blob.pbData);
        }
    }
    LocalBlob(const LocalBlob&) = delete;
    LocalBlob& operator=(const LocalBlob&) = delete;
    LocalBlob(LocalBlob&&) = delete;
    LocalBlob& operator=(LocalBlob&&) = delete;

    [[nodiscard]] std::vector<unsigned char> Bytes() const
    {
        std::vector<unsigned char> bytes(blob.cbData);
        if (!bytes.empty()) {
            std::memcpy(bytes.data(), blob.pbData, bytes.size());
        }
        return bytes;
    }
};

// DPAPI takes non-const input buffers: the bytes are copied, and the caller wipes a copy of a plain text.
DATA_BLOB InputBlob(std::vector<unsigned char>& bytes)
{
    return DATA_BLOB{static_cast<DWORD>(bytes.size()), bytes.data()};
}

std::vector<unsigned char> EntropyBytes()
{
    return {ENTROPY.begin(), ENTROPY.end()};
}

} // namespace

std::string DpapiCipher::Seal(std::string_view plain) const
{
    std::vector<unsigned char> plainBytes(plain.begin(), plain.end());
    // CryptProtectData refuses the null buffer of an empty vector: a byte is added and left out of the count.
    plainBytes.push_back(0);
    std::vector<unsigned char> entropyBytes = EntropyBytes();
    DATA_BLOB input{static_cast<DWORD>(plain.size()), plainBytes.data()};
    DATA_BLOB entropy = InputBlob(entropyBytes);
    LocalBlob output;

    const BOOL sealed = CryptProtectData(&input, nullptr, &entropy, nullptr, nullptr,
                                         CRYPTPROTECT_UI_FORBIDDEN, &output.blob);
    const DWORD error = GetLastError();
    SecureZeroMemory(plainBytes.data(), plainBytes.size());
    if (sealed == FALSE) {
        throw SecretCipherError("DPAPI could not protect a value (error " + std::to_string(error) + ").");
    }
    return ProtectedValue::Compose(Protection::Dpapi, EncodeBase64(output.Bytes()));
}

std::optional<std::string> DpapiCipher::Open(std::string_view stored) const
{
    const ProtectedValue value = ProtectedValue::Parse(stored);
    if (value.protection != Protection::Dpapi) {
        return std::nullopt;
    }
    std::optional<std::vector<unsigned char>> sealedBytes = DecodeBase64(value.payload);
    if (!sealedBytes) {
        return std::nullopt;
    }

    std::vector<unsigned char> entropyBytes = EntropyBytes();
    DATA_BLOB input = InputBlob(*sealedBytes);
    DATA_BLOB entropy = InputBlob(entropyBytes);
    LocalBlob output;
    // An altered blob, one written under another account or by another program all fail the same way:
    // for the caller, the value does not open.
    if (CryptUnprotectData(&input, nullptr, &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN,
                           &output.blob) == FALSE) {
        return std::nullopt;
    }
    std::vector<unsigned char> plainBytes = output.Bytes();
    std::string plain(plainBytes.begin(), plainBytes.end());
    SecureZeroMemory(plainBytes.data(), plainBytes.size());
    return plain;
}

} // namespace ConnectSecrets

#endif // _WIN32
