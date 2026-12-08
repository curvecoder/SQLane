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

// The user's cancel of the background task under way, added on 2026-12-08. OCIBreak stops the statement that
// runs when the user cancels, but a task caught between two statements would go on with the next one: the
// dictionary reads check this request before each statement and each row as well. The background thread
// clears it before it starts a task, so a cancel never reaches the task after the one it was meant for.

#pragma once

namespace Threading {

void RequestCancel();
void ClearCancelRequest();
[[nodiscard]] bool IsCancelRequested();

} // namespace Threading
