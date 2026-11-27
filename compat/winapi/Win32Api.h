// Win32 types, constants and functions used by the editor sources, for the CMake build under GCC and Clang.
//
// The application is built by MSBuild against the Windows SDK and never sees this file. The CMake build
// compiles the editor's legacy sources (Storage, UndoStack, Settings, LanguageManager and its language
// supports, EditContext) outside the strict list so that they can be tested on Linux; their few Win32 calls
// are answered here instead of being rewritten in the sources (decision of 2026-11-27). Only what those
// sources use is provided, with the behaviour they rely on.
#pragma once

#include <cstdint>
#include <cstdio>

using BYTE = unsigned char;
using WORD = unsigned short;
using DWORD = std::uint32_t;
using UINT = unsigned int;
using BOOL = int;
using WCHAR = wchar_t;
using LPVOID = void*;
using LPSTR = char*;
using LPCSTR = const char*;
using LPWSTR = wchar_t*;
using LPCWSTR = const wchar_t*;
using COLORREF = DWORD;
using HANDLE = void*;
// The application is built with UNICODE.
using TCHAR = wchar_t;
using LPTSTR = wchar_t*;
using LPCTSTR = const wchar_t*;
using errno_t = int;

#define MAKEINTRESOURCE(id) (reinterpret_cast<LPCTSTR>(static_cast<std::uintptr_t>(id)))
#define RT_HTML MAKEINTRESOURCE(23)

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

constexpr UINT CP_ACP = 0;
constexpr UINT CP_OEMCP = 1;
constexpr UINT CP_UTF8 = 65001;
// The code page CP_ACP and CP_OEMCP stand for here: Windows-1252, the ANSI code page of a western Windows.
constexpr UINT CP_WESTERN_EUROPEAN = 1252;

constexpr int COLOR_WINDOW = 5;
constexpr int COLOR_WINDOWTEXT = 8;

constexpr COLORREF RGB(int red, int green, int blue)
{
    return static_cast<COLORREF>(static_cast<BYTE>(red))
           | (static_cast<COLORREF>(static_cast<BYTE>(green)) << 8U)
           | (static_cast<COLORREF>(static_cast<BYTE>(blue)) << 16U);
}

UINT GetACP();
UINT GetOEMCP();

// Same contract as Win32 for the code pages above (CP_UTF8 exact, CP_ACP and CP_OEMCP as Windows-1252):
// a length of -1 reads up to and including the terminating zero, a destination size of 0 returns the
// size needed, a destination too small returns 0. wchar_t holds one code point: it is 32 bits wide here.
int MultiByteToWideChar(UINT codePage, DWORD flags, const char* source, int sourceLength,
                        wchar_t* destination, int destinationSize);
int WideCharToMultiByte(UINT codePage, DWORD flags, const wchar_t* source, int sourceLength,
                        char* destination, int destinationSize, const char* defaultChar,
                        BOOL* usedDefaultChar);

// The default colours of a Windows theme: black text on a white window.
DWORD GetSysColor(int index);

// Paths: wide names are UTF-8 on the file system; both separators are accepted.
BOOL PathFileExists(LPCTSTR path);
LPTSTR PathFindFileName(LPCTSTR path);
errno_t _wfopen_s(FILE** file, const wchar_t* path, const wchar_t* mode);

// MSVC runtime functions that GCC's library names differently.
int stricmp(const char* left, const char* right);
int _stricmp(const char* left, const char* right);
int strnicmp(const char* left, const char* right, unsigned long count);
int _strnicmp(const char* left, const char* right, unsigned long count);
int wcsicmp(const wchar_t* left, const wchar_t* right);
int _wcsicmp(const wchar_t* left, const wchar_t* right);
int wcsnicmp(const wchar_t* left, const wchar_t* right, unsigned long count);
int _wcsnicmp(const wchar_t* left, const wchar_t* right, unsigned long count);
long long _atoi64(const char* text);
char* itoa(int value, char* buffer, int radix);
char* _itoa(int value, char* buffer, int radix);
char* ultoa(unsigned long value, char* buffer, int radix);
char* _i64toa(long long value, char* buffer, int radix);
char* _ui64toa(unsigned long long value, char* buffer, int radix);
char* _gcvt(double value, int digits, char* buffer);
