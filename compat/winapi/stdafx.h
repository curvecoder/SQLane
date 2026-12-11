// Stands in for SQLTools/StdAfx.h in the CMake build under GCC and Clang: the legacy editor sources include
// "stdafx.h" first, and this directory comes before SQLTools/ on their include path. It gives them what the
// MFC precompiled header gave them (Win32 types, the MFC diagnostics macros, the using declarations of the
// original), without MFC. _AFX stays undefined, so the MFC-only parts of the sources are left out as they
// were written to be; _MFC_VER is the version the application is built with (Visual Studio 2026, MFC 14.00).
#pragma once

#include "Win32Api.h"

#include <boost/noncopyable.hpp>

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <fstream>
#include <list>
#include <map>
#include <memory>
#include <new>
#include <sstream>
#include <string>
#include <typeinfo>
#include <vector>

#define _MFC_VER 0x0E00
#define __int64 long long

// Active with _DEBUG only, as in MFC and the MSVC runtime: some sources keep an assertion true only in a
// _DEBUG build (UndoStack::removeAllAbove unlinks the items it deletes under #ifdef _DEBUG).
#ifdef _DEBUG
#define ASSERT(expr) assert(expr)
#define _ASSERTE(expr) assert(expr)
#else
#define ASSERT(expr) ((void)0)
#define _ASSERTE(expr) ((void)0)
#endif
#define VERIFY(expr) (expr)
#define TRACE(...) ((void)0)
#define TRACE0(text) ((void)0)
#define TRACE1(format, argument) ((void)0)

#include <Platform/ExceptionHandling.h>

using boost::noncopyable;
using std::endl;
using std::ends;
using std::istringstream;
using std::max;
using std::min;
using std::ostringstream;
using std::string;
using std::type_info;
using std::vector;

#define LPSCSTR static const char*
