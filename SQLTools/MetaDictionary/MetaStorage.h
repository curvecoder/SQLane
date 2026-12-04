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

// 25.02.2007 improvement, partition support

#pragma once

#include "MetaDictionary/MetaSettings.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace OraMetaDict {

class Dictionary;
class TextOutput;

/// The base of the schema objects of the dictionary: an owner, a name, and the dictionary the object belongs
/// to, where its DDL writer looks up the related objects (grants, users, tablespaces, indexes...). An object
/// is neither copied nor moved: the dictionary and the other objects keep references to it.
class DbObject {
public:
    explicit DbObject(Dictionary& dictionary) : m_dictionary(&dictionary) {}
    DbObject(const DbObject&) = delete;
    DbObject& operator=(const DbObject&) = delete;
    DbObject(DbObject&&) = delete;
    DbObject& operator=(DbObject&&) = delete;
    virtual ~DbObject() = default;

    [[nodiscard]] Dictionary& GetDictionary() const { return *m_dictionary; }
    [[nodiscard]] const char* GetOwner() const { return m_owner.c_str(); }
    [[nodiscard]] const char* GetName() const { return m_name.c_str(); }
    [[nodiscard]] const std::string& Owner() const { return m_owner; }
    [[nodiscard]] const std::string& Name() const { return m_name; }
    void SetOwner(std::string owner) { m_owner = std::move(owner); }
    void SetName(std::string name) { m_name = std::move(name); }

    [[nodiscard]] virtual bool IsCode() const { return false; }
    [[nodiscard]] virtual bool IsLight() const { return false; }
    [[nodiscard]] virtual bool IsGrantable() const { return false; }
    [[nodiscard]] virtual bool IsGenerated() const { return false; }

    [[nodiscard]] virtual const char* GetDefExt() const { return "sql"; }
    [[nodiscard]] virtual const char* GetTypeStr() const = 0;

    /// Returns the number of lines written before the code, for functions, procedures, packages and views.
    virtual int Write(TextOutput& out, const WriteSettings& settings) const = 0;
    /// Writes the grants the owner gave on this object, if the grants of the owner were loaded.
    virtual void WriteGrants(TextOutput& out, const WriteSettings& settings) const;

private:
    Dictionary* m_dictionary;
    std::string m_owner;
    std::string m_name;
};

/// A database user: only its default tablespace is kept, to leave it out of the DDL of its objects.
class User : public DbObject {
public:
    explicit User(Dictionary& dictionary) : DbObject(dictionary) {}

    [[nodiscard]] const char* GetTypeStr() const override { return "USER"; }
    int Write(TextOutput& /*out*/, const WriteSettings& /*settings*/) const override { return 0; }

    std::string m_strDefTablespace;
};

/// A storage parameter: null when the database did not give it, and marked default when it holds the value
/// the database would take without it.
template <class T> class Variable {
public:
    void Set(const T& value)
    {
        m_value = value;
        m_hasValue = true;
        m_isDefault = false;
    }

    void SetDefault(const T& value)
    {
        m_value = value;
        m_hasValue = true;
        m_isDefault = true;
    }

    void SetIfNotNull(const Variable<T>& other)
    {
        if (!other.IsNull()) {
            *this = other;
        }
    }

    void SetNull()
    {
        m_hasValue = false;
        m_isDefault = false;
    }

    /// Marks the parameter as default, which makes a null one hold the default value of T.
    void SetDefault() { m_isDefault = true; }

    [[nodiscard]] bool IsNull() const { return !m_hasValue && !m_isDefault; }
    [[nodiscard]] bool IsDefault() const { return m_isDefault; }

    /// Whether the parameter goes in the DDL: never when null, always when forced, otherwise only when it
    /// differs from the other (the default storage of the object).
    [[nodiscard]] bool IsPrintable(bool force, const Variable<T>* other) const
    {
        if (IsNull()) {
            return false;
        }
        if (force) {
            return true;
        }
        return other == nullptr || other->IsNull() || m_value != other->m_value;
    }

    [[nodiscard]] const T& GetValue() const { return m_value; }

    bool operator!=(const Variable& other) const
    {
        return IsNull() != other.IsNull() || GetValue() != other.GetValue();
    }

private:
    T m_value{};
    bool m_hasValue{false};
    bool m_isDefault{false};
};

/// Storage parameters of tablespaces, tables, indexes and clusters.
class Storage {
public:
    void WriteTablespace(TextOutput& out) const;
    /// Writes the extent parameters that differ from the default storage.
    void WriteStorage(TextOutput& out, const Storage& defStorage, const WriteSettings& settings) const;
    void CopyNotNulls(const Storage& other);

    Variable<std::string> m_strTablespaceName;
    Variable<int> m_nInitialExtent;
    Variable<int> m_nNextExtent;
    Variable<int> m_nMinExtents;
    Variable<int> m_nMaxExtents;
    Variable<int> m_nPctIncrease;
    Variable<bool> m_bLogging;
    Variable<bool> m_bCompression;
    Variable<std::string> m_strCompressFor;
};

/// A tablespace: its storage is the default storage of the tables and indexes created in it.
class Tablespace : public DbObject, public Storage {
public:
    explicit Tablespace(Dictionary& dictionary) : DbObject(dictionary) {}

    [[nodiscard]] const char* GetTypeStr() const override { return "TABLESPACE"; }
    int Write(TextOutput& /*out*/, const WriteSettings& /*settings*/) const override { return 0; }
};

/// Additional storage parameters of tables and indexes.
class TableStorage : public Storage {
public:
    void WriteParallel(TextOutput& out, const TableStorage& defStorage, const WriteSettings& settings) const;
    /// Writes the tablespace, block and extent parameters, logging, compression and parallelism that differ
    /// from the default storage.
    void WriteStorage(TextOutput& out, const TableStorage& defStorage, const WriteSettings& settings) const;
    void CopyNotNulls(const TableStorage& other);

    /// The storage an object of the owner gets in the tablespace without a storage clause: the defaults of
    /// Oracle, the storage of the tablespace and the default tablespace of the owner, as far as the
    /// dictionary holds them.
    static TableStorage BuildDefault(const DbObject& object, const std::string& tablespace);

    Variable<int> m_nFreeLists;
    Variable<int> m_nFreeListGroups;
    Variable<int> m_nPctFree;
    Variable<int> m_nPctUsed;
    Variable<int> m_nIniTrans;
    Variable<int> m_nMaxTrans;
    Variable<int> m_nDegree;
    Variable<int> m_nInstances;
    Variable<std::string> m_strBufferPool;
};

class IndexStorage : public TableStorage {
public:
    int m_nCompressionPrefixLength{-1};
};

/// A partition or a subpartition of a table.
class Partition : public TableStorage {
public:
    using PartitionPtr = std::shared_ptr<Partition>;
    using PartitionContainer = std::vector<PartitionPtr>;

    Partition() = default;
    Partition(const Partition&) = delete;
    Partition& operator=(const Partition&) = delete;
    Partition(Partition&&) = delete;
    Partition& operator=(Partition&&) = delete;
    ~Partition() = default;

    PartitionContainer m_subpartitions;
    std::string m_strName;
    std::string m_strHighValue;
};

/// Whether the tablespace is the default tablespace of the owner of the object. False when the owner is not
/// among the loaded users: the tablespace is then written out.
[[nodiscard]] bool isDefaultTablespace(const DbObject& object, const std::string& tablespace);

} // namespace OraMetaDict
