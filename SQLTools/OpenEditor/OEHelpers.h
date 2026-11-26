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

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000

#ifndef __OEHelpers_h__
#define __OEHelpers_h__

#include <string>
#include <vector>
#include <map>
#include <memory>
#include <algorithm>
#include <climits>
#include <cwctype>
#include <COMMON/QuickArray.h>
#include <COMMON/OEString.h>
#include <COMMON/Fastmap.h>
#include <COMMON/NVector.h>
#include "OpenEditor/DelimitersMap.h"
#include "OpenEditor/LineTokenizer.h"
#include "OpenEditor/MultilineQuotesScanner.h"
#include "OpenEditor/Searcher.h"
#include "OpenEditor/LineId.h"
#include "OpenEditor/SequenceId.h"
#include "OpenEditor/RandomBookmark.h"
#include "OpenEditor/LineStatusMap.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"
#include "OpenEditor/OutlineProducts.h"
#include "OpenEditor/EditContextBase.h"
#include "OpenEditor/BlockMode.h"
#include "OpenEditor/IndentType.h"
#include "OpenEditor/StorageString.h"


namespace OpenEditor
{
    using std::string;
    using std::vector;
    using std::pair;
    using std::map;
    using std::shared_ptr;
    using Common::FastmapW;
    using Common::OEString;

    class Storage;

}

#endif//__OEHelpers_h__
