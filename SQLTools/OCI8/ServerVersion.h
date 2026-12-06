/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2015 Aleksey Kochetov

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

// Split from OCI8/Connect.h on 2026-12-06: the dictionary loaders compare server versions without
// depending on the Oracle Call Interface, so that they build and are tested without oci.h.

#pragma once

namespace OCI8 {

// A plain enum on purpose: the loaders and the connection compare versions with < and >, and its order is the
// order of the releases.
enum EServerVersion {
    esvServer7X,
    esvServer73X,
    esvServer80X,
    esvServer81X,
    esvServer9X,
    esvServer10X,
    esvServer11X,
    esvServer112,
    esvServer12X,
    esvServer19X,
    esvServer21X,
    esvServer23X,     // 23ai
    esvServerUnknown, // sentinel: sorts above every real version, so it must stay last
};

} // namespace OCI8
