#include "Win32Api.h"

#include <sys/stat.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <string>
#include <strings.h>

namespace
{
// Code points of the bytes 0x80 to 0x9F in Windows-1252; the five bytes the code page leaves undefined map
// to the C1 control of the same value, as MultiByteToWideChar does.
constexpr std::array<char32_t, 32> kWindows1252High = {
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
    0x2039, 0x0152, 0x008D, 0x017D, 0x008F, 0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
    0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178};

constexpr char32_t kReplacementCharacter = 0xFFFD;

bool IsWesternEuropean(UINT codePage)
{
    return codePage == CP_ACP || codePage == CP_OEMCP || codePage == CP_WESTERN_EUROPEAN;
}

char32_t DecodeWindows1252(unsigned char byte)
{
    if (byte >= 0x80 && byte <= 0x9F)
        return kWindows1252High[static_cast<std::size_t>(byte - 0x80)];
    return byte;
}

// The byte for a code point, or -1 when Windows-1252 has none.
int EncodeWindows1252(char32_t codePoint)
{
    if (codePoint < 0x80 || (codePoint >= 0xA0 && codePoint <= 0xFF))
        return static_cast<int>(codePoint);
    const auto* found = std::find(kWindows1252High.begin(), kWindows1252High.end(), codePoint);
    if (found == kWindows1252High.end())
        return -1;
    return 0x80 + static_cast<int>(found - kWindows1252High.begin());
}

// Length of the UTF-8 sequence that starts at `text`, and its code point; an invalid sequence counts as one
// byte decoded as U+FFFD, which is what Windows does without MB_ERR_INVALID_CHARS.
std::size_t DecodeUtf8(const unsigned char* text, std::size_t available, char32_t& codePoint)
{
    const unsigned char lead = text[0];
    std::size_t length = 0;
    char32_t value = 0;
    char32_t minimum = 0;
    if (lead < 0x80)
    {
        codePoint = lead;
        return 1;
    }
    if ((lead & 0xE0U) == 0xC0U)
    {
        length = 2;
        value = lead & 0x1FU;
        minimum = 0x80;
    }
    else if ((lead & 0xF0U) == 0xE0U)
    {
        length = 3;
        value = lead & 0x0FU;
        minimum = 0x800;
    }
    else if ((lead & 0xF8U) == 0xF0U)
    {
        length = 4;
        value = lead & 0x07U;
        minimum = 0x10000;
    }
    codePoint = kReplacementCharacter;
    if (length == 0 || length > available)
        return 1;
    for (std::size_t i = 1; i < length; ++i)
    {
        if ((text[i] & 0xC0U) != 0x80U)
            return 1;
        value = (value << 6U) | (text[i] & 0x3FU);
    }
    if (value < minimum || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF))
        return 1;
    codePoint = value;
    return length;
}

void EncodeUtf8(char32_t codePoint, std::string& out)
{
    if (codePoint > 0x10FFFF || (codePoint >= 0xD800 && codePoint <= 0xDFFF))
        codePoint = kReplacementCharacter;
    if (codePoint < 0x80)
    {
        out += static_cast<char>(codePoint);
    }
    else if (codePoint < 0x800)
    {
        out += static_cast<char>(0xC0U | (codePoint >> 6U));
        out += static_cast<char>(0x80U | (codePoint & 0x3FU));
    }
    else if (codePoint < 0x10000)
    {
        out += static_cast<char>(0xE0U | (codePoint >> 12U));
        out += static_cast<char>(0x80U | ((codePoint >> 6U) & 0x3FU));
        out += static_cast<char>(0x80U | (codePoint & 0x3FU));
    }
    else
    {
        out += static_cast<char>(0xF0U | (codePoint >> 18U));
        out += static_cast<char>(0x80U | ((codePoint >> 12U) & 0x3FU));
        out += static_cast<char>(0x80U | ((codePoint >> 6U) & 0x3FU));
        out += static_cast<char>(0x80U | (codePoint & 0x3FU));
    }
}

// The Win32 rule shared by both conversions: copy when the destination is large enough, report the size
// needed when it is 0, fail (0) when it is too small.
template <class Char, class Text>
int Deliver(const Text& converted, Char* destination, int destinationSize)
{
    const auto size = static_cast<int>(converted.size());
    if (destinationSize == 0)
        return size;
    if (destination == nullptr || destinationSize < size)
        return 0;
    std::copy(converted.begin(), converted.end(), destination);
    return size;
}

template <class Char>
std::size_t SourceLength(const Char* source, int sourceLength)
{
    if (sourceLength >= 0)
        return static_cast<std::size_t>(sourceLength);
    std::size_t length = 0;
    while (source[length] != Char{})
        ++length;
    return length + 1;   // -1 converts the terminating zero too
}

char* FormatInteger(unsigned long long magnitude, bool negative, char* buffer, int radix)
{
    static constexpr char kDigits[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    if (radix < 2 || radix > 36)
        radix = 10;
    std::string digits;
    do
    {
        digits += kDigits[magnitude % static_cast<unsigned>(radix)];
        magnitude /= static_cast<unsigned>(radix);
    } while (magnitude != 0);
    if (negative)
        digits += '-';
    std::reverse(digits.begin(), digits.end());
    std::memcpy(buffer, digits.c_str(), digits.size() + 1);
    return buffer;
}

unsigned long long Magnitude(long long value)
{
    return value < 0 ? 0ULL - static_cast<unsigned long long>(value) : static_cast<unsigned long long>(value);
}
} // namespace

