// Common::AppLoadTextFromResources (SQLTools/Common/ResourceText.cpp) for the CMake build under GCC and Clang.
// The original reads the resources linked into SQLTools.exe; a test program has none, so a caller falls back
// as it does when a resource is missing (the settings readers then report the missing file).
#include "stdafx.h"

#include <COMMON/ResourceText.h>

#include <string>

namespace Common
{
bool AppLoadTextFromResources(LPCTSTR /*name*/, LPCTSTR /*type*/, std::string& text)
{
    text.clear();
    return false;
}
} // namespace Common
