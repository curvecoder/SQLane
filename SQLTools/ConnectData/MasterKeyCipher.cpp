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

// CNG exists on Windows only: under Linux, where the strict files are also built, this file compiles to
// nothing.
#ifdef _WIN32

#include "ConnectData/MasterKeyCipher.h"

#include "ConnectData/Base64Text.h"
#include "ConnectData/ProtectedValue.h"
#include "ConnectData/SecretCipher.h"

#include <windows.h>
// Uses the types of windows.h: kept out of the sorted block so that it stays after it.
#include <bcrypt.h>

#include <cstddef>
#include <cstring>
#include <iomanip>
#include <ios>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#pragma comment(lib, "bcrypt.lib")

namespace ConnectSecrets {

namespace {

constexpr ULONG KEY_SIZE = 32;   // AES-256
constexpr ULONG NONCE_SIZE = 12; // the GCM nonce size that needs no extra hashing
constexpr ULONG TAG_SIZE = 16;

void Check(NTSTATUS status, std::string_view operation)
{
    if (status >= 0) {
        return;
    }
    std::ostringstream message;
    message << operation << " failed (NTSTATUS 0x" << std::hex << std::setw(8) << std::setfill('0')
            << static_cast<unsigned long>(status) << ").";
    throw SecretCipherError(message.str());
}

class AlgorithmProvider {
public:
    AlgorithmProvider(LPCWSTR algorithm, ULONG flags)
    {
        Check(BCryptOpenAlgorithmProvider(&m_handle, algorithm, nullptr, flags),
              "BCryptOpenAlgorithmProvider");
    }
    ~AlgorithmProvider() { BCryptCloseAlgorithmProvider(m_handle, 0); }
    AlgorithmProvider(const AlgorithmProvider&) = delete;
    AlgorithmProvider& operator=(const AlgorithmProvider&) = delete;
    AlgorithmProvider(AlgorithmProvider&&) = delete;
    AlgorithmProvider& operator=(AlgorithmProvider&&) = delete;

    [[nodiscard]] BCRYPT_ALG_HANDLE Get() const { return m_handle; }

private:
    BCRYPT_ALG_HANDLE m_handle = nullptr;
};

// A buffer that may hold a secret (password bytes, derived key, plain text), wiped when it goes away.
class SecretBytes {
public:
    explicit SecretBytes(std::size_t size) : m_bytes(size) {}
    explicit SecretBytes(std::string_view text) : m_bytes(text.begin(), text.end()) {}
    ~SecretBytes() { SecureZeroMemory(m_bytes.data(), m_bytes.size()); }
    SecretBytes(const SecretBytes&) = delete;
    SecretBytes& operator=(const SecretBytes&) = delete;
    SecretBytes(SecretBytes&&) = delete;
    SecretBytes& operator=(SecretBytes&&) = delete;

    [[nodiscard]] PUCHAR Data() { return m_bytes.data(); }
    [[nodiscard]] ULONG Size() const { return static_cast<ULONG>(m_bytes.size()); }
    [[nodiscard]] std::string Text() const { return {m_bytes.begin(), m_bytes.end()}; }
    void Resize(std::size_t size) { m_bytes.resize(size); }

private:
    std::vector<unsigned char> m_bytes;
};

std::vector<unsigned char> RandomBytes(std::size_t size)
{
    std::vector<unsigned char> bytes(size);
    Check(BCryptGenRandom(nullptr, bytes.data(), static_cast<ULONG>(bytes.size()),
                          BCRYPT_USE_SYSTEM_PREFERRED_RNG),
          "BCryptGenRandom");
    return bytes;
}

// The password as UTF-8, the encoding every platform's PBKDF2 expects for text.
void Utf8Password(std::wstring_view password, SecretBytes& utf8)
{
    if (password.empty()) {
        utf8.Resize(0);
        return;
    }
    std::wstring wide(password);
    const int length = static_cast<int>(wide.size());
    const int size = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), length, nullptr, 0, nullptr, nullptr);
    if (size <= 0) {
        SecureZeroMemory(wide.data(), wide.size() * sizeof(wchar_t));
        throw SecretCipherError("The master password could not be converted to UTF-8.");
    }
    std::vector<char> buffer(static_cast<std::size_t>(size));
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), length, buffer.data(), size, nullptr, nullptr);
    utf8.Resize(buffer.size());
    std::memcpy(utf8.Data(), buffer.data(), buffer.size());
    SecureZeroMemory(buffer.data(), buffer.size());
    SecureZeroMemory(wide.data(), wide.size() * sizeof(wchar_t));
}

// BCryptSetProperty takes the chaining mode as a non-const byte buffer holding the wide string.
std::vector<UCHAR> GcmChainingMode()
{
    constexpr std::wstring_view mode = BCRYPT_CHAIN_MODE_GCM;
    std::vector<UCHAR> bytes((mode.size() + 1) * sizeof(wchar_t), 0);
    std::memcpy(bytes.data(), mode.data(), mode.size() * sizeof(wchar_t));
    return bytes;
}

BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO GcmInfo(std::vector<unsigned char>& nonce,
                                              std::vector<unsigned char>& tag)
{
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info{};
    info.cbSize = sizeof(info);
    info.dwInfoVersion = BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO_VERSION;
    info.pbNonce = nonce.data();
    info.cbNonce = static_cast<ULONG>(nonce.size());
    info.pbTag = tag.data();
    info.cbTag = static_cast<ULONG>(tag.size());
    return info;
}

} // namespace

struct MasterKeyCipher::Key {
    AlgorithmProvider aes{BCRYPT_AES_ALGORITHM, 0};
    BCRYPT_KEY_HANDLE handle = nullptr;

    Key() = default;
    ~Key()
    {
        if (handle != nullptr) {
            BCryptDestroyKey(handle);
        }
    }
    Key(const Key&) = delete;
    Key& operator=(const Key&) = delete;
    Key(Key&&) = delete;
    Key& operator=(Key&&) = delete;
};

std::vector<unsigned char> MasterKeyCipher::NewSalt()
{
    return RandomBytes(SALT_SIZE);
}

MasterKeyCipher::MasterKeyCipher(std::wstring_view password, const std::vector<unsigned char>& salt,
                                 unsigned long iterations)
    : m_key(std::make_unique<Key>())
{
    SecretBytes passwordBytes(0);
    Utf8Password(password, passwordBytes);
    std::vector<unsigned char> saltBytes = salt;
    SecretBytes keyBytes(KEY_SIZE);
    {
        const AlgorithmProvider hmac(BCRYPT_SHA256_ALGORITHM, BCRYPT_ALG_HANDLE_HMAC_FLAG);
        Check(BCryptDeriveKeyPBKDF2(hmac.Get(), passwordBytes.Data(), passwordBytes.Size(), saltBytes.data(),
                                    static_cast<ULONG>(saltBytes.size()), iterations, keyBytes.Data(),
                                    keyBytes.Size(), 0),
              "BCryptDeriveKeyPBKDF2");
    }
    std::vector<UCHAR> mode = GcmChainingMode();
    Check(BCryptSetProperty(m_key->aes.Get(), BCRYPT_CHAINING_MODE, mode.data(),
                            static_cast<ULONG>(mode.size()), 0),
          "BCryptSetProperty");
    Check(BCryptGenerateSymmetricKey(m_key->aes.Get(), &m_key->handle, nullptr, 0, keyBytes.Data(),
                                     keyBytes.Size(), 0),
          "BCryptGenerateSymmetricKey");
}

MasterKeyCipher::~MasterKeyCipher() = default;

std::string MasterKeyCipher::Seal(std::string_view plain) const
{
    std::vector<unsigned char> nonce = RandomBytes(NONCE_SIZE);
    std::vector<unsigned char> tag(TAG_SIZE);
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info = GcmInfo(nonce, tag);
    SecretBytes plainBytes(plain);
    std::vector<unsigned char> cipherText(plain.size());
    ULONG written = 0;
    Check(BCryptEncrypt(m_key->handle, plainBytes.Data(), plainBytes.Size(), &info, nullptr, 0,
                        cipherText.data(), static_cast<ULONG>(cipherText.size()), &written, 0),
          "BCryptEncrypt");

    std::vector<unsigned char> sealed = nonce;
    sealed.insert(sealed.end(), cipherText.begin(), cipherText.end());
    sealed.insert(sealed.end(), tag.begin(), tag.end());
    return ProtectedValue::Compose(Protection::MasterKey, EncodeBase64(sealed));
}

std::optional<std::string> MasterKeyCipher::Open(std::string_view stored) const
{
    const ProtectedValue value = ProtectedValue::Parse(stored);
    if (value.protection != Protection::MasterKey) {
        return std::nullopt;
    }
    const std::optional<std::vector<unsigned char>> sealed = DecodeBase64(value.payload);
    if (!sealed || sealed->size() < NONCE_SIZE + TAG_SIZE) {
        return std::nullopt;
    }

    const auto textBegin = sealed->begin() + NONCE_SIZE;
    const auto textEnd = sealed->end() - TAG_SIZE;
    std::vector<unsigned char> nonce(sealed->begin(), textBegin);
    std::vector<unsigned char> cipherText(textBegin, textEnd);
    std::vector<unsigned char> tag(textEnd, sealed->end());
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info = GcmInfo(nonce, tag);
    SecretBytes plainBytes(cipherText.size());
    ULONG written = 0;
    // A wrong key and an altered value both fail the tag check: for the caller, the value does not open.
    if (BCryptDecrypt(m_key->handle, cipherText.data(), static_cast<ULONG>(cipherText.size()), &info, nullptr,
                      0, plainBytes.Data(), plainBytes.Size(), &written, 0) < 0) {
        return std::nullopt;
    }
    return plainBytes.Text();
}

} // namespace ConnectSecrets

#endif // _WIN32
