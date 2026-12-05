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
#include <string_view>

namespace SqlValues {

// Offset of a TIMESTAMP WITH TIME ZONE value, in the shape OCIDateTimeGetTimeZoneOffset returns it:
// the sign applies to both parts, so -03:30 is {-3, -30} and -00:30 is {0, -30}.
struct TimeZoneOffset {
    signed char hours;
    signed char minutes;
};

// Reads the text OCIDateTimeToText writes for the TZH:TZM format, such as "+01:00" or "-03:30".
//
// A client whose time zone file is older than the server's refuses (ORA-01805) to give the offset of
// a value stored with a named region, yet OCIDateTimeToText still renders that offset with the
// client's own rules: this text is then the only way left to read it. Returns nothing when the text
// is not a signed HH:MM offset.
std::optional<TimeZoneOffset> ParseTimeZoneOffset(std::string_view text);

} // namespace SqlValues
