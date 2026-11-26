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

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ConnectSecrets {

// Base64 of RFC 4648 (standard alphabet, with padding, no line breaks): the text form of the
// protected values of connections.xml.
std::string EncodeBase64(const std::vector<unsigned char>& bytes);

// The bytes of a base64 text, or nothing when the text is not exactly what EncodeBase64 would produce
// (length, alphabet, padding, unused bits): a stored value that does not decode exactly has been altered,
// and is refused rather than read approximately.
std::optional<std::vector<unsigned char>> DecodeBase64(std::string_view text);

} // namespace ConnectSecrets
