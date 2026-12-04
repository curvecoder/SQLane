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

#ifndef __METAOBJECTS_H__
#define __METAOBJECTS_H__
#pragma once

//
// Purpose: Class library for storing oracle db objects in meta-dictionary
// Note: Copy-constraction & assign-operation is not supported for all classes
//

// 04.08.2002 bug fix: debug privilege for 9i
// 17.09.2002 bug fix: cluster reengineering fails
// 06.04.2003 bug fix, some oracle 9i privilege are not supported
// 03.08.2003 improvement, domain index support
// 25.02.2007 improvement, partition support

#include <string>
#include <vector>
#include <list>
#include <map>
#include <memory>
#include <set>
#include "MetaDictionary/MetaColumn.h"
#include "MetaDictionary/MetaConstraint.h"
#include "MetaDictionary/MetaGrant.h"
#include "MetaDictionary/MetaIndex.h"
#include "MetaDictionary/MetaSequence.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"
#include "MetaDictionary/MetaSynonym.h"

namespace OraMetaDict 
{
    class Dictionary;
    class TextOutput;

    using std::string;
    using std::set;
    using std::map;
    using std::list;
    using std::vector;
    using std::shared_ptr;

    /// TableBase is ancestor of TABLE, SNAPSHOT & SNAPSHOT LOG /////////////
    class TableBase : public DbObject, public TableStorage 
    {
    public:
        explicit TableBase (Dictionary& dictionary);

        void WriteIndexes (TextOutput& out, const WriteSettings&) const;
        void WriteConstraints (TextOutput& out, const WriteSettings&, char chType) const;
        void WriteTriggers (TextOutput& out, const WriteSettings&) const;

    public:
        string m_strClusterName,
               m_strComments;
        Variable<bool> m_bCache;

        set<string> m_setConstraints, 
                    m_setIndexes,
                    m_setTriggers;
        
        map<int,string> m_clusterColumns; // map table to cluster columns

    private:
        // copy-constraction & assign-operation is not supported
        TableBase (const TableBase&);
        void operator = (const TableBase&);
    };


    /// TABLE object ////////////////////////////////////////////////////////
    enum TableType              { ettNormal, ettTemporary, ettIOT, ettIOT_Overflow };
    enum TemporaryTableDuration { etttdUnknown, ettdTransaction, ettdSession };

    class Table : public TableBase
    {
    public:
        explicit Table (Dictionary& dictionary);

        void WriteDefinition (TextOutput& out, const WriteSettings&) const;
        void WriteComments (TextOutput& out, const WriteSettings&) const;
        void WritePrimaryKeyForIOT (TextOutput& out, const WriteSettings& settings) const;
        const Constraint* FindPrimaryKey () const;

        bool IsGrantable () const override { return true; }
        const char* GetTypeStr () const override { return "TABLE"; };
        bool IsGenerated () const override { return m_TableType == ettIOT_Overflow; }
        int Write (TextOutput& out, const WriteSettings&) const override;

    public:
        typedef shared_ptr<TabColumn> ColumnPtr;
        typedef map<int,ColumnPtr>  ColumnContainer;
        typedef vector<string>  PartKeyColumnContainer;
        typedef shared_ptr<Partition> PartitionPtr;
        typedef vector<PartitionPtr> PartitionContainer;

        void writeColumns (TextOutput&, const WriteSettings&) const;
        void writeTempClause (TextOutput&, const WriteSettings&) const;
        void writeIOTClause (TextOutput&, const WriteSettings&) const;
        void writeClusterClause (TextOutput&, const WriteSettings&) const;
        void writePartitions (TextOutput&, const WriteSettings&) const;
        void writeSubpartitions (TextOutput&, const WriteSettings&, const PartitionContainer&) const;

        TableType m_TableType;
        TemporaryTableDuration m_TemporaryTableDuration;

        ColumnContainer m_Columns;
        
        // should the following attributes be moved to TableBase?
        int m_IOTOverflow_includeColumn;
        
        PartitioningType         m_PartitioningType;
        PartKeyColumnContainer   m_PartKeyColumns;
        PartitionContainer       m_Partitions;
        PartitioningType         m_subpartitioningType;
        PartKeyColumnContainer   m_subpartKeyColumns;
        PartitionContainer       m_subpartTemplates;

