// What the tests can ask of compat/winapi/ExceptionHandlingStandIn.cpp.
#pragma once

namespace compat
{
// Number of exceptions that reached Platform::DefaultHandler since the start of the program: the legacy
// sources catch and report them instead of letting them through.
int HandledExceptionCount();
} // namespace compat
