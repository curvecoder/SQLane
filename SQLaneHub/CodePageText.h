// Text converted between the UTF-16 of Windows and the bytes of a code page: connections.xml in UTF-8,
// the output of the probe in UTF-8, the messages of an Oracle client in its character set.

#pragma once

#include <string>
#include <string_view>

[[nodiscard]] std::wstring DecodedText(std::string_view bytes, UINT codePage);
[[nodiscard]] std::string EncodedText(std::wstring_view text, UINT codePage);
