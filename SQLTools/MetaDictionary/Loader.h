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

#pragma once

#include "MetaDictionary/DictionarySession.h"
#include "MetaDictionary/MetaDictionary.h"

#include <string>
#include <string_view>

namespace OraMetaDict {

class WriteSettings;
template <class T> class Variable;

/// The objects LoadObjects loads with those of the type it was asked for.
struct RelatedObjects {
    /// A package or type is loaded with its body.
    bool specWithBody;
    /// A package or type body is loaded with its specification.
    bool bodyWithSpec;
};

/// Reads schema objects from the data dictionary views into a Dictionary. An object is loaded once: loading
/// it again throws XAlreadyExists. With useLike, the name is a LIKE pattern.
class Loader {
public:
    Loader(DictionarySession& session, Dictionary& dictionary)
        : m_session(&session), m_dictionary(&dictionary)
    {
    }

    /// Loads the users and the tablespaces, which the DDL of the other objects refers to, and finds the
    /// current schema. Throws std::runtime_error when the session is not open.
    void Init();

    void LoadClusters(const char* owner, const char* name, bool useLike);
    void LoadTables(const char* owner, const char* name, bool useLike);
    void LoadRefFkConstraints(const char* owner, const char* name, bool useLike);
    void LoadTriggers(const char* owner, const char* name, bool byTable, bool useLike);
    void LoadViews(const char* owner, const char* name, bool useLike, bool skipConstraints = false);
    void LoadSequences(const ObjectName& object, bool useLike);
    void LoadSynonyms(const ObjectName& object, bool useLike);
    void LoadFunctions(const char* owner, const char* name, bool useLike)
    {
        loadPlsCodes(owner, name, "FUNCTION", useLike);
    }
    void LoadProcedures(const char* owner, const char* name, bool useLike)
    {
        loadPlsCodes(owner, name, "PROCEDURE", useLike);
    }
    void LoadPackages(const char* owner, const char* name, bool useLike)
    {
        loadPlsCodes(owner, name, "PACKAGE", useLike);
    }
    void LoadPackageBodies(const char* owner, const char* name, bool useLike)
    {
        loadPlsCodes(owner, name, "PACKAGE BODY", useLike);
    }
    void LoadTypes(const char* owner, const char* name, bool useLike)
    {
        loadPlsCodes(owner, name, "TYPE", useLike);
    }
    void LoadTypeBodies(const char* owner, const char* name, bool useLike)
    {
        loadPlsCodes(owner, name, "TYPE BODY", useLike);
    }
    void LoadJavaSources(const char* owner, const char* name, bool useLike)
    {
        loadPlsCodes(owner, name, "JAVA SOURCE", useLike);
    }

    /// Loads the objects of the type (TABLE, PACKAGE BODY, GRANTEE...; any case), with their triggers and
    /// grants when the settings ask for them. An unknown type loads nothing.
    void LoadObjects(const ObjectName& object, std::string_view type, const WriteSettings& settings,
                     RelatedObjects related, bool useLike);

    /// The grants given on the objects of object.owner named object.name.
    void LoadGrantByGrantors(const ObjectName& object, bool useLike);
    /// The grants given on the objects of object.owner to the grantee object.name.
    void LoadGrantByGranteies(const ObjectName& object, bool useLike);

    void LoadDBLinks(const ObjectName& object, bool useLike);
    void LoadSnapshotLogs(const ObjectName& object, bool useLike);

    void LoadIndexes(const char* owner, const char* name, bool useLike);
    void LoadConstraints(const char* owner, const char* name, bool useLike);

    /// True when the text starts with Y or y after its leading blanks: the YES and Y flags of the dictionary.
    [[nodiscard]] static bool IsYes(std::string_view text);

    /// A number field is kept as is. A text field keeps its leading integer, as atoi read it: a text without
    /// one, or with 0, leaves the value null, as NULL does.
    static void Read(const DictionaryQuery& cur, int col, Variable<int>& value);
    static void Read(const DictionaryQuery& cur, int col, Variable<std::string>& value);
    static void ReadYes(const DictionaryQuery& cur, int col, Variable<bool>& value);
    /// True when the column holds trueValue.
    static void Read(const DictionaryQuery& cur, int col, Variable<bool>& value, std::string_view trueValue);

    [[nodiscard]] const std::string& GetCurrentSchema() const { return m_strCurSchema; }

private:
    void loadPlsCodes(const char* owner, const char* name, const char* type, bool useLike);
    void loadIndexes(const char* owner, const char* name, bool byTable, bool isCluster, bool useLike);
    void loadConstraints(const char* owner, const char* name, bool byTable, bool useLike);
    /// byTable: the sequences of the identity columns of the tables named object.name (12c and later).
    void loadSequences(const ObjectName& object, bool byTable, bool useLike);

    // Pointers: the rules of the project reject reference data members.
    DictionarySession* m_session;
    Dictionary* m_dictionary;
    std::string m_strCurSchema;
};

} // namespace OraMetaDict
