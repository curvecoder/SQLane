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

#include <string>
#include <string_view>

namespace ConnectSecrets {

/// The database a connection goes to: a TNS alias, or host, port and SID (or service) for a direct
/// connection.
struct ConnectTarget {
    std::string_view alias;
    std::string_view host;
    std::string_view port;
    std::string_view sid;
    bool direct = false;
};

/// The prompt that asks for the password of `user` when the connection has none: Enter password for
/// "user@alias": or, for a direct connection, "user@host:port:sid".
[[nodiscard]] std::string password_prompt(std::string_view user, const ConnectTarget& target);

} // namespace ConnectSecrets
