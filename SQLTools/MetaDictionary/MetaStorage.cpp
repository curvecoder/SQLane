/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2015,2017 Aleksey Kochetov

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

// 08.10.2006 B#XXXXXXX - (ak) handling NULLs for PCTUSED, FREELISTS, and FREELIST GROUPS storage parameters
// 2011.11.06 bug fix, Zero for INITIAL, MINEXTENTS, MAXEXTENTS in 11g database

#include "MetaDictionary/MetaStorage.h"

#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaGrant.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/TextOutput.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace OraMetaDict {

namespace {

// MAXEXTENTS UNLIMITED, as the dictionary views of Oracle report it.
constexpr int unlimitedExtents = 2147483645;

template <class T>
bool IsPrintable(const Variable<T>& value, const Variable<T>& defValue, const WriteSettings& settings)
{
    return value.IsPrintable(settings.IsStorageAlways(), &defValue);
}

// The value right-aligned in a field of the width, as printf's "%<width>d" writes it.
template <std::size_t Width> std::string RightAligned(int value)
{
    std::string text = std::to_string(value);
    if (text.size() < Width) {
        text.insert(0, Width - text.size(), ' ');
    }
    return text;
}

void WriteBlockParameters(const TableStorage& storage, TextOutput& out, const TableStorage& defStorage,
                          const WriteSettings& settings)
{
    if (IsPrintable(storage.m_nPctFree, defStorage.m_nPctFree, settings)) {
        out.PutLine("PCTFREE  " + RightAligned<3>(storage.m_nPctFree.GetValue()));
    }
    if (IsPrintable(storage.m_nPctUsed, defStorage.m_nPctUsed, settings)) {
        out.PutLine("PCTUSED  " + RightAligned<3>(storage.m_nPctUsed.GetValue()));
    }
    if (IsPrintable(storage.m_nIniTrans, defStorage.m_nIniTrans, settings)) {
        out.PutLine("INITRANS " + RightAligned<3>(storage.m_nIniTrans.GetValue()));
    }
    if (IsPrintable(storage.m_nMaxTrans, defStorage.m_nMaxTrans, settings)) {
        out.PutLine("MAXTRANS " + RightAligned<3>(storage.m_nMaxTrans.GetValue()));
    }
}

// The STORAGE (...) clause, written only if one of its parameters is: it is built apart to know that.
void WriteStorageClause(const TableStorage& storage, TextOutput& out, const TableStorage& defStorage,
                        const WriteSettings& settings)
{
    constexpr int clauseIndent = 2;
    TextOutputInMEM clause(true, 2 * 1024);
    clause.SetLike(out);
    clause.MoveIndent(clauseIndent);

    storage.Storage::WriteStorage(clause, defStorage, settings);
    if (IsPrintable(storage.m_nFreeLists, defStorage.m_nFreeLists, settings)) {
        clause.PutLine("FREELISTS   " + RightAligned<3>(storage.m_nFreeLists.GetValue()));
    }
    if (IsPrintable(storage.m_nFreeListGroups, defStorage.m_nFreeListGroups, settings)) {
        clause.PutLine("FREELIST GROUPS " + std::to_string(storage.m_nFreeListGroups.GetValue()));
    }
    if (IsPrintable(storage.m_strBufferPool, defStorage.m_strBufferPool, settings)) {
        clause.PutLine("BUFFER_POOL   " + storage.m_strBufferPool.GetValue());
    }

    if (clause.GetLength() > 0) {
        out.PutLine("STORAGE (");
        out.Put(clause.GetData(), clause.GetLength());
        out.PutLine(")");
    }
}

void WriteCompression(const TableStorage& storage, TextOutput& out, const TableStorage& defStorage,
                      const WriteSettings& settings)
{
    if (!IsPrintable(storage.m_bCompression, defStorage.m_bCompression, settings) &&
        !IsPrintable(storage.m_strCompressFor, defStorage.m_strCompressFor, settings)) {
        return;
    }
    out.PutIndent();
    out.Put(storage.m_bCompression.GetValue() ? "COMPRESS" : "NOCOMPRESS");
    if (!storage.m_strCompressFor.IsNull()) {
        out.Put(" ");
        out.Put(storage.m_strCompressFor.GetValue());
    }
    out.NewLine();
}

// The storage of the tablespace, or nullptr when it was not loaded (only the defaults of Oracle then apply).
const Storage* LoadedTablespace(const Dictionary& dictionary, std::string_view tablespace)
{
    try {
        return &dictionary.LookupTablespace(tablespace);
    } catch (const XNotFound&) {
        // A tablespace that was not loaded is an expected case, answered by nullptr.
        return nullptr;
    }
}

// The default tablespace of the owner, or nothing when the owner was not loaded.
std::optional<std::string> DefaultTablespaceOf(const Dictionary& dictionary, std::string_view owner)
{
    try {
        return dictionary.LookupUser(owner).m_strDefTablespace;
    } catch (const XNotFound&) {
        // An owner that was not loaded is an expected case, answered by nothing.
        return std::nullopt;
    }
}

} // namespace

