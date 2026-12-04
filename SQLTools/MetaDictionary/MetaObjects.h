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

// 04.08.2002 bug fix: debug privilege for 9i
// 17.09.2002 bug fix: cluster reengineering fails
// 06.04.2003 bug fix, some oracle 9i privilege are not supported
// 03.08.2003 improvement, domain index support
// 25.02.2007 improvement, partition support

#pragma once

// All the schema objects the meta-dictionary holds, for the loaders and the DDL writers that handle several
// kinds of them. A file that handles one kind includes its own header.
#include "MetaDictionary/MetaCluster.h"
#include "MetaDictionary/MetaColumn.h"
#include "MetaDictionary/MetaConstraint.h"
#include "MetaDictionary/MetaGrant.h"
#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaPlsCode.h"
#include "MetaDictionary/MetaSequence.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaSnapshotLog.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/MetaSynonym.h"
#include "MetaDictionary/MetaTable.h"
#include "MetaDictionary/MetaTrigger.h"
#include "MetaDictionary/MetaView.h"
