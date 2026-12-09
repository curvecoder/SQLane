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

#include "ConnectData/ProfileReference.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ConnectProfiles {

namespace {

constexpr std::wstring_view kBlanks = L" \t";

std::wstring_view Trimmed(std::wstring_view text)
{
    const std::size_t first = text.find_first_not_of(kBlanks);
    if (first == std::wstring_view::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(kBlanks) - first + 1);
}

wchar_t Upper(wchar_t c)
{
    return c >= L'a' && c <= L'z' ? static_cast<wchar_t>(c - L'a' + L'A') : c;
}

// ASCII only, as Oracle identifiers and TNS aliases are.
bool SameName(std::wstring_view left, std::wstring_view right)
{
    return std::equal(left.begin(), left.end(), right.begin(), right.end(),
                      [](wchar_t l, wchar_t r) { return Upper(l) == Upper(r); });
}

// host:port:sid or host:port/service, split at the first ':' and at the first ':' or '/' after it.
bool SameDirectTarget(std::wstring_view target, const ProfileSignature& profile)
{
    const std::size_t hostEnd = target.find(L':');
    if (hostEnd == std::wstring_view::npos) {
        return false;
    }
    const std::size_t portEnd = target.find_first_of(L":/", hostEnd + 1);
    if (portEnd == std::wstring_view::npos) {
        return false;
    }
    return SameName(target.substr(0, hostEnd), profile.host) &&
           SameName(target.substr(hostEnd + 1, portEnd - hostEnd - 1), profile.port) &&
           SameName(target.substr(portEnd + 1), profile.sid);
}

} // namespace

std::optional<ProfileReference> ProfileReference::Parse(std::wstring_view text)
{
    const std::size_t at = text.find(L'@');
    if (at == std::wstring_view::npos) {
        return std::nullopt;
    }
    const std::wstring_view user = Trimmed(text.substr(0, at));
    const std::wstring_view target = Trimmed(text.substr(at + 1));
    // A '/' in the user part is the password of the /connect= syntax, which a reference never carries.
    if (user.empty() || target.empty() || user.find(L'/') != std::wstring_view::npos) {
        return std::nullopt;
    }
    return ProfileReference(std::wstring(user), std::wstring(target));
}

ProfileReference ProfileReference::Of(const ProfileSignature& profile)
{
    if (!profile.direct) {
        return {profile.user, profile.alias};
    }
    return {profile.user, profile.host + L':' + profile.port + L'/' + profile.sid};
}

ProfileReference::ProfileReference(std::wstring user, std::wstring target)
    : m_user(std::move(user)), m_target(std::move(target))
{
}

bool ProfileReference::Matches(const ProfileSignature& profile) const
{
    if (!SameName(m_user, profile.user)) {
        return false;
    }
    if (!profile.direct) {
        return SameName(m_target, profile.alias);
    }
    return SameDirectTarget(m_target, profile);
}

std::wstring ProfileReference::ToString() const
{
    return m_user + L'@' + m_target;
}

std::optional<std::size_t> FindProfile(const std::vector<ProfileSignature>& profiles,
                                       const ProfileReference& reference)
{
    const auto found =
        std::find_if(profiles.begin(), profiles.end(),
                     [&reference](const ProfileSignature& profile) { return reference.Matches(profile); });
    if (found == profiles.end()) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(std::distance(profiles.begin(), found));
}

} // namespace ConnectProfiles
