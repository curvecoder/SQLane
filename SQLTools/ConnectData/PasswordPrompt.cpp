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

#include "ConnectData/PasswordPrompt.h"

#include <string>
#include <string_view>

namespace ConnectSecrets {

std::string password_prompt(std::string_view user, const ConnectTarget& target)
{
    std::string prompt = "Enter password for \"";
    prompt += user;
    prompt += '@';
    if (!target.direct) {
        prompt += target.alias;
    } else {
        prompt += target.host;
        prompt += ':';
        prompt += target.port;
        prompt += ':';
        prompt += target.sid;
    }
    prompt += "\":";
    return prompt;
}

} // namespace ConnectSecrets
