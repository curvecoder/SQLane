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

// Split from Common/AppUtilities.h on 2026-11-27 (one header per responsibility).

#pragma once
#ifndef __ResourceText_h__
#define __ResourceText_h__

#include <string>

namespace Common
{
    bool AppLoadTextFromResources (LPCTSTR name, LPCTSTR type, std::string& text);
}//namespace Common

#endif//__ResourceText_h__
