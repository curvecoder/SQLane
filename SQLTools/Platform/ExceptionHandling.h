/*
    Copyright (C) 2002 Aleksey Kochetov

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

// 25.12.2004 (AK) Added AppException - an untraceable exception
// 17.01.2005 (ak) added THROW_APP_EXCEPTION macro

#pragma once
#ifndef __ExceptionHandling_h__
#define __ExceptionHandling_h__

#include <string>
#include <exception>
#include <stdexcept>
#include <Platform/SEException.h>
#include <Text/MyUtf.h>

// _ASSERTE comes from the MSVC debug CRT. The lexers and the editor helpers that use it are also
// compiled by GCC and Clang for the tests, where the standard assert carries the same meaning.
#if defined(_MSC_VER)
#include <crtdbg.h>
#elif !defined(_ASSERTE)
#include <cassert>
#define _ASSERTE(expr) assert(expr)
#endif


namespace Platform
{
    // AppException is an untraceable exception,
    // it means that
    //      we don't call TraceStackOnThrow
    //      we don't show a bug report dialog in catch block
    // We should use it to break execution of a procedure and an show error message
    //
    // It derives from std::runtime_error rather than std::exception: constructing std::exception from
    // a message is an MSVC extension, and runtime_error keeps the message for what() everywhere.
    class AppException : public std::runtime_error
    {
    public:
        explicit AppException (const char* what)          : std::runtime_error(what) {}
        explicit AppException (const std::string& what)   : std::runtime_error(what) {}
        explicit AppException (const wchar_t* what)       : std::runtime_error(Text::str(what)) {}
        explicit AppException (const std::wstring& what)  : std::runtime_error(Text::str(what)) {}
    };

    typedef void (*AppInfoFn)(std::string& programName, std::string& infoText, std::string& reportPrefix);
    void SetAppInfoFn (AppInfoFn);

    // Exception capture for the unattended suites.
    //
    // A bug report is normally shown by a modal CErrorDlg. Raised on the UI
    // thread that blocks the message loop, so an unattended /AutomatedTesting run
    // cannot answer its COM caller any more: the harness observes only a timeout
    // and the report is lost with the process it had to kill. While capture is on
    // the report is appended to an in-memory buffer instead of being shown, and
    // TestController::Handle drains that buffer into the command's result - so it
    // arrives in the suite's *.out transcript, next to the checks, which is where
    // a failure is expected to explain itself.
    //
    // Capture covers both ways an exception can surface during a run: one thrown
    // inside a command (caught by TestController::Handle directly) and one thrown
    // asynchronously from idle or paint, which reaches Platform::DefaultHandler
    // through a top-level frame handler and would otherwise be attributed to
    // whatever command happened to run next.
    //
    // Interactive runs must leave capture off: there somebody is watching, and the
    // dialog is the report. Same reasoning as LineMapper::DebugSelfTest's
    // unattended reporting in OEFolding.cpp.
    void SetExceptionCapture (bool bCapture);   // turning capture on clears the buffer

    // Drains the captured reports into `out`; returns false when nothing was
    // captured, so a caller can tell "clean run" from "report appended".
    bool TakeCapturedExceptions (std::string& out);

    void DefaultHandler (const char* file, int line); // for ...
    void DefaultHandler (const std::exception&, const char* file, int line);
#ifdef _AFX
    void DefaultHandler (CException*, const char* file, int line);
#endif//_AFX

    void TraceStackOnThrow ();

    class ExceptionFrame {
    public:
        ExceptionFrame ();
        ~ExceptionFrame ();
    };

    void CheckExceptionFrame (const char* file, int line);

     [[noreturn]] void terminate();

     class StackOverflowGuard {
        int& m_counter;
     public:
        StackOverflowGuard (int& counter, int limit, const char* file, int line) 
        : m_counter(counter) { 
             if (++m_counter > limit) 
                 Throw(file, line);
        }
        ~StackOverflowGuard () { m_counter--; }

        void Throw (const char* file, int line);
     };
}
#define STACK_OVERFLOW_GUARD(limit) \
    static int __LINE__##counter; \
    Platform::StackOverflowGuard __LINE__##StackOverflowGuard(__LINE__##counter, limit, __FILE__, __LINE__);

#define THROW_APP_EXCEPTION(msg)    do { ASSERT_EXCEPTION_FRAME; throw Platform::AppException((msg)); } while(false)
#define THROW_STD_EXCEPTION(msg)    do { ASSERT_EXCEPTION_FRAME; throw std::runtime_error((msg)); } while(false)
#define _CHECK_AND_THROW_(x, msg)   { ASSERT_EXCEPTION_FRAME; if (!(x)) { _ASSERTE(0); throw std::runtime_error((msg)); } }

#define DEFAULT_HANDLER(x)          Platform::DefaultHandler(x, __FILE__, __LINE__);
#define DEFAULT_HANDLER_ALL         Platform::DefaultHandler(__FILE__, __LINE__);

#ifdef _AFX
#define _COMMON_DEFAULT_HANDLER_ \
    catch (CException* x)           { DEFAULT_HANDLER(x); } \
    catch (const std::exception& x) { DEFAULT_HANDLER(x); } \
    catch (...)                     { DEFAULT_HANDLER_ALL; }
#else
#define _COMMON_DEFAULT_HANDLER_ \
    catch (const std::exception& x) { DEFAULT_HANDLER(x); } \
    catch (...)                     { DEFAULT_HANDLER_ALL; }
#endif//_AFX

// Closes the try block of a destructor. An exception leaving a destructor ends the program (destructors
// are noexcept), or, during stack unwinding, would meet another one in flight. What a destructor releases
// (a handle, memory, a temporary file) has no caller left to report to, so the failure is dropped and the
// object is gone either way; under /EHa this also covers structured exceptions (Platform/SEException.cpp).
#define _DESTRUCTOR_HANDLER_ catch (...) { /* see the comment above the macro */ }

#if !defined(NDEBUG) && !defined(_CONSOLE)
#define EXCEPTION_FRAME Platform::ExceptionFrame frame##__LINE__
#define ASSERT_EXCEPTION_FRAME Platform::CheckExceptionFrame(__FILE__, __LINE__)
#else
#define EXCEPTION_FRAME
#define ASSERT_EXCEPTION_FRAME
#endif

#endif//__ExceptionHandling_h__
