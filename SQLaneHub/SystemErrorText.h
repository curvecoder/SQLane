// The text Windows gives for an error code, shown to the user after a failed call.

#pragma once

#include <string>

[[nodiscard]] std::wstring SystemErrorText(DWORD code);
