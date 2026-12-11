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

// What Oracle recorded about an object the Schema Browser compiled, added on 2026-12-11: ALTER ... COMPILE
// succeeds even when the object stays invalid (ORA-24344, success with compilation error), so its reasons are
// read from ALL_ERRORS afterwards.

#pragma once

#include "MetaDictionary/DictionarySession.h"

#include <string>
#include <vector>

namespace SchemaTools {

// An object as ALL_OBJECTS names it: VIEW, PACKAGE, PACKAGE BODY, SYNONYM...
struct CompiledObject {
    std::string owner;
    std::string type;
    std::string name;
};

// One error of ALL_ERRORS. Oracle gives line 0 to the errors of a view, which have no place in its text.
struct CompilationError {
    std::string type;
    int line = 0;
    int position = 0;
    std::string text;
};

struct CompilationOutcome {
    CompiledObject object;
    bool valid = false;
    std::vector<CompilationError> errors;
};

// The status and the errors of the object, and of its body for a package or a type, which ALTER PACKAGE
// COMPILE compiles too; an empty owner is the current schema. An object that no longer exists is invalid,
// without error. A server error propagates.
[[nodiscard]] CompilationOutcome ReadCompilationOutcome(OraMetaDict::DictionarySession& session,
                                                        const CompiledObject& object);

// "line 4, column 31", or an empty text for an error without a place.
[[nodiscard]] std::string ErrorPlace(const CompilationError& error);

// One sentence on the objects still invalid among those compiled.
[[nodiscard]] std::string SummarizeOutcomes(const std::vector<CompilationOutcome>& outcomes);

} // namespace SchemaTools
