/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2004 Aleksey
 *
 *
 * Kochetov

    This program is free software; you can redistribute it and/or modify
    it under the terms


 * * * of the GNU General Public License as published by
    the Free Software Foundation; either version 2
 * of
 * the
 * License, or
    (at your option) any later version.

    This program is distributed in the
 * hope
 * that it
 * will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of

 *
 * MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more
 *
 * details.

    You should
 * have received a copy of the GNU General Public License
    along with this
 *
 * program; if not, write to the
 * Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston,
 * MA
 * 02111-1307  USA
*/

// The profile that "SQLane /profile=<reference>" opens, added on 2026-12-10 (roadmap item 11, lot 2).
// SQLane Hub starts one SQLane per connection and must name the connection without passing its password,
// which /connect= would show to every other process. A connection has no identifier of its own: the
// reference is its signature, the one ConnectEntry::IsSignatureEql compares, written like /connect=
// without the password: user@alias, or user@host:port:sid and user@host:port/service for a direct one.

#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ConnectProfiles {

// What identifies a saved connection, as stored in connections.xml.
struct ProfileSignature {
    std::wstring user;
    bool direct = false;
    std::wstring alias; // for a connection through a TNS alias
    std::wstring host;  // for a direct connection
    std::wstring port;
    std::wstring sid; // the SID or the service name
};

class ProfileReference {
public:
    // "user@target", spaces around either part ignored; nothing when either part is blank.
    [[nodiscard]] static std::optional<ProfileReference> Parse(std::wstring_view text);
    // The reference that names `profile`, as SQLane Hub writes it.
    [[nodiscard]] static ProfileReference Of(const ProfileSignature& profile);

    // Names compare as Oracle and ConnectEntry::IsSignatureEql do, ignoring case; a direct target takes
    // either ':' or '/' before the SID or service.
    [[nodiscard]] bool Matches(const ProfileSignature& profile) const;
    [[nodiscard]] std::wstring ToString() const;

private:
    ProfileReference(std::wstring user, std::wstring target);

    std::wstring m_user;
    std::wstring m_target;
};

// The first profile the reference names, as ConnectData::Find takes the first of duplicates.
[[nodiscard]] std::optional<std::size_t> FindProfile(const std::vector<ProfileSignature>& profiles,
                                                     const ProfileReference& reference);

} // namespace ConnectProfiles
