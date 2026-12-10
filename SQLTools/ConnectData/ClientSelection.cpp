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

#include "ConnectData/ClientSelection.h"

#include <optional>
#include <string>
#include <string_view>

namespace ClientSelection {

Decision Decide(std::wstring_view wanted, bool declared, const std::optional<std::wstring>& loaded,
                std::wstring_view preset)
{
    const std::wstring current = loaded ? *loaded : std::wstring(preset);
    if (wanted.empty() || !declared || wanted == current) {
        return Decision{Step::KeepEnvironment, current};
    }
    if (loaded) {
        return Decision{Step::OpenElsewhere, current};
    }
    return Decision{Step::ApplyClient, std::wstring(wanted)};
}

} // namespace ClientSelection
