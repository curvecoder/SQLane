/*
    Copyright (C) 2002 Aleksey Kochetov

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

#include <cstdint>

namespace OpenEditor {

// The workspace file (`block_mode`) and the recent file list (`sel_md`) store the mode as an integer, hence
// the fixed values: a new mode is appended, never inserted.
enum class EBlockMode : std::uint8_t {
    Stream = 0,
    Column = 1,
    // No mode recorded: a fresh undo context, a workspace view saved without the attribute.
    Undefined = 2,
};

} // namespace OpenEditor