void DbObject::WriteGrants(TextOutput& out, const WriteSettings& settings) const
{
    const Grantor* grantor = nullptr;
    try {
        grantor = &GetDictionary().LookupGrantor(Owner());
    } catch (const XNotFound&) {
        // No grants were loaded for this owner: no GRANT is written.
        return;
    }
    grantor->WriteObjectGrants(Name(), out, settings);
}

void Storage::WriteTablespace(TextOutput& out) const
{
    if (m_strTablespaceName.IsNull()) {
        return;
    }
    out.PutIndent();
    out.Put("TABLESPACE ");
    out.SafeWriteDBName(m_strTablespaceName.GetValue());
    out.NewLine();
}

void Storage::WriteStorage(TextOutput& out, const Storage& defStorage, const WriteSettings& settings) const
{
    if (!settings.IsStorageEnabled()) {
        return;
    }
    constexpr int kilobyte = 1024;
    if (IsPrintable(m_nInitialExtent, defStorage.m_nInitialExtent, settings)) {
        out.PutLine("INITIAL " + RightAligned<7>(m_nInitialExtent.GetValue() / kilobyte) + " K");
    }
    if (IsPrintable(m_nNextExtent, defStorage.m_nNextExtent, settings)) {
        out.PutLine("NEXT    " + RightAligned<7>(m_nNextExtent.GetValue() / kilobyte) + " K");
    }
    if (IsPrintable(m_nMinExtents, defStorage.m_nMinExtents, settings)) {
        out.PutLine("MINEXTENTS  " + RightAligned<3>(m_nMinExtents.GetValue()));
    }
    if (IsPrintable(m_nMaxExtents, defStorage.m_nMaxExtents, settings)) {
        out.PutLine(m_nMaxExtents.GetValue() < unlimitedExtents
                        ? "MAXEXTENTS  " + RightAligned<3>(m_nMaxExtents.GetValue())
                        : std::string("MAXEXTENTS    UNLIMITED"));
    }
    if (IsPrintable(m_nPctIncrease, defStorage.m_nPctIncrease, settings)) {
        out.PutLine("PCTINCREASE " + RightAligned<3>(m_nPctIncrease.GetValue()));
    }
}

void Storage::CopyNotNulls(const Storage& other)
{
    m_strTablespaceName.SetIfNotNull(other.m_strTablespaceName);
    m_nInitialExtent.SetIfNotNull(other.m_nInitialExtent);
    m_nNextExtent.SetIfNotNull(other.m_nNextExtent);
    m_nMinExtents.SetIfNotNull(other.m_nMinExtents);
    m_nMaxExtents.SetIfNotNull(other.m_nMaxExtents);
    m_nPctIncrease.SetIfNotNull(other.m_nPctIncrease);
    m_bLogging.SetIfNotNull(other.m_bLogging);
    m_bCompression.SetIfNotNull(other.m_bCompression);
    m_strCompressFor.SetIfNotNull(other.m_strCompressFor);
}

