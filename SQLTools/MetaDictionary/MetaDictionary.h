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

/*
    04.10.2006 B#XXXXXXX - cannot get DDL for db link if its name is longer than 30 chars
*/

#pragma once

#include "MetaDictionary/MetaCluster.h"
#include "MetaDictionary/MetaConstraint.h"
#include "MetaDictionary/MetaGrant.h"
#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaPlsCode.h"
#include "MetaDictionary/MetaSequence.h"
#include "MetaDictionary/MetaSnapshotLog.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/MetaSynonym.h"
#include "MetaDictionary/MetaTable.h"
#include "MetaDictionary/MetaTrigger.h"
#include "MetaDictionary/MetaView.h"

#include <functional>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace OraMetaDict {

class XNotFound : public std::runtime_error {
public:
    explicit XNotFound(std::string_view key);
};

class XAlreadyExists : public std::runtime_error {
public:
    explicit XAlreadyExists(std::string_view key);
};

// The objects of one type, by key: "OWNER.NAME", or the name alone for users, tablespaces, grantors and
// grantees. std::less<> looks a key up without copying it into a std::string.
template <class T> using ObjectMap = std::map<std::string, std::unique_ptr<T>, std::less<>>;

using TableMapConstIter = ObjectMap<Table>::const_iterator;
using ClusterMapConstIter = ObjectMap<Cluster>::const_iterator;
using IndexMapConstIter = ObjectMap<Index>::const_iterator;
using ViewMapConstIter = ObjectMap<View>::const_iterator;
using ConstraintMapConstIter = ObjectMap<Constraint>::const_iterator;
using GrantorMapConstIter = ObjectMap<Grantor>::const_iterator;

// The key of an object owned by a schema: each part is cut to 128 characters, the longest Oracle name (a
// database link name can be that long).
std::string make_key(std::string_view owner, std::string_view name);

// An object named by its schema and its name, as the object lists of the application give it.
struct ObjectName {
    std::string_view owner;
    std::string_view name;
};

// The schema objects read from the database. An object never moves once created: the loaders and the DDL
// writers keep references to it.
class Dictionary {
public:
    Dictionary() = default;
    Dictionary(const Dictionary&) = delete;
    Dictionary& operator=(const Dictionary&) = delete;
    Dictionary(Dictionary&&) = delete;
    Dictionary& operator=(Dictionary&&) = delete;
    ~Dictionary() = default;

    // When true, creating an object whose key exists replaces it instead of throwing XAlreadyExists: the
    // object list of the database browser loads the users and tablespaces again for every object.
    [[nodiscard]] bool GetRewriteSharedDuplicate() const { return m_rewriteSharedDuplicate; }
    void SetRewriteSharedDuplicate(bool value) { m_rewriteSharedDuplicate = value; }

    User& CreateUser(std::string_view name) { return Create<User>(std::string(name)); }
    Tablespace& CreateTablespace(std::string_view name) { return Create<Tablespace>(std::string(name)); }
    Cluster& CreateCluster(std::string_view owner, std::string_view name)
    {
        return Create<Cluster>(make_key(owner, name));
    }
    Table& CreateTable(std::string_view owner, std::string_view name)
    {
        return Create<Table>(make_key(owner, name));
    }
    Index& CreateIndex(std::string_view owner, std::string_view name)
    {
        return Create<Index>(make_key(owner, name));
    }
    Constraint& CreateConstraint(std::string_view owner, std::string_view name)
    {
        return Create<Constraint>(make_key(owner, name));
    }
    Trigger& CreateTrigger(std::string_view owner, std::string_view name)
    {
        return Create<Trigger>(make_key(owner, name));
    }
    View& CreateView(std::string_view owner, std::string_view name)
    {
        return Create<View>(make_key(owner, name));
    }
    Sequence& CreateSequence(std::string_view owner, std::string_view name)
    {
        return Create<Sequence>(make_key(owner, name));
    }
    Function& CreateFunction(std::string_view owner, std::string_view name)
    {
        return Create<Function>(make_key(owner, name));
    }
    Procedure& CreateProcedure(std::string_view owner, std::string_view name)
    {
        return Create<Procedure>(make_key(owner, name));
    }
    Package& CreatePackage(std::string_view owner, std::string_view name)
    {
        return Create<Package>(make_key(owner, name));
    }
    PackageBody& CreatePackageBody(std::string_view owner, std::string_view name)
    {
        return Create<PackageBody>(make_key(owner, name));
    }
    Type& CreateType(std::string_view owner, std::string_view name)
    {
        return Create<Type>(make_key(owner, name));
    }
    TypeBody& CreateTypeBody(std::string_view owner, std::string_view name)
    {
        return Create<TypeBody>(make_key(owner, name));
    }
    JavaSource& CreateJavaSource(std::string_view owner, std::string_view name)
    {
        return Create<JavaSource>(make_key(owner, name));
    }
    Synonym& CreateSynonym(std::string_view owner, std::string_view name)
    {
        return Create<Synonym>(make_key(owner, name));
    }
    Grantor& CreateGrantor(std::string_view name) { return Create<Grantor>(std::string(name)); }
    Grantee& CreateGrantee(std::string_view name) { return Create<Grantee>(std::string(name)); }
    DBLink& CreateDBLink(std::string_view owner, std::string_view name)
    {
        return Create<DBLink>(make_key(owner, name));
    }
    SnapshotLog& CreateSnapshotLog(std::string_view owner, std::string_view name)
    {
        return Create<SnapshotLog>(make_key(owner, name));
    }

