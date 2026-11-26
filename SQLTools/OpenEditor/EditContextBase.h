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

namespace OpenEditor {

// What the storage tells every view attached to it: which lines changed, how many lines appeared or went, and
// that the settings changed. The storage keeps plain pointers and never owns a context, hence the protected
// destructor: nothing deletes a context through this interface.
class EditContextBase {
public:
    virtual void OnChangedLines(int startLine, int endLine) = 0;
    // A negative quantity is a number of lines removed from `line`.
    virtual void OnChangedLinesQuantity(int line, int quantity) = 0;
    virtual void OnChangedLinesStatus(int startLine, int endLine) = 0;
    virtual void OnSettingsChanged() = 0;

protected:
    EditContextBase() = default;
    ~EditContextBase() = default;
    EditContextBase(const EditContextBase&) = default;
    EditContextBase& operator=(const EditContextBase&) = default;
    EditContextBase(EditContextBase&&) = default;
    EditContextBase& operator=(EditContextBase&&) = default;
};

} // namespace OpenEditor