UINT GetACP()
{
    return CP_WESTERN_EUROPEAN;
}

UINT GetOEMCP()
{
    return CP_WESTERN_EUROPEAN;
}

int MultiByteToWideChar(UINT codePage, DWORD /*flags*/, const char* source, int sourceLength,
                        wchar_t* destination, int destinationSize)
{
    if (source == nullptr)
        return 0;
    const std::size_t length = SourceLength(source, sourceLength);
    const auto* bytes = reinterpret_cast<const unsigned char*>(source);
    std::wstring converted;
    if (codePage == CP_UTF8)
    {
        for (std::size_t i = 0; i < length;)
        {
            char32_t codePoint = 0;
            i += DecodeUtf8(bytes + i, length - i, codePoint);
            converted += static_cast<wchar_t>(codePoint);
        }
    }
    else if (IsWesternEuropean(codePage))
    {
        for (std::size_t i = 0; i < length; ++i)
            converted += static_cast<wchar_t>(DecodeWindows1252(bytes[i]));
    }
    else
    {
        return 0;
    }
    return Deliver(converted, destination, destinationSize);
}

int WideCharToMultiByte(UINT codePage, DWORD /*flags*/, const wchar_t* source, int sourceLength,
                        char* destination, int destinationSize, const char* defaultChar,
                        BOOL* usedDefaultChar)
{
    if (source == nullptr)
        return 0;
    const std::size_t length = SourceLength(source, sourceLength);
    std::string converted;
    bool replaced = false;
    for (std::size_t i = 0; i < length; ++i)
    {
        const auto codePoint = static_cast<char32_t>(source[i]);
        if (codePage == CP_UTF8)
        {
            EncodeUtf8(codePoint, converted);
            continue;
        }
        if (!IsWesternEuropean(codePage))
            return 0;
        const int byte = EncodeWindows1252(codePoint);
        replaced = replaced || byte < 0;
        converted += byte < 0 ? (defaultChar != nullptr ? *defaultChar : '?') : static_cast<char>(byte);
    }
    if (usedDefaultChar != nullptr)
        *usedDefaultChar = replaced ? TRUE : FALSE;
    return Deliver(converted, destination, destinationSize);
}

DWORD GetSysColor(int index)
{
    return index == COLOR_WINDOW ? RGB(255, 255, 255) : RGB(0, 0, 0);
}

namespace
{
std::string NarrowPath(const wchar_t* path)
{
    std::string narrow;
    for (const wchar_t* character = path; *character != L'\0'; ++character)
        EncodeUtf8(static_cast<char32_t>(*character), narrow);
    return narrow;
}
} // namespace

BOOL PathFileExists(LPCTSTR path)
{
    if (path == nullptr)
        return FALSE;
    struct stat status{};
    return stat(NarrowPath(path).c_str(), &status) == 0 ? TRUE : FALSE;
}

LPTSTR PathFindFileName(LPCTSTR path)
{
    const wchar_t* name = path;
    for (const wchar_t* character = path; *character != L'\0'; ++character)
    {
        if (*character == L'\\' || *character == L'/')
            name = character + 1;
    }
    return const_cast<LPTSTR>(name);
}

errno_t _wfopen_s(FILE** file, const wchar_t* path, const wchar_t* mode)
{
    if (file == nullptr || path == nullptr || mode == nullptr)
        return EINVAL;
    *file = std::fopen(NarrowPath(path).c_str(), NarrowPath(mode).c_str());
    return *file != nullptr ? 0 : errno;
}

int stricmp(const char* left, const char* right)
{
    return strcasecmp(left, right);
}

int _stricmp(const char* left, const char* right)
{
    return strcasecmp(left, right);
}

int strnicmp(const char* left, const char* right, unsigned long count)
{
    return strncasecmp(left, right, count);
}

int _strnicmp(const char* left, const char* right, unsigned long count)
{
    return strncasecmp(left, right, count);
}

int wcsicmp(const wchar_t* left, const wchar_t* right)
{
    return wcscasecmp(left, right);
}

int _wcsicmp(const wchar_t* left, const wchar_t* right)
{
    return wcscasecmp(left, right);
}

int wcsnicmp(const wchar_t* left, const wchar_t* right, unsigned long count)
{
    return wcsncasecmp(left, right, count);
}

int _wcsnicmp(const wchar_t* left, const wchar_t* right, unsigned long count)
{
    return wcsncasecmp(left, right, count);
}

long long _atoi64(const char* text)
{
    return std::atoll(text);
}

char* itoa(int value, char* buffer, int radix)
{
    return FormatInteger(Magnitude(value), value < 0, buffer, radix);
}

char* _itoa(int value, char* buffer, int radix)
{
    return itoa(value, buffer, radix);
}

char* ultoa(unsigned long value, char* buffer, int radix)
{
    return FormatInteger(value, false, buffer, radix);
}

char* _i64toa(long long value, char* buffer, int radix)
{
    return FormatInteger(Magnitude(value), value < 0, buffer, radix);
}

char* _ui64toa(unsigned long long value, char* buffer, int radix)
{
    return FormatInteger(value, false, buffer, radix);
}

// %g, not the MSVC format: _gcvt keeps a trailing point ("1." for 1.0). Only the settings files written by
// the tests would see the difference, and the application, built by MSBuild, keeps the MSVC function.
char* _gcvt(double value, int digits, char* buffer)
{
    std::snprintf(buffer, 80, "%.*g", digits, value);
    return buffer;
}