    // The object of an Oracle type ("TABLE", "PACKAGE BODY", "JAVA SOURCE"...), whatever its case. The owner
    // is ignored for users, tablespaces, grantors and grantees. Throws std::runtime_error for an unknown
    // type.
    DbObject& LookupObject(const ObjectName& object, std::string_view type);

    User& LookupUser(std::string_view name) { return Find<User>(name); }
    [[nodiscard]] const User& LookupUser(std::string_view name) const { return Find<User>(name); }
    Tablespace& LookupTablespace(std::string_view name) { return Find<Tablespace>(name); }
    [[nodiscard]] const Tablespace& LookupTablespace(std::string_view name) const
    {
        return Find<Tablespace>(name);
    }
    Cluster& LookupCluster(std::string_view owner, std::string_view name)
    {
        return Find<Cluster>(make_key(owner, name));
    }
    Table& LookupTable(std::string_view owner, std::string_view name)
    {
        return Find<Table>(make_key(owner, name));
    }
    // The index, constraint and trigger lists of a table hold whole keys.
    Index& LookupIndex(std::string_view key) { return Find<Index>(key); }
    Index& LookupIndex(std::string_view owner, std::string_view name)
    {
        return Find<Index>(make_key(owner, name));
    }
    Constraint& LookupConstraint(std::string_view key) { return Find<Constraint>(key); }
    Constraint& LookupConstraint(std::string_view owner, std::string_view name)
    {
        return Find<Constraint>(make_key(owner, name));
    }
    Trigger& LookupTrigger(std::string_view key) { return Find<Trigger>(key); }
    Trigger& LookupTrigger(std::string_view owner, std::string_view name)
    {
        return Find<Trigger>(make_key(owner, name));
    }
    View& LookupView(std::string_view owner, std::string_view name)
    {
        return Find<View>(make_key(owner, name));
    }
    Sequence& LookupSequence(std::string_view owner, std::string_view name)
    {
        return Find<Sequence>(make_key(owner, name));
    }
    Function& LookupFunction(std::string_view owner, std::string_view name)
    {
        return Find<Function>(make_key(owner, name));
    }
    Procedure& LookupProcedure(std::string_view owner, std::string_view name)
    {
        return Find<Procedure>(make_key(owner, name));
    }
    Package& LookupPackage(std::string_view owner, std::string_view name)
    {
        return Find<Package>(make_key(owner, name));
    }
    PackageBody& LookupPackageBody(std::string_view owner, std::string_view name)
    {
        return Find<PackageBody>(make_key(owner, name));
    }
    Type& LookupType(std::string_view owner, std::string_view name)
    {
        return Find<Type>(make_key(owner, name));
    }
    TypeBody& LookupTypeBody(std::string_view owner, std::string_view name)
    {
        return Find<TypeBody>(make_key(owner, name));
    }
    JavaSource& LookupJavaSource(std::string_view owner, std::string_view name)
    {
        return Find<JavaSource>(make_key(owner, name));
    }
    Synonym& LookupSynonym(std::string_view owner, std::string_view name)
    {
        return Find<Synonym>(make_key(owner, name));
    }
    Grantor& LookupGrantor(std::string_view name) { return Find<Grantor>(name); }
    Grantee& LookupGrantee(std::string_view name) { return Find<Grantee>(name); }
    DBLink& LookupDBLink(std::string_view owner, std::string_view name)
    {
        return Find<DBLink>(make_key(owner, name));
    }
    SnapshotLog& LookupSnapshotLog(std::string_view owner, std::string_view name)
    {
        return Find<SnapshotLog>(make_key(owner, name));
    }

