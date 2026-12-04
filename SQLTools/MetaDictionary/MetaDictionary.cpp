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

#include "MetaDictionary/MetaDictionary.h"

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

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>

namespace OraMetaDict {

namespace {

constexpr std::size_t MaxNameLength = 128;

std::string QuotedMessage(std::string_view key, std::string_view end)
{
    std::string message = "Object \"";
    message += key;
    message += "\" ";
    message += end;
    return message;
}

bool EqualsIgnoringCase(std::string_view left, std::string_view right)
{
    return std::equal(left.begin(), left.end(), right.begin(), right.end(),
                      [](char leftChar, char rightChar) {
                          return std::toupper(static_cast<unsigned char>(leftChar)) ==
                                 std::toupper(static_cast<unsigned char>(rightChar));
                      });
}

using ObjectLookup = DbObject& (*)(Dictionary&, const ObjectName&);

template <class T, T& (Dictionary::*lookup)(std::string_view, std::string_view)>
DbObject& LookupOwned(Dictionary& dictionary, const ObjectName& object)
{
    return (dictionary.*lookup)(object.owner, object.name);
}

// Users, tablespaces, grantors and grantees belong to no schema: the owner is not part of their key.
template <class T, T& (Dictionary::*lookup)(std::string_view)>
DbObject& LookupShared(Dictionary& dictionary, const ObjectName& object)
{
    return (dictionary.*lookup)(object.name);
}

struct TypeLookup {
    std::string_view type;
    ObjectLookup lookup;
};

constexpr std::array<TypeLookup, 21> TypeLookups{{
    {"TABLE", &LookupOwned<Table, &Dictionary::LookupTable>},
    {"VIEW", &LookupOwned<View, &Dictionary::LookupView>},
    {"TRIGGER", &LookupOwned<Trigger, &Dictionary::LookupTrigger>},
    {"PACKAGE", &LookupOwned<Package, &Dictionary::LookupPackage>},
    {"PACKAGE BODY", &LookupOwned<PackageBody, &Dictionary::LookupPackageBody>},
    {"FUNCTION", &LookupOwned<Function, &Dictionary::LookupFunction>},
    {"PROCEDURE", &LookupOwned<Procedure, &Dictionary::LookupProcedure>},
    {"SEQUENCE", &LookupOwned<Sequence, &Dictionary::LookupSequence>},
    {"SYNONYM", &LookupOwned<Synonym, &Dictionary::LookupSynonym>},
    {"GRANTOR", &LookupShared<Grantor, &Dictionary::LookupGrantor>},
    {"GRANTEE", &LookupShared<Grantee, &Dictionary::LookupGrantee>},
    {"CLUSTER", &LookupOwned<Cluster, &Dictionary::LookupCluster>},
    {"TABLESPACE", &LookupShared<Tablespace, &Dictionary::LookupTablespace>},
    {"USER", &LookupShared<User, &Dictionary::LookupUser>},
    {"SNAPSHOT LOG", &LookupOwned<SnapshotLog, &Dictionary::LookupSnapshotLog>},
    {"DATABASE LINK", &LookupOwned<DBLink, &Dictionary::LookupDBLink>},
    {"TYPE", &LookupOwned<Type, &Dictionary::LookupType>},
    {"TYPE BODY", &LookupOwned<TypeBody, &Dictionary::LookupTypeBody>},
    {"JAVA SOURCE", &LookupOwned<JavaSource, &Dictionary::LookupJavaSource>},
    {"INDEX", &LookupOwned<Index, &Dictionary::LookupIndex>},
    {"CONSTRAINT", &LookupOwned<Constraint, &Dictionary::LookupConstraint>},
}};

} // namespace

XNotFound::XNotFound(std::string_view key)
    : std::runtime_error(QuotedMessage(key, "is not found in the dictionary."))
{
}

XAlreadyExists::XAlreadyExists(std::string_view key)
    : std::runtime_error(QuotedMessage(key, "already exists in the dictionary."))
{
}

std::string make_key(std::string_view owner, std::string_view name)
{
    std::string key(owner.substr(0, MaxNameLength));
    key += '.';
    key += name.substr(0, MaxNameLength);
    return key;
}

DbObject& Dictionary::LookupObject(const ObjectName& object, std::string_view type)
{
    // An index, not an iterator: std::array's iterator is a pointer under GCC, where clang-tidy wants
    // auto*, and a class under MSVC, where auto* does not compile.
    const auto index = static_cast<std::size_t>(
        std::distance(TypeLookups.cbegin(), std::find_if(TypeLookups.cbegin(), TypeLookups.cend(),
                                                         [type](const TypeLookup& candidate) {
                                                             return EqualsIgnoringCase(candidate.type, type);
                                                         })));
    if (index == TypeLookups.size()) {
        throw std::runtime_error("Invalid object type");
    }
    return TypeLookups.at(index).lookup(*this, object);
}

} // namespace OraMetaDict
