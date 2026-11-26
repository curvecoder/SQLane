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

#include "ConnectData/Base64Text.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ConnectSecrets {

namespace {

constexpr std::string_view ALPHABET = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
constexpr char PADDING = '=';
constexpr std::size_t BYTES_PER_GROUP = 3;
constexpr std::size_t CHARACTERS_PER_GROUP = 4;
// Where each of the three bytes of a group sits in its 24 bits.
constexpr std::array<std::uint32_t, BYTES_PER_GROUP> BYTE_SHIFTS = {16U, 8U, 0U};

// The 24 bits of one group of four characters, and how many of its three bytes are data.
struct DecodedGroup {
    std::uint32_t bits;
    std::size_t byteCount;
};

std::optional<DecodedGroup> DecodeGroup(std::string_view group, bool last)
{
    const std::size_t kept = group.find_last_not_of(PADDING);
    if (kept == std::string_view::npos) {
        return std::nullopt;
    }
    const std::size_t padding = group.size() - 1 - kept;
    if (padding > 2 || (padding > 0 && !last)) {
        return std::nullopt;
    }

    std::uint32_t bits = 0;
    for (std::size_t position = 0; position < group.size(); ++position) {
        std::uint32_t sextet = 0;
        if (position <= kept) {
            const std::size_t value = ALPHABET.find(group.at(position));
            if (value == std::string_view::npos) {
                return std::nullopt;
            }
            sextet = static_cast<std::uint32_t>(value);
        }
        bits = (bits << 6U) | sextet;
    }

    // The bits under the padding must be zero, as EncodeBase64 writes them: otherwise two texts would
    // decode to the same bytes, and an altered value could pass for the original.
    const std::uint32_t unused = (1U << (8U * padding)) - 1U;
    if ((bits & unused) != 0) {
        return std::nullopt;
    }
    return DecodedGroup{bits, BYTES_PER_GROUP - padding};
}

} // namespace

std::string EncodeBase64(const std::vector<unsigned char>& bytes)
{
    std::string text;
    text.reserve((bytes.size() + BYTES_PER_GROUP - 1) / BYTES_PER_GROUP * CHARACTERS_PER_GROUP);
    for (std::size_t index = 0; index < bytes.size(); index += BYTES_PER_GROUP) {
        const std::size_t count = std::min(BYTES_PER_GROUP, bytes.size() - index);
        std::uint32_t bits = 0;
        for (std::size_t offset = 0; offset < BYTES_PER_GROUP; ++offset) {
            bits = (bits << 8U) | (offset < count ? bytes.at(index + offset) : 0U);
        }
        for (std::size_t position = 0; position < CHARACTERS_PER_GROUP; ++position) {
            const std::uint32_t sextet = (bits >> (18U - (6U * position))) & 0x3FU;
            text += position <= count ? ALPHABET.at(sextet) : PADDING;
        }
    }
    return text;
}

std::optional<std::vector<unsigned char>> DecodeBase64(std::string_view text)
{
    if (text.size() % CHARACTERS_PER_GROUP != 0) {
        return std::nullopt;
    }

    std::vector<unsigned char> bytes;
    bytes.reserve(text.size() / CHARACTERS_PER_GROUP * BYTES_PER_GROUP);
    for (std::size_t index = 0; index < text.size(); index += CHARACTERS_PER_GROUP) {
        const bool last = index + CHARACTERS_PER_GROUP == text.size();
        const std::optional<DecodedGroup> group = DecodeGroup(text.substr(index, CHARACTERS_PER_GROUP), last);
        if (!group) {
            return std::nullopt;
        }
        for (std::size_t offset = 0; offset < group->byteCount; ++offset) {
            bytes.push_back(static_cast<unsigned char>((group->bits >> BYTE_SHIFTS.at(offset)) & 0xFFU));
        }
    }
    return bytes;
}

} // namespace ConnectSecrets