void TableStorage::WriteParallel(TextOutput& out, const TableStorage& defStorage,
                                 const WriteSettings& settings) const
{
    const bool degree = IsPrintable(m_nDegree, defStorage.m_nDegree, settings);
    const bool instances = IsPrintable(m_nInstances, defStorage.m_nInstances, settings);
    if (!degree && !instances) {
        return;
    }
    out.PutIndent();
    out.Put("PARALLEL (");
    if (degree) {
        out.Put("DEGREE " + std::to_string(m_nDegree.GetValue()));
    }
    if (degree && instances) {
        out.Put(" ");
    }
    if (instances) {
        out.Put("INSTANCES " + std::to_string(m_nInstances.GetValue()));
    }
    out.Put(")");
    out.NewLine();
}

void TableStorage::WriteStorage(TextOutput& out, const TableStorage& defStorage,
                                const WriteSettings& settings) const
{
    if (!settings.IsStorageEnabled()) {
        if (settings.m_AlwaysPutTablespace) {
            WriteTablespace(out);
        }
        return;
    }
    if (settings.m_AlwaysPutTablespace ||
        IsPrintable(m_strTablespaceName, defStorage.m_strTablespaceName, settings)) {
        WriteTablespace(out);
    }
    WriteBlockParameters(*this, out, defStorage, settings);
    WriteStorageClause(*this, out, defStorage, settings);
    if (IsPrintable(m_bLogging, defStorage.m_bLogging, settings)) {
        out.PutLine(m_bLogging.GetValue() ? "LOGGING" : "NOLOGGING");
    }
    WriteCompression(*this, out, defStorage, settings);
    WriteParallel(out, defStorage, settings);
}

void TableStorage::CopyNotNulls(const TableStorage& other)
{
    Storage::CopyNotNulls(other);

    m_nFreeLists.SetIfNotNull(other.m_nFreeLists);
    m_nFreeListGroups.SetIfNotNull(other.m_nFreeListGroups);
    m_nPctFree.SetIfNotNull(other.m_nPctFree);
    m_nPctUsed.SetIfNotNull(other.m_nPctUsed);
    m_nIniTrans.SetIfNotNull(other.m_nIniTrans);
    m_nMaxTrans.SetIfNotNull(other.m_nMaxTrans);
    m_nDegree.SetIfNotNull(other.m_nDegree);
    m_nInstances.SetIfNotNull(other.m_nInstances);
    m_strBufferPool.SetIfNotNull(other.m_strBufferPool);
}

TableStorage TableStorage::BuildDefault(const DbObject& object, const std::string& tablespace)
{
    constexpr int defaultPctFree = 10;
    constexpr int defaultPctUsed = 40;
    constexpr int defaultMaxTrans = 255;

    TableStorage storage;
    storage.m_nFreeLists.SetDefault(1);
    storage.m_nFreeListGroups.SetDefault(1);
    storage.m_nPctFree.SetDefault(defaultPctFree);
    storage.m_nPctUsed.SetDefault(defaultPctUsed);
    storage.m_nIniTrans.SetDefault(1);
    storage.m_nMaxTrans.SetDefault(defaultMaxTrans);
    storage.m_nDegree.SetDefault(1);
    storage.m_nInstances.SetDefault(1);
    storage.m_strBufferPool.SetDefault("DEFAULT");

    const Dictionary& dictionary = object.GetDictionary();
    if (const Storage* loaded = LoadedTablespace(dictionary, tablespace)) {
        static_cast<Storage&>(storage) = *loaded;
    }
    if (const auto ownerTablespace = DefaultTablespaceOf(dictionary, object.Owner())) {
        storage.m_strTablespaceName.Set(*ownerTablespace);
    }
    return storage;
}

bool isDefaultTablespace(const DbObject& object, const std::string& tablespace)
{
    // An owner that was not loaded has no known default tablespace: the tablespace is then written out.
    const auto ownerTablespace = DefaultTablespaceOf(object.GetDictionary(), object.Owner());
    return ownerTablespace.has_value() && *ownerTablespace == tablespace;
}

} // namespace OraMetaDict