        Variable<bool> m_bRowMovement;
        string m_interval; // for range partitioning
 
    private:
        // copy-constraction & assign-operation is not supported
        Table (const Table&);
        void operator = (const Table&);
    };


    /// TRIGGER object //////////////////////////////////////////////////////
    class Trigger : public DbObject 
    {
    public:
        explicit Trigger (Dictionary& dictionary) 
            : DbObject(dictionary) {};

        bool        IsCode ()     const override { return true; };
        const char* GetDefExt ()  const override { return "trg"; };
        const char* GetTypeStr () const override { return "TRIGGER"; };
        int Write (TextOutput& out, const WriteSettings&) const override;

    public:
        string m_strTableOwner,
               m_strTableName, 
               m_strDescription,
               m_strWhenClause,
               m_strRefNames,
               m_strTriggerBody,
               m_strStatus,
			   m_strActionType,
			   m_strBaseObjectType;

    private:
        // copy-constraction & assign-operation is not supported
        Trigger (const Trigger&);
        void operator = (const Trigger&);
    };


    /// VIEW object /////////////////////////////////////////////////////////
    class View : public DbObject 
    {
    public:
        explicit View (Dictionary& dictionary) 
        : DbObject(dictionary) {};

        void WriteConstraints (TextOutput& out, const WriteSettings&, char chType) const;
        void WriteTriggers (TextOutput& out, const WriteSettings&) const;
        void WriteComments (TextOutput& out, const WriteSettings&) const;

        bool IsCode () const override { return true; };
        bool IsGrantable () const override { return true; }
        const char* GetTypeStr () const override { return "VIEW"; };
        int Write (TextOutput& out, const WriteSettings&) const override;

    public:
        string m_strText,
               m_strComments;

        map<int,string>  m_Columns;
        set<string>      m_setTriggers;
        map<int, string> m_mapColComments;

        string      m_strViewConstraint;
        set<string> m_setConstraints;

    private:
        // copy-constraction & assign-operation is not supported
        View (const View&);
        void operator = (const View&);
    };


    /// Abstract base class for procedural db object classes ////////////////
    class PlsCode : public DbObject 
    {
    public:
        explicit PlsCode (Dictionary& dictionary) 
            : DbObject(dictionary) {};

        bool IsGrantable () const override { return true; }
        bool IsCode () const override { return true; };
        int Write (TextOutput& out, const WriteSettings&) const override;

    public:
        string m_strType,
               m_strText;

    private:
        // copy-constraction & assign-operation is not supported
        PlsCode (const PlsCode&);
        void operator = (const PlsCode&);
    };


    /// FUNCTION object /////////////////////////////////////////////////////
    class Function : public PlsCode 
    {
    public:
        explicit Function (Dictionary& dictionary) 
            : PlsCode(dictionary) {};

        const char* GetTypeStr () const override { return "FUNCTION"; };
        const char* GetDefExt ()  const override { return "pls"; };

    private:
        // copy-constraction & assign-operation is not supported
        Function (const Function&);
        void operator = (const Function&);
    };


    /// PROCEDURE object ////////////////////////////////////////////////////
    class Procedure : public PlsCode 
    {
    public:
        explicit Procedure (Dictionary& dictionary) 
            : PlsCode(dictionary) {};

        const char* GetTypeStr () const override { return "PROCEDURE"; };
        const char* GetDefExt ()  const override { return "pls"; };

    private:
        // copy-constraction & assign-operation is not supported
        Procedure (const Procedure&);
        void operator = (const Procedure&);
    };


    /// PACKAGE object //////////////////////////////////////////////////////
    class Package : public PlsCode 
    {
    public:
        explicit Package (Dictionary& dictionary) 
            : PlsCode(dictionary) {};

        const char* GetTypeStr () const override { return "PACKAGE"; };
        const char* GetDefExt ()  const override { return "pls"; };

    private:
        // copy-constraction & assign-operation is not supported
        Package (const Package&);
        void operator = (const Package&);
    };


    /// PACKAGE BODY object /////////////////////////////////////////////////
    class PackageBody : public PlsCode 
    {
    public:
        explicit PackageBody (Dictionary& dictionary) 
            : PlsCode(dictionary) {};

        const char* GetTypeStr () const override { return "PACKAGE BODY"; };
        const char* GetDefExt ()  const override { return "plb"; };