    // Calls pfnDo on every object of the type, in key order, with param as its second argument.
    using ObjectCallback = void (*)(DbObject&, void*);
    void EnumTables(ObjectCallback pfnDo, void* param) { Enum<Table>(pfnDo, param); }
    void EnumTriggers(ObjectCallback pfnDo, void* param) { Enum<Trigger>(pfnDo, param); }
    void EnumViews(ObjectCallback pfnDo, void* param) { Enum<View>(pfnDo, param); }
    void EnumSequences(ObjectCallback pfnDo, void* param) { Enum<Sequence>(pfnDo, param); }
    void EnumFunctions(ObjectCallback pfnDo, void* param) { Enum<Function>(pfnDo, param); }
    void EnumProcedures(ObjectCallback pfnDo, void* param) { Enum<Procedure>(pfnDo, param); }
    void EnumPackages(ObjectCallback pfnDo, void* param) { Enum<Package>(pfnDo, param); }
    void EnumPackageBodies(ObjectCallback pfnDo, void* param) { Enum<PackageBody>(pfnDo, param); }
    void EnumTypes(ObjectCallback pfnDo, void* param) { Enum<Type>(pfnDo, param); }
    void EnumTypeBodies(ObjectCallback pfnDo, void* param) { Enum<TypeBody>(pfnDo, param); }
    void EnumSynonyms(ObjectCallback pfnDo, void* param) { Enum<Synonym>(pfnDo, param); }
    void EnumGrantors(ObjectCallback pfnDo, void* param) { Enum<Grantor>(pfnDo, param); }

    // [begin, end) of the objects of the type, in key order.
    void InitIterators(TableMapConstIter& begin, TableMapConstIter& end) const { Span<Table>(begin, end); }
    void InitIterators(ClusterMapConstIter& begin, ClusterMapConstIter& end) const
    {
        Span<Cluster>(begin, end);
    }
    void InitIterators(IndexMapConstIter& begin, IndexMapConstIter& end) const { Span<Index>(begin, end); }
    void InitIterators(ViewMapConstIter& begin, ViewMapConstIter& end) const { Span<View>(begin, end); }
    void InitIterators(ConstraintMapConstIter& begin, ConstraintMapConstIter& end) const
    {
        Span<Constraint>(begin, end);
    }
    void InitIterators(GrantorMapConstIter& begin, GrantorMapConstIter& end) const
    {
        Span<Grantor>(begin, end);
    }

private:
    template <class T> ObjectMap<T>& Objects() { return std::get<ObjectMap<T>>(m_objects); }
    template <class T> [[nodiscard]] const ObjectMap<T>& Objects() const
    {
        return std::get<ObjectMap<T>>(m_objects);
    }

    template <class T> T& Create(std::string key)
    {
        ObjectMap<T>& objects = Objects<T>();
        const auto found = objects.find(key);
        if (found == objects.end()) {
            return *objects.emplace(std::move(key), std::make_unique<T>(*this)).first->second;
        }
        if (!m_rewriteSharedDuplicate) {
            throw XAlreadyExists(key);
        }
        found->second = std::make_unique<T>(*this);
        return *found->second;
    }

    // One lookup for both overloads of LookupUser and LookupTablespace: the maps hold pointers, so a const
    // dictionary still reaches its objects, and the const overloads give them back as const.
    template <class T> [[nodiscard]] T& Find(std::string_view key) const
    {
        const ObjectMap<T>& objects = Objects<T>();
        const auto found = objects.find(key);
        if (found == objects.end()) {
            throw XNotFound(key);
        }
        return *found->second;
    }

    template <class T> void Enum(ObjectCallback pfnDo, void* param)
    {
        for (const auto& entry : Objects<T>()) {
            pfnDo(*entry.second, param);
        }
    }

    template <class T>
    void Span(typename ObjectMap<T>::const_iterator& begin, typename ObjectMap<T>::const_iterator& end) const
    {
        begin = Objects<T>().begin();
        end = Objects<T>().end();
    }

    bool m_rewriteSharedDuplicate{false};
    std::tuple<ObjectMap<User>, ObjectMap<Tablespace>, ObjectMap<Cluster>, ObjectMap<Table>, ObjectMap<Index>,
               ObjectMap<Constraint>, ObjectMap<Trigger>, ObjectMap<View>, ObjectMap<Sequence>,
               ObjectMap<Function>, ObjectMap<Procedure>, ObjectMap<Package>, ObjectMap<PackageBody>,
               ObjectMap<Type>, ObjectMap<TypeBody>, ObjectMap<JavaSource>, ObjectMap<Synonym>,
               ObjectMap<Grantor>, ObjectMap<Grantee>, ObjectMap<DBLink>, ObjectMap<SnapshotLog>>
        m_objects;
};

} // namespace OraMetaDict
