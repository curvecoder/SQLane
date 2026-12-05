// The functions of SQLTools/Platform/ExceptionHandling.cpp that the editor sources call, for the CMake build
// under GCC and Clang. The original reports through MFC dialogs and a Win32 stack tracer; here an exception
// that reaches a default handler is written to the standard error and counted, so that a test sees it.
#include "ExceptionHandlingStandIn.h"

#include <Platform/ExceptionHandling.h>

#include <atomic>
#include <iostream>
#include <stdexcept>
#include <string>

namespace
{
std::atomic<int> g_handledExceptions{0};

void Report(const char* what, const char* file, int line)
{
    ++g_handledExceptions;
    std::cerr << "Platform::DefaultHandler: " << what << " (" << file << ':' << line << ")\n";
}
} // namespace

namespace compat
{
int HandledExceptionCount()
{
    return g_handledExceptions.load();
}
} // namespace compat

namespace Platform
{
void DefaultHandler(const char* file, int line)
{
    Report("unknown exception", file, line);
}

void DefaultHandler(const std::exception& exception, const char* file, int line)
{
    Report(exception.what(), file, line);
}

// The application records the stack of a throw for its error report; there is no report here.
void TraceStackOnThrow()
{
}

// The frame check guards the MFC message loop of the application, which the tests do not have.
ExceptionFrame::ExceptionFrame() = default;

ExceptionFrame::~ExceptionFrame() = default;

void CheckExceptionFrame(const char* /*file*/, int /*line*/)
{
}

void StackOverflowGuard::Throw(const char* file, int line)
{
    throw std::runtime_error(std::string("Stack overflow guard at ") + file + ':' + std::to_string(line));
}
} // namespace Platform