    private:
        // copy-constraction & assign-operation is not supported
        PackageBody (const PackageBody&);
        void operator = (const PackageBody&);
    };


    /// TYPE object /////////////////////////////////////////////////////////
    class Type : public PlsCode 
    {
    public:
        explicit Type (Dictionary& dictionary) 
            : PlsCode(dictionary) {};

        void WriteAsIncopmlete (TextOutput& out, const WriteSettings&) const;

        const char* GetTypeStr () const override { return "TYPE"; };
        const char* GetDefExt ()  const override { return "pls"; };

    private:
        // copy-constraction & assign-operation is not supported
        Type (const Type&);
        void operator = (const Type&);
    };


    /// TYPE BODY object ////////////////////////////////////////////////////
    class TypeBody : public PlsCode 
    {
    public:
        explicit TypeBody (Dictionary& dictionary) 
            : PlsCode(dictionary) {};

        const char* GetTypeStr () const override { return "TYPE BODY"; };
        const char* GetDefExt ()  const override { return "plb"; };

    private:
        // copy-constraction & assign-operation is not supported
        TypeBody (const TypeBody&);
        void operator = (const TypeBody&);
    };


    /// JAVA SOURCE object ////////////////////////////////////////////////////
    class JavaSource : public PlsCode 
    {
    public:
        explicit JavaSource (Dictionary& dictionary) 
            : PlsCode(dictionary) {};

        const char* GetTypeStr () const override { return "JAVA SOURCE"; };
        const char* GetDefExt ()  const override { return "java"; };

        int Write (TextOutput& out, const WriteSettings& settings) const override;

    private:
        // copy-constraction & assign-operation is not supported
        JavaSource (const JavaSource&);
        void operator = (const JavaSource&);
    };


    /// CLUSTER object //////////////////////////////////////////////////////
    class Cluster : public DbObject, public TableStorage 
    {
    public:
        explicit Cluster (Dictionary& dictionary);

        bool IsGrantable () const override { return true; }
        const char* GetTypeStr () const override { return "CLUSTER"; };
        int Write (TextOutput& out, const WriteSettings&) const override;

    public:
        bool   m_bIsHash;
        string m_strSize,
               m_strHashKeys,
               m_strHashExpression;
        bool   m_bCache;

        typedef shared_ptr<Column> ColumnPtr;
        typedef map<int,ColumnPtr> ColContainer;

        ColContainer m_Columns;
        set<string>  m_setIndexes;

    private:
        // copy-constraction & assign-operation is not supported
        Cluster (const Cluster&);
        void operator = (const Cluster&);
    };


    /// SNAPSHOT LOG object /////////////////////////////////////////////////
    //
    // Does a snapshot have cache-option?
    //
    class SnapshotLog : public DbObject, public TableStorage 
    {
    public:
        explicit SnapshotLog (Dictionary& dictionary)
        : DbObject(dictionary) {}

        const char* GetTypeStr () const override { return "SNAPSHOT LOG";   }
        int Write (TextOutput& out, const WriteSettings&) const override;

    private:
        // copy-constraction & assign-operation is not supported
        SnapshotLog (const SnapshotLog&);
        void operator = (const SnapshotLog&);
    };


    /// SNAPSHOT object /////////////////////////////////////////////////////
    //
    // Does a snapshot have cache-option, constraints, indexes, triggers?
    //
    class Snapshot : public DbObject, public TableStorage 
    {
    public:
        explicit Snapshot (Dictionary& dictionary)
        : DbObject(dictionary) {}

        bool IsGrantable () const override { return true; }
        const char* GetTypeStr () const override { return "SNAPSHOT"; };
        int Write (TextOutput& out, const WriteSettings&) const override;

    public:
        string m_strRefreshType,
               m_strStartWith,
               m_strNextTime,
               m_strQuery,
               m_strClusterName,
               m_strComments;
        /*
        bool        m_bCache;
        set<string> m_setConstraints, 
                    m_setIndexes,
                    m_setTriggers;
        */
        map<int,string> m_clusterColumns; // map table to cluster columns

    private:
        // copy-constraction & assign-operation is not supported
        Snapshot (const Snapshot&);
        void operator = (const Snapshot&);
    };


} // END namespace OraMetaDict 

#endif//__METAOBJECTS_H__
