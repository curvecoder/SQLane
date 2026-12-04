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

// 24.08.99 changed through oracle default clause error
// 31.08.99 fix: a serious error in skip_back_space
// 18.05.00 fix: a failure in skip_db_name
// 20.11.01 fix: a pakage body text is corrupted if a pakage body header has more 
//               then one space between "package" and "body".
// 29.05.02 bug fix: using number intead of integer 
// 04.08.02 bug fix: debug privilege for 9i
// 17.09.02 bug fix: cluster reengineering fails
// 17.09.02 bug fix: better SQLPlus compatibility
// 06.04.2003 bug fix, some oracle 9i privilege are not supported
// 03.08.2003 improvement, domain index support
// 09.11.2003 bug fix, quote character in comments for table/view DDL
// 10.11.2003 bug fix, missing public keyword for public database links
// 16.11.2003 bug fix, missing public keyword for public synonyms
// 30.11.2004 bug fix, trigger reverse-engineering fails if in OF clause if column name contains "ON_"/"_ON"/"_ON_"
// 09.01.2005 bug fix, trigger reverse-engineering fails if description contains comments
// 12.04.2005 bug fix #1181324, (ak) trigger reverse-engineering fails if description contains comments (again)
// 13.06.2005 B#1078885 - Doubled GRANT when extracting Columns Privilages (tMk).
// 14.06.2005 B#1191426 - Invalid COMPRESS index generation (tMk).
// 19.01.2006 B#1404162 - Trigger with CALL - unsupported syntax (tMk)
// 08.10.2006 B#XXXXXXX - (ak) handling NULLs for PCTUSED, FREELISTS, and FREELIST GROUPS storage parameters
// 25.02.2007 improvement, partition support
// 2011.09.20 bug fix, IOT tables w/o overflow
// 2011.09.20 bug fix, default storage parameters for a partitioned index
// 2011.09.20 bug fix, swapped INITIALLY & DISABLE for FK
// 2011.10.17 bug fix, IOT table has extra PK definition if "No storage for PK,UK" is checked
// 2011.11.06 bug fix, Zero for INITIAL, MINEXTENTS, MAXEXTENTS in 11g database
// 2016.08.30 bug fix, added "ON DELETE SET NULL" for FK reverse-engineering
// 18.12.2016 DDL reverse engineering incrorrectly handles function-base indexes with quoted columns
// 2017-12-31 improvement, DDL reverse engineering handles 12c indentity columns

// DONE: buffer pool, table compress 
// DONE: iot pctthreshold
// DONE: no storage clause if m_IOTOverflow_includeColumn == 0
// TODO: review m_StorageSubstitutedClause
// TODO: lob storage
// TODO: introduce taget db version
//       generate DDL accordingly (for example 8i does not support table COMPRESS)

// TODO: improve error messages


/*
    TODO#2:
            +1) double PARALLEL
            +2) parameter should be printed before subpartitions
            3) align subpartition names
            4) COMPRESS on index level only! use COMPRESSION PREFIX_LENGTH from all_indexes
            5) supress paritions / subpartitions for local indexes
            7) def_logging can be NO, YES and NONE, process them accordingly
            8) interval for global indexes?
            9) Using index does not support PARALLEL
            10) tablespace for temp tables
            11) add option to supress NEXT for auto-managed tablespaces
*/

#include "stdafx.h"
#include <algorithm>
#include <climits>
#include <sstream>
#include "COMMON/ExceptionHandling.h"
#include "COMMON/StringTransforms.h"
#include "MetaDictionary/DdlText.h"
#include "MetaDictionary/TextOutput.h"
#include "MetaDictionary/MetaObjects.h"
#include "MetaDictionary/MetaDictionary.h"
#include "SQLWorksheet/PlsSqlParser.h"

#pragma warning ( disable : 4800 )


#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#define new DEBUG_NEW
#endif

namespace OraMetaDict 
{
    using namespace std;
    using namespace Common;
    /// Index ////////////////////////////////////////////////////////////////
    Index::Index (Dictionary& dictionary)
    : DbObject(dictionary) 
    { 
        m_Type = eitNormal;
        m_bUniqueness = false; 
        m_bTemporary = false; 
        m_bGenerated = false;
        m_bReverse = false;
        m_PartitioningType = NONE;
        m_subpartitioningType = NONE;
        m_bLocal = false;
        m_IOTOverflow_PCTThreshold  = 0;
        m_bIndexCompression = false;
    };

    int Index::Write (TextOutput& out, const WriteSettings& settings) const
    {
        if (settings.m_GeneratePrompts)
        {
            out.PutIndent();
            out.Put("PROMPT CREATE INDEX ");
            out.PutOwnerAndName(Owner(), Name(), 
                                settings.m_ShemaName || Owner() != m_strTableOwner);
            out.NewLine();
        }

        out.PutIndent();
        out.Put("CREATE ");

        if (m_Type == eitBitmap || m_Type == eitFunctionBasedBitmap)
            out.Put("BITMAP ");
        else
            if (m_Type != eitCluster && m_bUniqueness) 
                out.Put("UNIQUE ");

        out.Put("INDEX ");
        out.PutOwnerAndName(Owner(), Name(), 
                            settings.m_ShemaName || Owner() != m_strTableOwner);
        out.NewLine();

        out.MoveIndent(2);
        out.PutIndent();
        out.Put("ON ");

        if (m_Type != eitCluster)
        {
            out.PutOwnerAndName(m_strTableOwner, m_strTableName, settings.m_ShemaName);
            out.Put(" (");
            out.NewLine();

            std::map<int,bool> safeWriteDBName;
            std::map<int,string>::const_iterator it(m_Columns.begin()),
                                                 end(m_Columns.end());
            for (int i(0); it != end; it++, i++) {
                safeWriteDBName[i] = (m_isExpression.find(i) == m_isExpression.end());
            }

            out.WriteColumns(m_Columns, 2, safeWriteDBName);
            out.PutLine(")");
        }
        else
        {
            out.Put("CLUSTER ");
            out.PutOwnerAndName(m_strTableOwner, m_strTableName, settings.m_ShemaName);
            out.NewLine();
        }

        // 03.08.2003 improvement, domain index support
        if (m_Type == eitDomain)
            writeDomainClause(out, settings);
        else
            WriteIndexParams(out, settings);

        out.MoveIndent(-2);
        out.PutLine("/");
        out.NewLine();

        return 0;
    }

    void Index::WriteIndexParams (TextOutput& out, const WriteSettings& settings, bool skip_parallel /*= false*/) const
    {
        if (m_bReverse)
            out.PutLine("REVERSE");

        if (!m_bTemporary)
        {
            TableStorage defStorage;
            defStorage = BuildDefault(*this, m_strTablespaceName.GetValue());
            defStorage.m_nIniTrans.SetDefault(2);
            
            if (skip_parallel) // parallel cannot be part create constraint
            {
                TableStorage storage(*this);
                storage.m_nDegree.SetNull();
                storage.m_nInstances.SetNull();
                storage.WriteStorage(out, defStorage, settings);
            }
            else
                WriteStorage(out, defStorage, settings);

            WriteCompress(out, settings);

            if (m_PartitioningType != NONE) 
                writeIndexPartitions(out, settings);
        }

        if (settings.m_StorageSubstitutedClause)
            write_substituted_clause(out, Name());
    }

    void Index::WriteCompress (TextOutput& out, const WriteSettings& settings) const
    {
        if (m_bIndexCompression)
        { 
            out.PutIndent();
            out.Put("COMPRESS"); 

            if (
                settings.IsStorageAlways()
                || (
                    !(m_bUniqueness && m_nCompressionPrefixLength == static_cast<int>(m_Columns.size()) - 1)
                    && !(!m_bUniqueness && m_nCompressionPrefixLength == static_cast<int>(m_Columns.size()))
                )
            )
            {
                char buff[128]; buff[sizeof(buff)-1] = 0;
                snprintf(buff, sizeof(buff), " %d", m_nCompressionPrefixLength); 
                out.Put(buff);
            }

            out.NewLine();
        }
    }

    void Index::writeDomainClause (TextOutput& out, const WriteSettings& settings) const
    {
        out.PutIndent();
        out.Put("INDEXTYPE IS ");
        out.PutOwnerAndName(m_strDomainOwner, m_strDomain, settings.m_ShemaName || Owner() != m_strDomainOwner);
        out.NewLine();

        if (!m_strDomainParams.empty())
        {
            out.MoveIndent(2);
            out.PutIndent();
            out.Put("PARAMETERS('");
            out.Put(m_strDomainParams);
            out.Put("')");
            out.NewLine();
            out.MoveIndent(-2);
        }
    }

    void Index::writeIndexPartitions (TextOutput& out, const WriteSettings& settings) const
    {
        if (m_PartitioningType != NONE)
        {
            if (m_bLocal && m_Type != eitIOT_TOP)
            {
                out.PutLine("LOCAL (");
            }
            else
            {
                out.PutIndent();
                if (m_Type != eitIOT_TOP) 
                    out.Put("GLOBAL ");

                switch (m_PartitioningType)
                {
                case RANGE:
                    out.Put("PARTITION BY RANGE ("); 
                    out.NewLine();
                    out.WriteColumns(m_PartKeyColumns, 2, true);
                    out.PutLine(")");
                    break;
                case HASH:
                    out.Put("PARTITION BY HASH (");
                    out.NewLine();
                    out.WriteColumns(m_PartKeyColumns, 2, true);
                    out.PutLine(")");
                    break;
                case LIST:
                    out.Put("PARTITION BY LIST (");
                    out.SafeWriteDBName(!m_PartKeyColumns.empty() ? *m_PartKeyColumns.begin() : string());
                    out.Put(")");
                    out.NewLine();
                    break;
                }

                out.PutLine("(");
            }
            out.MoveIndent(2);

            int nMaxNameLen = 0;
            for (PartitionContainer::const_iterator it = m_Partitions.begin(); it != m_Partitions.end(); ++it)
                nMaxNameLen = max(nMaxNameLen, static_cast<int>((*it)->m_strName.length()));

            int i = 0, count = m_Partitions.size();
            for (PartitionContainer::const_iterator it = m_Partitions.begin(); it != m_Partitions.end(); ++it, ++i)
            {
                out.PutIndent();
                out.Put("PARTITION ");
                out.SafeWriteDBName((*it)->m_strName);

                if ((!m_bLocal || m_Type == eitIOT_TOP)
                && m_PartitioningType != HASH)
                {
                    int j = (*it)->m_strName.size();
                    do out.Put(" "); while (++j < nMaxNameLen + 1);

                    out.Put(m_PartitioningType == RANGE ? "VALUES LESS THAN (" : "VALUES (");
                    out.Put((*it)->m_strHighValue);
                    out.Put(")");
                }

                {
                    TextOutputInMEM out2(true, 2*1024);
                    out2.SetLike(out);

                    TableStorage defStorage;
                    defStorage = BuildDefault(*this, (*it)->m_strTablespaceName.GetValue());
                    defStorage.CopyNotNulls(*this); // copy defaults defined on index level

                    out2.MoveIndent(2);
                    (*it)->WriteStorage(out2, defStorage, settings);
                    out2.MoveIndent(-2);

                    if (m_Type == eitIOT_TOP && !m_IOTOverflowPartitions.empty())
                    {
                        TextOutputInMEM out3(true, 2*1024);
                        out3.SetLike(out);

                        TableStorage defStorage;
                        defStorage = BuildDefault(*this, m_IOTOverflowPartitions.at(i)->m_strTablespaceName.GetValue());
                        defStorage.CopyNotNulls(m_IOTOverflowPartitionDefaultStrorage);

                        out3.MoveIndent(2);
                        m_IOTOverflowPartitions.at(i)->WriteStorage(out3, defStorage, settings);
                        out3.MoveIndent(-2);

                        if (out3.GetLength())
                        {
                            out2.PutLine("OVERFLOW");
                            out2.Put(out3.GetData(), out3.GetLength());
                        }
                    }

                    if (!(*it)->m_subpartitions.empty())
                        writeSubpartitions(out2, settings, (*it)->m_subpartitions);

                    out2.TrimRight(" \n\r");

                    if (out2.GetLength())
                    {
                        out.NewLine();
                        out.Put(out2.GetData(), out2.GetLength());
                    }

                    if ((i < count-1)) out.Put(",");
                    out.NewLine();
                }
            }

            out.MoveIndent(-2);
            out.PutLine(")");
        }
    }

    void Index::writeSubpartitions (TextOutput& out, const WriteSettings& settings, const PartitionContainer& subpartitions) const
    {
//TODO: how to handle defaul subpartitioning?
        out.MoveIndent(2);
        out.PutLine("(");
        out.MoveIndent(2);

        int nMaxNameLen = 0;
        for (PartitionContainer::const_iterator it = subpartitions.begin(); it != subpartitions.end(); ++it)
            nMaxNameLen = max(nMaxNameLen, static_cast<int>((*it)->m_strName.length()));
                
        int i = 0, count = subpartitions.size();
        for (PartitionContainer::const_iterator it = subpartitions.begin(); it != subpartitions.end(); ++it, ++i)
        {
            out.PutIndent();
            out.Put("SUBPARTITION ");
            out.SafeWriteDBName((*it)->m_strName);

            if (!m_bLocal && m_subpartitioningType != HASH)
            {
                int j = (*it)->m_strName.size();
                do out.Put(" "); while (++j < nMaxNameLen + 1);

                out.Put(m_subpartitioningType == RANGE ? "VALUES LESS THAN (" : "VALUES (");
                out.Put((*it)->m_strHighValue);
                out.Put(")");
            }

            if (!(*it)->m_strTablespaceName.IsNull()
                &&
                (
                    settings.IsStorageAlways() 
                    || settings.m_AlwaysPutTablespace
                    || !isDefaultTablespace(*this, (*it)->m_strTablespaceName.GetValue())
                )
            )
            {
                out.Put(" TABLESPACE ");
                out.SafeWriteDBName((*it)->m_strTablespaceName.GetValue());
            }

            if ((i < count-1)) out.Put(",");
            out.NewLine();
        }
        out.MoveIndent(-2);
        out.PutIndent();
        out.Put(")");
        out.MoveIndent(-2);
    }

    void Index::WriteIOTClause (TextOutput& out, const WriteSettings& settings, bool overflow) const
    {
        if (m_PartitioningType == NONE)
        {
            TableStorage defStorage;
            defStorage = BuildDefault(*this, m_strTablespaceName.GetValue());
            defStorage.m_nIniTrans.SetDefault(2);

            out.MoveIndent(2);
            WriteStorage(out, defStorage, settings);
            out.MoveIndent(-2);

            if (overflow)
            {
                if (settings.IsStorageAlways()
                || m_IOTOverflow_PCTThreshold != 50)
                {
                    char buff[128]; buff[sizeof(buff)-1] = 0;
                    snprintf(buff, sizeof(buff), "PCTTHRESHOLD %3d", m_IOTOverflow_PCTThreshold); 
                    out.PutLine(buff); 
                }

                out.PutLine("OVERFLOW ");

                TableStorage defStorage;
                defStorage = BuildDefault(*this, m_IOTOverflow_Storage.m_strTablespaceName.GetValue());

                out.MoveIndent(2);
                m_IOTOverflow_Storage.WriteStorage(out, defStorage, settings);
                out.MoveIndent(-2);
            }
        }
        else // partitioned
        {
            TableStorage defStorage;
            defStorage = BuildDefault(*this, m_strTablespaceName.GetValue());
            defStorage.m_nIniTrans.SetDefault(2);

            out.MoveIndent(2);
            WriteStorage(out, defStorage, settings);
            WriteCompress(out, settings);
            out.MoveIndent(-2);

            if (overflow)
            {
                if (settings.IsStorageAlways()
                || m_IOTOverflow_PCTThreshold != 50)
                {
                    char buff[128]; buff[sizeof(buff)-1] = 0;
                    snprintf(buff, sizeof(buff), "PCTTHRESHOLD %3d", m_IOTOverflow_PCTThreshold); 
                    out.PutLine(buff); 
                }

                out.PutLine("OVERFLOW ");

                {
                    TableStorage defStorage;
                    defStorage = BuildDefault(*this, m_IOTOverflowPartitionDefaultStrorage.m_strTablespaceName.GetValue());
                    out.MoveIndent(2);
                    m_IOTOverflowPartitionDefaultStrorage.WriteStorage(out, defStorage, settings);
                    out.MoveIndent(-2);
                }
            }

            if (m_PartitioningType != NONE)
                writeIndexPartitions(out, settings);
        }
    }

    /// Constraint ////////////////////////////////////////////////////////////////

    Constraint::Constraint (Dictionary& dictionary) 
        : DbObject(dictionary) 
    { 
        m_bDeferrable = false; 
        m_bDeferred   = false; 
        m_bGenerated  = false; 
        m_bOnView     = false;
        m_bRely       = false;
        m_bNoValidate = false;
    };

    bool Constraint::IsNotNullCheck () const
    {
        if (m_strType[0] == 'C'
        && m_Columns.size() == 1) 
        {
            string strNotNullCheck;
            strNotNullCheck = m_Columns.begin()->second;
            strNotNullCheck += " IS NOT NULL";

            if (m_strSearchCondition == strNotNullCheck)
                return true;

            strNotNullCheck = "\"";
            strNotNullCheck += m_Columns.begin()->second;
            strNotNullCheck += "\" IS NOT NULL";

            if (m_strSearchCondition == strNotNullCheck)
                return true;
        }
        return false;
    }

    int Constraint::Write (TextOutput& out, const WriteSettings& settings) const
    {
        if (settings.m_GeneratePrompts)
        {
            out.PutIndent();
            out.Put(!m_bOnView ? "PROMPT ALTER TABLE " : "PROMPT ALTER VIEW ");
            out.PutOwnerAndName(Owner(), m_strTableName, settings.m_ShemaName);
            out.Put(" ADD ");
            
            if (!IsGenerated()) 
            {
                out.Put("CONSTRAINT ");
                out.SafeWriteDBName(Name());
                out.Put(" ");
            }
            
            switch (m_strType[0]) 
            {
            case 'C': out.Put("CHECK");       break;
            case 'P': out.Put("PRIMARY KEY"); break;
            case 'U': out.Put("UNIQUE");      break;
            case 'R': out.Put("FOREIGN KEY"); break;
            }
            out.NewLine();
        }

        out.PutIndent();
        out.Put(!m_bOnView ? "ALTER TABLE " : "ALTER VIEW ");
        out.PutOwnerAndName(Owner(), m_strTableName, settings.m_ShemaName);
        out.NewLine();

        out.MoveIndent(2);
        out.PutIndent();
        out.Put("ADD ");
        if (!IsGenerated()) 
        {
            out.Put("CONSTRAINT ");
            out.SafeWriteDBName(Name());
            out.Put(" ");
        }
        switch (m_strType[0]) 
        {
        case 'C': out.Put("CHECK (");       break;
        case 'P': out.Put("PRIMARY KEY ("); break;
        case 'U': out.Put("UNIQUE (");      break;
        case 'R': out.Put("FOREIGN KEY ("); break;
        }
        out.NewLine();
        if (m_strType[0] == 'C') 
        {
            out.MoveIndent(2);
            out.PutLine(m_strSearchCondition);
            out.MoveIndent(-2);
        } else 
        {
            out.WriteColumns(m_Columns, 2);
        }

        if (m_strType[0] == 'R') 
        {
            Constraint& refKey = 
                GetDictionary().LookupConstraint(m_strROwner.c_str(), 
                                              m_strRConstraintName.c_str());
            out.PutIndent(); 
            out.Put(") REFERENCES ");
            out.PutOwnerAndName(refKey.Owner(), refKey.m_strTableName, 
                                settings.m_ShemaName || Owner() != refKey.Owner());
            out.Put(" (");
            out.NewLine();
            out.WriteColumns(refKey.m_Columns, 2);
            out.PutIndent(); 
            out.Put(")");
            if (m_strDeleteRule == "CASCADE")
                out.Put(" ON DELETE CASCADE");
            else if (m_strDeleteRule == "SET NULL") // 2016.08.30 bug fix, added "ON DELETE SET NULL" for FK reverse-engineering
                out.Put(" ON DELETE SET NULL");
            out.NewLine();
        } 
        else
        {
            out.PutLine(")");
        }

        if (m_bDeferrable)
        {
            out.PutIndent(); 
            
            if (m_bDeferred)
                out.Put("INITIALLY DEFERRED ");

            out.Put("DEFERRABLE");
            out.NewLine();
        }

        if (m_bRely)
            out.PutLine("RELY");

        if (m_strStatus == "DISABLED")
            out.PutLine("DISABLE");

        if (m_bNoValidate)
            out.PutLine("NOVALIDATE");

        if (!settings.m_NoStorageForConstraint
        && (m_strType[0] == 'P' || m_strType[0] == 'U')) 
        {
            try 
            {
                Index& index = GetDictionary().LookupIndex(Owner().c_str(), Name().c_str());

                if (!index.m_bTemporary)
                {
                    TextOutputInMEM out2(true, 2*1024);
                    out2.SetLike(out);

                    out2.MoveIndent(2);
                    index.WriteIndexParams(out2, settings, /*skip_parallel =*/ true);
                    out2.MoveIndent(-2);

                    if (out2.GetLength() > 0)
                    {
                        out.PutLine("USING INDEX");
                        out.Put(out2.GetData(), out2.GetLength());
                    }
                }
            } 
            catch (const XNotFound&)
            {
                // The index behind the constraint was not loaded: the USING INDEX clause is left out.
            }
        }

        out.MoveIndent(-2);
        out.PutLine("/");
        out.NewLine();

        return 0;
    }
    
    void Constraint::WritePrimaryKeyForIOT (TextOutput& out, const WriteSettings&) const
    {
        _CHECK_AND_THROW_(m_strType[0] == 'P', "IOT error:\nit is not primary key!");

        out.PutIndent();

        if (!IsGenerated()) 
        {
            out.Put("CONSTRAINT ");
            out.SafeWriteDBName(Name());
            out.Put(" ");
        }
        
        out.Put("PRIMARY KEY (");
        out.NewLine();
        out.WriteColumns(m_Columns, 2);
        out.PutLine(")");
    }

    /// TableBase is ancestor of TABLE, SNAPSHOT & SNAPSHOT LOG /////////////

    TableBase::TableBase (Dictionary& dictionary) 
    : DbObject(dictionary)
    {
    }
    
    void TableBase::WriteIndexes (TextOutput& out, const WriteSettings& settings) const
    {
        set<string>::const_iterator it(m_setIndexes.begin()),
                                    end(m_setIndexes.end());
        for (it; it != end; it++) 
        {
            Index& index = GetDictionary().LookupIndex(it->c_str());
            
            if (index.m_Type != eitIOT_TOP)
                try 
                {
                    GetDictionary().LookupConstraint(it->c_str());
                        
                    if (settings.m_NoStorageForConstraint)    // all indexes for constraints
                        index.Write(out, settings);
                } 
                catch (const XNotFound&) 
                {
                    index.Write(out, settings);                // or index without constraints
                }
        }
    }

        inline int least_constaint (const Constraint* c1, const Constraint* c2)
        {
            if (c1->m_strType[0] != c2->m_strType[0])
                return (c1->m_strType[0] < c2->m_strType[0]);

            bool first_is_null = c1->IsGenerated();
            bool second_is_null = c2->IsGenerated();

            if (!first_is_null || !second_is_null)
                return (first_is_null ? string() : c1->Name()) 
                     < (second_is_null ? string() : c2->Name());

            if (c1->m_strType[0] == 'C')
                return c1->m_strSearchCondition < c2->m_strSearchCondition;

            return c1->m_Columns < c2->m_Columns;
        }

        typedef vector<const Constraint*> ConstraintVector;
        typedef ConstraintVector::const_iterator ConstraintVectorIter;

    void TableBase::WriteConstraints (TextOutput& out, const WriteSettings& settings, char chType) const
    {
        set<string>::const_iterator it(m_setConstraints.begin()),
                                    end(m_setConstraints.end());
        ConstraintVector vector;

        for (it; it != end; it++) 
        {
            Constraint& constraint = GetDictionary().LookupConstraint(Owner().c_str(), 
                                                                   it->c_str());
            if (chType == constraint.m_strType[0]
            && !constraint.IsNotNullCheck())
              vector.push_back(&constraint);
        }
        stable_sort(vector.begin(), vector.end(), least_constaint);

        ConstraintVectorIter vecIt(vector.begin()), vecEndIt(vector.end());

        for (; vecIt != vecEndIt; vecIt++) 
            if (*vecIt)
                (*vecIt)->Write(out, settings);
    }

    void TableBase::WriteTriggers (TextOutput& out, const WriteSettings& settings) const
    {
        set<string>::const_iterator it(m_setTriggers.begin()),
                                    end(m_setTriggers.end());
        for (it; it != end; it++)
            GetDictionary().LookupTrigger(it->c_str()).Write(out, settings);
    }

    /// Table ////////////////////////////////////////////////////////////////

    Table::Table (Dictionary& dictionary) 
    : TableBase(dictionary)
    {
        m_TableType = ettNormal;
        m_TemporaryTableDuration = etttdUnknown;
        m_PartitioningType = NONE;
        m_subpartitioningType = NONE;
        m_IOTOverflow_includeColumn = 0;
    }

    void Table::WriteDefinition (TextOutput& out, const WriteSettings& settings) const
    {
        if (settings.m_GeneratePrompts)
        {
            out.PutIndent();
            out.Put("PROMPT CREATE TABLE ");
            out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
            out.NewLine();
        }

        out.PutIndent();
        out.Put("CREATE");
        if (settings.m_SQLPlusCompatibility) 
        {
            out.Put(" ");
        }
        else 
        {
            out.NewLine();
            out.PutIndent();
        }

        if (m_TableType == ettTemporary)
            out.Put("GLOBAL TEMPORARY ");

        out.Put("TABLE ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
        out.Put(" (");
        if (!settings.m_SQLPlusCompatibility
        && settings.m_CommentsAfterColumn
        && !m_strComments.empty()) 
        {
            out.Put(" -- ");
            out.Put(m_strComments);
        }
        out.NewLine();

        out.MoveIndent(2);

        writeColumns(out, settings);

        if (m_TableType == ettIOT)
            WritePrimaryKeyForIOT(out, settings);

        out.MoveIndent(-2);
        out.PutLine(")");

        out.MoveIndent(2);

        if (settings.m_StorageSubstitutedClause)
        {
            if (m_TableType == ettTemporary)
                writeTempClause(out, settings);
            else
                write_substituted_clause(out, Name());
        }
        else
        {
            if (m_TableType == ettTemporary)
                writeTempClause(out, settings);
            else if (!m_strClusterName.empty())
                writeClusterClause(out, settings);
            else if (m_TableType == ettIOT)
                writeIOTClause(out, settings); 
            else 
            {
                TableStorage defStorage;
                defStorage = BuildDefault(*this, m_strTablespaceName.GetValue());
                WriteStorage(out, defStorage, settings);

                if (m_PartitioningType != NONE)
                    writePartitions(out, settings);
            }

            if (!m_bCache.IsNull() && m_bCache.GetValue()) 
                out.PutLine("CACHE");
        }

        out.MoveIndent(-2);

        out.PutLine("/");
        out.NewLine();
    }

    void Table::writeColumns (TextOutput& out, const WriteSettings& settings) const
    {
        int 
            nMaxNameLen(0),     // max column name length
            nMaxTypeLen(0),     // max type-specification length
            nMaxOtherLen(0);    // max default-specification and null-specification length

        list<string> listTypeSpecs;
        int nSize = m_Columns.size();

        ColumnContainer::const_iterator
            it(m_Columns.begin()), end(m_Columns.end());

        for (int i(0); it != end; it++, i++) 
        {
            const TabColumn& column = *it->second.get();

            string strType;
            column.GetSpecString(strType, settings);
            listTypeSpecs.push_back(strType);

            nMaxNameLen = max(nMaxNameLen, static_cast<int>(column.m_strColumnName.size()));
            nMaxTypeLen = max(nMaxTypeLen, static_cast<int>(strType.size()));

            size_t nLength = 0;
            if (column.m_bIdentity)
            {
                Sequence& seq = GetDictionary().LookupSequence(Owner().c_str(), column.m_strSequenceName.c_str());
                string identityClause =  " GENERATED "  + column.m_strIndentityGenerationType + " AS IDENTITY";
                string identityOptions = seq.GetIdentityOptions(settings);
                if (!identityOptions.empty())
                    identityClause += " (" + identityOptions + ")";
                nLength += identityClause.length();
            }
            else if (!column.m_strDataDefault.empty())
            {
                nLength += ((column.m_bVirtual) ? sizeof (" AS ()") : sizeof (" DEFAULT ")) - 1
                        + column.m_strDataDefault.size();
            }

            if (!column.m_bIdentity)
            {
                nLength += ((column.m_bNullable) ? sizeof (" NULL") : sizeof (" NOT NULL")) - 1;
            }

            if (i < (nSize - 1)) 
                nLength++;      // add place for ',' 

            nMaxOtherLen = max(nMaxOtherLen, static_cast<int>(nLength));
        }

        list<string>::const_iterator 
            itTypes(listTypeSpecs.begin());

        it = m_Columns.begin();

        for (int i = 0; it != end; it++, itTypes++, i++) 
        {
            const TabColumn& column = *it->second.get();

            out.PutIndent();
            int nPos = out.GetPosition();
            out.SafeWriteDBName(column.m_strColumnName);
            
            int j = column.m_strColumnName.size();
            do out.Put(" "); while (++j < nMaxNameLen + 1);

            out.Put(*itTypes);
            j = (*itTypes).size();
            if (column.m_bIdentity)
            {
                while (j++ < nMaxTypeLen) out.Put(" "); 

                Sequence& seq = GetDictionary().LookupSequence(Owner().c_str(), column.m_strSequenceName.c_str());
                string identityClause =  " GENERATED "  + column.m_strIndentityGenerationType + " AS IDENTITY";
                string identityOptions = seq.GetIdentityOptions(settings);
                if (!identityOptions.empty())
                    identityClause += " (" + identityOptions + ")";
                out.Put(identityClause);
            }
            else if (column.m_bVirtual || !column.m_strDataDefault.empty()) 
            {
                while (j++ < nMaxTypeLen) out.Put(" "); 
                out.Put(column.m_bVirtual ? " AS (" : " DEFAULT ");
                out.Put(column.m_strDataDefault);
                if(column.m_bVirtual) out.Put(")");
            }

            if (!column.m_bIdentity)
            {
                while (j++ < nMaxTypeLen) out.Put(" "); 
                out.Put(column.m_bNullable ? " NULL" : " NOT NULL");
            }

            if (i < (nSize - 1) || m_TableType == ettIOT) 
                out.Put(",");

            if (settings.m_CommentsAfterColumn
            && !column.m_strComments.empty()) 
            {
                int j = out.GetPosition() - nPos;
                int nMaxLen = nMaxNameLen + nMaxTypeLen + nMaxOtherLen + 2;
                nMaxLen = max(nMaxLen, settings.m_CommentsPos);

                while (j++ < nMaxLen)
                    out.Put(" ");

                out.Put("-- ");
                out.Put(column.m_strComments);
            }

            out.NewLine();
        }
    }

    void Table::writeTempClause (TextOutput& out, const WriteSettings&) const
    {
        out.PutIndent();

        if (m_TemporaryTableDuration == ettdTransaction)
            out.Put("ON COMMIT DELETE ROWS");
        else if (m_TemporaryTableDuration == ettdSession)
            out.Put("ON COMMIT PRESERVE ROWS");
        else
            _CHECK_AND_THROW_(0, "Temporary table error:\ninvalid duration!");

        out.NewLine();
    }

    void Table::writeIOTClause (TextOutput& out, const WriteSettings& settings) const
    {
        const Constraint* pk = FindPrimaryKey();
        _CHECK_AND_THROW_(pk, "IOT error:\nPK not found!");
        const Index& index = GetDictionary().LookupIndex(pk->GetOwner(), pk->GetName());

        out.PutIndent();
        out.Put("ORGANIZATION INDEX");

        if (m_IOTOverflow_includeColumn > 0)
        {

            out.Put(" INCLUDING ");
            ColumnContainer::const_iterator 
                it = m_Columns.find(m_IOTOverflow_includeColumn - 1);

            _CHECK_AND_THROW_(it != m_Columns.end(), "IOT error:\ninvalide include column!");

            out.SafeWriteDBName(it->second->m_strColumnName);
        }
        out.NewLine();
        
        index.WriteIOTClause(out, settings, m_IOTOverflow_includeColumn > 0);
    }

    void Table::writeClusterClause (TextOutput& out, const WriteSettings&) const
    {
        out.PutIndent();
        out.Put("CLUSTER ");
        out.SafeWriteDBName(m_strClusterName);
        out.Put(" (");
        out.NewLine();

        out.WriteColumns(m_clusterColumns, 2);

        out.PutLine(")");
    }

    void Table::writePartitions (TextOutput& out, const WriteSettings& settings) const
    {
        switch (m_PartitioningType)
        {
        case RANGE:
        case HASH:
        case LIST:
            {
                switch (m_PartitioningType)
                {
                case RANGE:
                    out.PutLine("PARTITION BY RANGE (");
                    out.WriteColumns(m_PartKeyColumns, 2, true);
                    out.PutLine(")");
                    break;
                case HASH:
                    out.PutLine("PARTITION BY HASH (");
                    out.WriteColumns(m_PartKeyColumns, 2, true);
                    out.PutLine(")");
                    break;
                case LIST:
                    out.PutIndent();
                    out.Put("PARTITION BY LIST (");
                    out.SafeWriteDBName(!m_PartKeyColumns.empty() ? *m_PartKeyColumns.begin() : string());
                    out.Put(")");
                    out.NewLine();
                    break;
                }

                if (!m_interval.empty())
                {
                    out.PutIndent();
                    out.Put("INTERVAL (");
                    out.Put(m_interval);
                    out.Put(")");
                    out.NewLine();
                }

                switch (m_subpartitioningType)
                {
                case RANGE:
                    out.PutLine("SUBPARTITION BY RANGE (");
                    out.WriteColumns(m_subpartKeyColumns, 2, true);
                    out.PutLine(")");
                    break;
                case HASH:
                    out.PutLine("SUBPARTITION BY HASH (");
                    out.WriteColumns(m_subpartKeyColumns, 2, true);
                    out.PutLine(")");
                    break;
                case LIST:
                    out.PutIndent();
                    out.Put("SUBPARTITION BY LIST (");
                    out.SafeWriteDBName(!m_subpartKeyColumns.empty() ? *m_subpartKeyColumns.begin() : string());
                    out.Put(")");
                    out.NewLine();
                    break;
                }

                if (!m_subpartTemplates.empty())
                {
                    out.PutLine("SUBPARTITION TEMPLATE");
                    out.PutLine("(");
                    out.MoveIndent(2);

                    int nMaxNameLen = 0;
                    for (PartitionContainer::const_iterator it = m_subpartTemplates.begin(); it != m_subpartTemplates.end(); ++it)
                        nMaxNameLen = max(nMaxNameLen, static_cast<int>((*it)->m_strName.length()));
                
                    int i = 0, count = m_subpartTemplates.size();
                    for (PartitionContainer::const_iterator it = m_subpartTemplates.begin(); it != m_subpartTemplates.end(); ++it, ++i)
                    {
                        out.PutIndent();
                        out.Put("SUBPARTITION ");
                        out.SafeWriteDBName((*it)->m_strName);

                        if (m_subpartitioningType != HASH)
                        {
                            int j = (*it)->m_strName.size();
                            do out.Put(" "); while (++j < nMaxNameLen + 1);

                            out.Put(m_subpartitioningType == RANGE ? "VALUES LESS THAN (" : "VALUES (");
                            out.Put((*it)->m_strHighValue);
                            out.Put(")");
                        }

                        if (!(*it)->m_strTablespaceName.IsNull())
                        {
                            out.Put(" TABLESPACE ");
                            out.SafeWriteDBName((*it)->m_strTablespaceName.GetValue().c_str());
                        }

                        if ((i < count-1)) out.Put(",");
                        out.NewLine();
                    }

                    out.MoveIndent(-2);
                    out.PutLine(")");
                }

                out.PutLine("(");
                out.MoveIndent(2);

                int nMaxNameLen = 0;
                for (PartitionContainer::const_iterator it = m_Partitions.begin(); it != m_Partitions.end(); ++it)
                    nMaxNameLen = max(nMaxNameLen, static_cast<int>((*it)->m_strName.length()));
                
                int i = 0, count = m_Partitions.size();
                for (PartitionContainer::const_iterator it = m_Partitions.begin(); it != m_Partitions.end(); ++it, ++i)
                {
                    out.PutIndent();
                    out.Put("PARTITION ");
                    out.SafeWriteDBName((*it)->m_strName);

                    if (m_PartitioningType != HASH)
                    {
                        int j = (*it)->m_strName.size();
                        do out.Put(" "); while (++j < nMaxNameLen + 1);

                        out.Put(m_PartitioningType == RANGE ? "VALUES LESS THAN (" : "VALUES (");
                        out.Put((*it)->m_strHighValue);
                        out.Put(")");
                    }

                    switch (m_PartitioningType)
                    {
                    case RANGE:
                    case LIST:
                        {
                            TextOutputInMEM out2(true, 2*1024);
                            out2.SetLike(out);
                            out2.MoveIndent(2);
                            
                            TableStorage defStorage;
                            defStorage = BuildDefault(*this, (*it)->m_strTablespaceName.GetValue());
                            defStorage.CopyNotNulls(*this); // copy defaults defined on table level

                            (*it)->WriteStorage(out2, defStorage, settings);
                            out2.TrimRight(" \n\r");

                            if (out2.GetLength())
                            {
                                out.NewLine();
                                out.Put(out2.GetData(), out2.GetLength());
                            }
                        }
                        break;
                    case HASH: // only tablespace is supported for hash partition
                        {
                            if (!(*it)->m_strTablespaceName.IsNull()
                                &&
                                (
                                    settings.IsStorageAlways() 
                                    || settings.m_AlwaysPutTablespace
                                    || !isDefaultTablespace(*this, (*it)->m_strTablespaceName.GetValue())
                                )
                            )
                            {
                                out.Put(" TABLESPACE ");
                                out.SafeWriteDBName((*it)->m_strTablespaceName.GetValue().c_str());
                            }
                        }
                        break;
                    }

                    if (!(*it)->m_subpartitions.empty())
                        Table::writeSubpartitions(out, settings, (*it)->m_subpartitions);

                    if ((i < count-1)) out.Put(",");
                    out.NewLine();
                }

                out.MoveIndent(-2);
                out.PutLine(")");
                
                if (!m_bRowMovement.IsNull() && m_bRowMovement.GetValue())
                    out.PutLine("ENABLE ROW MOVEMENT");
            }
            break;
        default:
            _CHECK_AND_THROW_(0, "Table writting error:\nunsupported partition type!");
        }    
    }

    void Table::writeSubpartitions (TextOutput& out, const WriteSettings& settings, const PartitionContainer& subpartitions) const
    {
        bool is_default = !settings.IsStorageAlways() && !settings.m_AlwaysPutTablespace;

        if (is_default)
        {
            if (subpartitions.size() != m_subpartTemplates.size()) 
                is_default = false;

            PartitionContainer::const_iterator it1 = m_subpartTemplates.begin();
            PartitionContainer::const_iterator it2 = subpartitions.begin();

            for (; it1 != m_subpartTemplates.end() && it2 != subpartitions.end(); ++it1, ++it2)
            {
                if ((*it1)->m_strHighValue != (*it2)->m_strHighValue)
                {
                    is_default = false;
                    break;
                }
                if (!(*it1)->m_strTablespaceName.IsNull() && (*it1)->m_strTablespaceName != (*it2)->m_strTablespaceName
                || (*it1)->m_strTablespaceName.IsNull() && m_strTablespaceName != (*it2)->m_strTablespaceName
                )
                {
                    is_default = false;
                    break;
                }
            }
        }
        
        if (is_default)
            return;

        out.NewLine();
        out.MoveIndent(2);
        out.PutLine("(");
        out.MoveIndent(2);

        int nMaxNameLen = 0;
        for (PartitionContainer::const_iterator it = subpartitions.begin(); it != subpartitions.end(); ++it)
            nMaxNameLen = max(nMaxNameLen, static_cast<int>((*it)->m_strName.length()));
                
        int i = 0, count = subpartitions.size();
        for (PartitionContainer::const_iterator it = subpartitions.begin(); it != subpartitions.end(); ++it, ++i)
        {
            out.PutIndent();
            out.Put("SUBPARTITION ");
            out.SafeWriteDBName((*it)->m_strName);

            if (m_subpartitioningType != HASH)
            {
                int j = (*it)->m_strName.size();
                do out.Put(" "); while (++j < nMaxNameLen + 1);

                out.Put(m_subpartitioningType == RANGE ? "VALUES LESS THAN (" : "VALUES (");
                out.Put((*it)->m_strHighValue);
                out.Put(")");
            }

            if (!(*it)->m_strTablespaceName.IsNull()
                &&
                (
                    settings.IsStorageAlways() 
                    || settings.m_AlwaysPutTablespace
                    || !isDefaultTablespace(*this, (*it)->m_strTablespaceName.GetValue())
                )
            )
            {
                out.Put(" TABLESPACE ");
                out.SafeWriteDBName((*it)->m_strTablespaceName.GetValue());
            }

            if ((i < count-1)) out.Put(",");
            out.NewLine();
        }
        out.MoveIndent(-2);
        out.PutIndent();
        out.Put(")");
        out.MoveIndent(-2);
    }

    void Table::WriteComments (TextOutput& out, const WriteSettings& settings) const
    {
        if (!m_strComments.empty()) 
        {
            out.PutIndent();
            out.Put("COMMENT ON TABLE ");
            out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
            out.Put(" IS ");
            out.WriteSQLString(m_strComments);
            out.Put(settings.m_EndOfShortStatement);
            out.NewLine();
            out.NewLine();
        }

        ColumnContainer::const_iterator
            it(m_Columns.begin()), end(m_Columns.end());

        for (; it != end; it++) 
        {
            const TabColumn& column = *it->second.get();
            if (!column.m_strComments.empty()) 
            {
                out.PutIndent();
                out.Put("COMMENT ON COLUMN ");
                out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
                out.Put(".");
                out.SafeWriteDBName(column.m_strColumnName);
                out.Put(" IS ");
                out.WriteSQLString(column.m_strComments);
                out.Put(settings.m_EndOfShortStatement);
                out.NewLine();
            }
        }
        if (m_Columns.size())
            out.NewLine();
    }

    int Table::Write (TextOutput& out, const WriteSettings& settings) const
    {
        if (settings.m_TableDefinition) 
            WriteDefinition(out, settings);
  
        if (settings.m_Indexes) 
            WriteIndexes(out, settings);

        if (settings.m_Constraints) 
        {
            WriteConstraints(out, settings, 'C');
            
            if (m_TableType != ettIOT)
                WriteConstraints(out, settings, 'P');

            WriteConstraints(out, settings, 'U');
            WriteConstraints(out, settings, 'R');
        }

        if (settings.m_Triggers) 
            WriteTriggers(out, settings);
        
        if (settings.m_Comments) 
            WriteComments(out, settings);
/*
        if (settings.m_bGrants)
            WriteGrants(out, settings);
*/
        return 0;
    }

    const Constraint* Table::FindPrimaryKey () const
    {
        set<string>::const_iterator it(m_setConstraints.begin()),
                                    end(m_setConstraints.end());
        for (it; it != end; it++) 
        {
            Constraint& constraint 
                = GetDictionary().LookupConstraint(Owner().c_str(), it->c_str());
            
            if (constraint.m_strType[0] == 'P')
            {
                return &constraint;
            }
        }

        return 0;
    }

    void Table::WritePrimaryKeyForIOT (TextOutput& out, const WriteSettings& settings) const
    {
        const Constraint* pk = FindPrimaryKey();
        
        if (pk)
            pk->WritePrimaryKeyForIOT(out, settings);
    }

    /// Trigger ////////////////////////////////////////////////////////////////
    // 30.11.2004 bug fix, trigger reverse-engineering fails in OF clause if column name contains "ON_"/"_ON"/"_ON_"
    int Trigger::Write (TextOutput& out, const WriteSettings& settings) const
    {
		int nHeaderLines = 0;

		if (m_strBaseObjectType == "TABLE" || m_strBaseObjectType == "VIEW")
		{
			// TODO: move this class into a separated file
			class TriggerDescriptionAnalyzer : public SyntaxAnalyser
			{
			public:
				TriggerDescriptionAnalyzer () 
					: m_state(READING_TRIGGER_NAME) {}

				virtual void Clear () {}

				virtual void PutToken (const Token& tk)     
				{ 
					// 12.04.2005 bug fix #1181324, (ak) trigger reverse-engineering fails if description contains comments (again)
					if (tk.token == EToken::etEOL || tk.token == EToken::etEOF || tk.token == EToken::etCOMMENT) return;

					switch (m_state)
					{
					case READING_TRIGGER_NAME:
						switch (tk.token)
						{
						case EToken::etBEFORE:
						case EToken::etAFTER:
						case EToken::etINSTEAD:
						case EToken::etFOR:
							m_state = LOOKING_FOR_ON;
							break;
						default:
							m_triggerNameTokens.push_back(tk);
						}
						break;
					case LOOKING_FOR_ON:
						if (tk.token == EToken::etON)
							m_state = READING_TABLE_NAME;
						break;
					case READING_TABLE_NAME:
						switch (m_tableNameTokens.size())
						{
						case 0:
							m_tableNameTokens.push_back(tk);
							break;
						case 1:
							if (tk.token == EToken::etDOT)
								m_tableNameTokens.push_back(tk); 
							else
								m_state = SKIPPING;
							break;
						case 2:
							m_tableNameTokens.push_back(tk); 
							m_state = SKIPPING;
							break;
						}
						break;
					}
				}

				const std::vector<Token> GetTriggerNameTokens () const  { return m_triggerNameTokens; }
				const std::vector<Token> GetTableNameTokens () const    { return m_tableNameTokens; }

			private:
				enum { READING_TRIGGER_NAME, LOOKING_FOR_ON, READING_TABLE_NAME, SKIPPING } m_state;
				std::vector<Token> m_triggerNameTokens; // it might be from 1 to 3 tokens - "schema"."name"
				std::vector<Token> m_tableNameTokens;   // it might be from 1 to 3 tokens - "schema"."name"
			} 
			analyser;

			TokenMapPtr tokenMap(new TokenMap);
			tokenMap->insert(TokenMap::value_type("'"      , EToken::etQUOTE              ));
			tokenMap->insert(TokenMap::value_type("\""     , EToken::etDOUBLE_QUOTE       ));      
			tokenMap->insert(TokenMap::value_type("("      , EToken::etLEFT_ROUND_BRACKET ));
			tokenMap->insert(TokenMap::value_type(")"      , EToken::etRIGHT_ROUND_BRACKET));
			tokenMap->insert(TokenMap::value_type("-"      , EToken::etMINUS              ));   
			tokenMap->insert(TokenMap::value_type("/"      , EToken::etSLASH              ));   
			tokenMap->insert(TokenMap::value_type("*"      , EToken::etSTAR               ));   
			tokenMap->insert(TokenMap::value_type("ON"     , EToken::etON                 ));
			tokenMap->insert(TokenMap::value_type("BEFORE" , EToken::etBEFORE             ));
			tokenMap->insert(TokenMap::value_type("AFTER"  , EToken::etAFTER              ));
			tokenMap->insert(TokenMap::value_type("INSTEAD", EToken::etINSTEAD            ));
			tokenMap->insert(TokenMap::value_type("."      , EToken::etDOT                ));
			tokenMap->insert(TokenMap::value_type("FOR"    , EToken::etFOR                )); // for compound

			SimplePlsSqlParser parser(&analyser, tokenMap);
			{
				string buffer;
				istringstream in(m_strDescription.c_str());

                int line = 0;
				for (; getline(in, buffer); line++)
					parser.PutLine(line, buffer.c_str(), buffer.length());

				parser.PutEOF(line);
			}

			const std::vector<Token>& triggerNameTokens = analyser.GetTriggerNameTokens();
			_CHECK_AND_THROW_(triggerNameTokens.size() > 0,// && triggerNameTokens.size() <= 3, 
				"Cannot parse trigger description: cannot extract trigger name!");

			const std::vector<Token>& tableNameTokens  = analyser.GetTableNameTokens();
			_CHECK_AND_THROW_(tableNameTokens.size() > 0,// && tableNameTokens.size() <= 3, 
				"Cannot parse trigger description: cannot extract table name!");

			if (settings.m_GeneratePrompts)
			{
				out.PutIndent();
				out.Put("PROMPT CREATE OR REPLACE TRIGGER ");
				out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName || Owner() != m_strTableOwner);
				out.NewLine();
				nHeaderLines++;
			}

			out.PutIndent();
			out.Put("CREATE OR REPLACE TRIGGER ");
			out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName || Owner() != m_strTableOwner);
			{
				string buffer;
				istringstream in(
					sub_str(m_strDescription, triggerNameTokens.rbegin()->line, triggerNameTokens.rbegin()->endCol(),
							tableNameTokens.begin()->line, tableNameTokens.begin()->begCol())
					);

				for (int line = 0; getline(in, buffer); line++) 
				{
					if (line) 
					{
						out.NewLine();
						nHeaderLines++;
					}
					out.Put(buffer);
				}
			}
			out.PutOwnerAndName(m_strTableOwner, m_strTableName, settings.m_ShemaName);
			{
				string buffer;
				istringstream in(
					sub_str(m_strDescription, tableNameTokens.rbegin()->line, tableNameTokens.rbegin()->endCol())
					);

				while (getline(in, buffer)) 
				{
					out.PutLine(buffer);
					nHeaderLines++;
				}
			}


			if (!m_strWhenClause.empty()) 
			{
				out.Put("WHEN (");
				out.Put(m_strWhenClause);
				out.PutLine(")");
				nHeaderLines += count_lines(m_strWhenClause.c_str()) + 1;
			}
	        
			if (m_strActionType == "CALL") 
			{
				out.Put("CALL ");
			}

			write_text_block(out, m_strTriggerBody,
							settings.m_SQLPlusCompatibility, false);

			out.PutLine("/");
			out.NewLine();

		}
		else // DDL, Schema and DATABASE triggers
		{
			if (settings.m_GeneratePrompts)
			{
				out.PutIndent();
				out.Put("PROMPT CREATE OR REPLACE TRIGGER ");
				out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName || Owner() != m_strTableOwner);
				out.NewLine();
				nHeaderLines++;
			}

			out.PutIndent();
			out.Put("CREATE OR REPLACE TRIGGER ");
			{
				string buffer;
				istringstream in(m_strDescription);
				while (getline(in, buffer)) 
				{
					out.PutLine(buffer);
					nHeaderLines++;
				}
			}

			if (!m_strWhenClause.empty()) 
			{
				out.Put("WHEN (");
				out.Put(m_strWhenClause);
				out.PutLine(")");
				nHeaderLines += count_lines(m_strWhenClause.c_str()) + 1;
			}
	        
			if (m_strActionType == "CALL") 
			{
				out.Put("CALL ");
			}

			write_text_block(out, m_strTriggerBody,
							settings.m_SQLPlusCompatibility, false);

			out.PutLine("/");
			out.NewLine();
		}

		return nHeaderLines;
    }

    /// View ////////////////////////////////////////////////////////////////

    void View::WriteConstraints (TextOutput& out, const WriteSettings& settings, char chType) const
    {
        set<string>::const_iterator it(m_setConstraints.begin()),
                                    end(m_setConstraints.end());
        ConstraintVector vector;

        for (it; it != end; it++) 
        {
            Constraint& constraint = GetDictionary().LookupConstraint(Owner().c_str(), 
                                                                   it->c_str());
            if (chType == constraint.m_strType[0]
            && !constraint.IsNotNullCheck())
              vector.push_back(&constraint);
        }
        stable_sort(vector.begin(), vector.end(), least_constaint);

        ConstraintVectorIter vecIt(vector.begin()), vecEndIt(vector.end());

        for (; vecIt != vecEndIt; vecIt++) 
            if (*vecIt)
                (*vecIt)->Write(out, settings);
    }

    void View::WriteTriggers (TextOutput& out, const WriteSettings& settings) const
    {
        set<string>::const_iterator it(m_setTriggers.begin()),
                                    end(m_setTriggers.end());

        for (it; it != end; it++)
            GetDictionary().LookupTrigger(it->c_str()).Write(out, settings);
    }

    void View::WriteComments (TextOutput& out, const WriteSettings& settings) const
    {
        if (!m_strComments.empty()) 
        {
            out.PutIndent();
            out.Put("COMMENT ON TABLE ");
            out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
            out.Put(" IS ");
            out.WriteSQLString(m_strComments);
            out.Put(settings.m_EndOfShortStatement);
            out.NewLine();
            out.NewLine();
        }

        map<int,string>::const_iterator it(m_Columns.begin()),
                                        end(m_Columns.end());

        for (int i(0); it != end; it++, i++) 
        {
            map<int,string>::const_iterator comIt = m_mapColComments.find(i);

            if (comIt != m_mapColComments.end()) 
            {
                out.PutIndent();
                out.Put("COMMENT ON COLUMN ");
                out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
                out.Put(".");
                out.SafeWriteDBName(it->second);
                out.Put(" IS ");
                out.WriteSQLString((*comIt).second);
                out.Put(settings.m_EndOfShortStatement);
                out.NewLine();
            }
        }
        if (m_mapColComments.size())
            out.NewLine();
    }

    int View::Write (TextOutput& out, const WriteSettings& settings) const
    {
        int nHeaderLines = 0;

        if (settings.m_GeneratePrompts)
        {
            out.PutIndent();
            out.Put("PROMPT CREATE OR REPLACE VIEW ");
            out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
            out.NewLine();
            nHeaderLines++;
        }

        if (!settings.m_ViewWithTriggers
        && m_setTriggers.size()) 
        {
            out.PutLine("PROMPT This view has instead triggers");
            nHeaderLines++;
        }
        
        out.PutIndent();
        out.Put("CREATE OR REPLACE");
        if (settings.m_ViewWithForce) out.Put(" FORCE");
        
        if (settings.m_SQLPlusCompatibility) 
        {
            out.Put(" ");
        }
        else 
        {
            nHeaderLines++;
            out.NewLine();
            out.PutIndent();
        }
        
        out.Put("VIEW ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
        out.Put(" (");

        if (settings.m_CommentsAfterColumn
        && !m_strComments.empty()) 
        {
            out.Put(" -- ");
            out.Put(m_strComments);
        }
        out.NewLine();
        nHeaderLines++;

        int nMaxColLength = 0;
        int nSize = m_Columns.size();

        map<int,string>::const_iterator it(m_Columns.begin()),
                                        end(m_Columns.end());
        for (; it != end; it++)
            nMaxColLength = max(nMaxColLength, static_cast<int>(it->second.size()));

        nMaxColLength += 2;
        nMaxColLength = max(nMaxColLength, settings.m_CommentsPos);

        out.MoveIndent(2);
        it = m_Columns.begin();
        for (int i = 0; it != end; it++, i++) 
        {
            out.PutIndent();
            int nPos = out.GetPosition();
            out.SafeWriteDBName(it->second);

            if (i < (nSize - 1)) out.Put(",");

            if (settings.m_CommentsAfterColumn) 
            {
                map<int,string>::const_iterator comIt = m_mapColComments.find(i);

                if (comIt != m_mapColComments.end()) 
                {
                    int j = out.GetPosition() - nPos;
                    while (j++ < nMaxColLength)
                        out.Put(" ");
                    out.Put("-- ");
                    out.Put((*comIt).second);
                }
            }
            out.NewLine();
            nHeaderLines++;
        }

        out.MoveIndent(-2);
        out.PutLine(") AS");
        nHeaderLines++;

        write_text_block(out, m_strText,
                         settings.m_SQLPlusCompatibility, settings.m_SQLPlusCompatibility);
/*        
        if (!settings.m_SQLPlusCompatibility)
            out.PutLine(m_strText.c_str(), static_cast<int>(skip_back_space(m_strText)));
        else {
            istrstream i(m_strText.c_str(), m_strText.size());
            string buffer;

            while (getline(i, buffer, '\n')) 
            {
                int len = static_cast<int>(skip_back_space(buffer));
                if (len) out.PutLine(buffer.c_str(), len);
            }
        }
*/
        if (!m_strViewConstraint.empty())
        {
            out.MoveIndent(1);
            out.PutIndent();
            out.Put("CONSTRAINT ");
            out.SafeWriteDBName(Name());
            out.NewLine();
            out.MoveIndent(-1);
        }

        out.PutLine("/");
        out.NewLine();

        if (settings.m_Constraints) 
        {
            WriteConstraints(out, settings, 'C');
            WriteConstraints(out, settings, 'P');
            WriteConstraints(out, settings, 'U');
            WriteConstraints(out, settings, 'R');
        }

        if (settings.m_ViewWithTriggers) 
            WriteTriggers(out, settings);
        
        if (settings.m_Comments)         
            WriteComments(out, settings);
/*        
        if (settings.m_bGrants)
            WriteGrants(out, settings);
*/
        return nHeaderLines;
    }

    /// Sequence ////////////////////////////////////////////////////////////////

    Sequence::Sequence (Dictionary& dictionary) 
    : DbObject(dictionary) 
    {
        m_bCycleFlag =
        m_bOrderFlag = false;
    }

    int Sequence::Write (TextOutput& out, const WriteSettings& settings) const
    {
        if (settings.m_GeneratePrompts)
        {
            out.PutIndent();
            out.Put("PROMPT CREATE SEQUENCE ");
            out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
            out.NewLine();
        }

        out.PutIndent();
        out.Put("CREATE");
        
        if (settings.m_SQLPlusCompatibility) 
        {
            out.Put(" ");
        }
        else 
        {
            out.NewLine();
            out.PutIndent();
        }

        out.Put("SEQUENCE ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
        out.NewLine();

        out.MoveIndent(2);

        out.PutIndent();
        out.Put("MINVALUE ");
        out.Put(m_strMinValue);
        out.NewLine();

        out.PutIndent();
        out.Put("MAXVALUE ");
        out.Put(m_strMaxValue);
        out.NewLine();

        out.PutIndent();
        out.Put("INCREMENT BY ");
        out.Put(m_strIncrementBy);
        out.NewLine();

        if (settings.m_SequnceWithStart) 
        {
            out.PutIndent();
            out.Put("START WITH ");
            out.Put(m_strLastNumber);
            out.NewLine();
        }

        out.PutIndent();
        out.Put(m_bCycleFlag ? "CYCLE" : "NOCYCLE");
        out.NewLine();

        out.PutIndent();
        out.Put(m_bOrderFlag ? "ORDER" : "NOORDER");
        out.NewLine();

        out.PutIndent();
        if (m_strCacheSize.compare("0")) 
        {
            out.Put("CACHE ");
            out.Put(m_strCacheSize);
        } else {
            out.Put("NOCACHE");
        }
        out.NewLine();

        out.MoveIndent(-2);
        out.PutLine("/");
        out.NewLine();
/*
        if (settings.m_bGrants)
            WriteGrants(out, settings);
*/
        return 0;
    }

    string Sequence::GetIdentityOptions (const WriteSettings& settings) const
    {
        string buff;

        if (m_strMinValue != "1")
            buff += "MINVALUE " + m_strMinValue;

        if (m_strMaxValue != "9999999999999999999999999999")
        {
            if (!buff.empty()) buff += ' ';
            buff += "MAXVALUE " + m_strMaxValue;
        }

        if (m_strIncrementBy != "1")
        {
            if (!buff.empty()) buff += ' ';
            buff += "INCREMENT BY " + m_strIncrementBy;
        }

        if (settings.m_SequnceWithStart) 
        {
            if (m_strLastNumber != "1")
            {
                if (!buff.empty()) buff += ' ';
                buff += "START WITH " + m_strLastNumber;
            }
        }

        if (m_bCycleFlag)
        {
            if (!buff.empty()) buff += ' ';
            buff += "CYCLE";
        }

        if (m_bOrderFlag)
        {
            if (!buff.empty()) buff += ' ';
            buff += "ORDER";
        }

        if (m_strCacheSize == "0") 
        {
            if (!buff.empty()) buff += ' ';
            buff += "NOCACHE";
        }
        else if (m_strCacheSize != "20") 
        {
            if (!buff.empty()) buff += ' ';
            buff += "CACHE " + m_strCacheSize;
        }

        return buff;
    }


    /// PlsCode ////////////////////////////////////////////////////////////////

    int PlsCode::Write (TextOutput& out, const WriteSettings& settings) const
    {
        int nHeaderLines = 0;
        if (settings.m_GeneratePrompts)
        {
            out.PutIndent();
            out.Put("PROMPT CREATE OR REPLACE ");
            out.Put(m_strType);
            out.Put(" ");
            out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
            out.NewLine();
            nHeaderLines++;
        }

        out.PutIndent();
        out.Put("CREATE OR REPLACE");

        if (settings.m_SQLPlusCompatibility) 
        {
            out.Put(" ");
        }
        else 
        {
            out.NewLine();
            out.PutIndent();
            nHeaderLines++;
        }

        int nLen;
        const char* pszText = m_strText.c_str();
        pszText += skip_space_and_comments(pszText);
        {
            const std::string_view word = get_word_SP(pszText);
            pszText = word.data();
            nLen = static_cast<int>(word.size());
        }

        if (strnicmp(m_strType.c_str(), pszText, m_strType.size()))
        {
            int nFirst = nLen;
            const char* pszFirst = pszText;
            pszText += skip_space_and_comments(pszText + nLen) + nLen;

            const std::string_view second = get_word_SP(pszText);
            const char* pszSecond = second.data();
            const int nSecond = static_cast<int>(second.size());

            if (!(m_strType == "PACKAGE BODY" || m_strType == "TYPE BODY")
            || !(!strnicmp("PACKAGE", pszFirst, sizeof("PACKAGE") - 1) 
                 || !strnicmp("TYPE", pszFirst, sizeof("TYPE") - 1))
            || strnicmp("BODY", pszSecond, sizeof("BODY") - 1))
            {
                _CHECK_AND_THROW_(0, "Loading Error: a body header is invalid!");
            }

            nLen = pszSecond + nSecond - pszFirst;
            out.Put(pszFirst, nLen);
            pszText = pszSecond + nSecond;
        }
        else
        {
            out.Put(pszText, m_strType.size());
            pszText += m_strType.size();
        }

        out.Put(" ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
/*
        out.Put(" ");
*/
        pszText += skip_db_name(pszText);
/*
        out.PutLine(pszText, skip_back_space(pszText, strlen(pszText)));
*/
        write_text_block(out, pszText,
                         settings.m_SQLPlusCompatibility, false);

        out.PutLine("/");
        out.NewLine();
/*
        if (settings.m_bGrants && stricmp(GetTypeStr(), "PACKAGE BODY"))
            WriteGrants(out, settings);
*/
        return nHeaderLines;
    }

    /// Type ///////////////////////////////////////////////////////////////////

    void Type::WriteAsIncopmlete (TextOutput& out, const WriteSettings& settings) const
    {
        bool parseError = false;

        const char* pszBuff = m_strText.c_str();
        pszBuff += skip_space_and_comments(pszBuff);
        parseError |= !strnicmp(pszBuff, "TYPE", sizeof("TYPE")-1) ? false : true;
        pszBuff += sizeof("TYPE")-1;
        parseError |= isspace(*pszBuff) ? false : true;
        pszBuff += skip_space_and_comments(pszBuff);
        pszBuff += skip_db_name(pszBuff);
        parseError |= isspace(*pszBuff) ? false : true;
        pszBuff += skip_space_and_comments(pszBuff);
        parseError |= 
            (!strnicmp(pszBuff, "AS", sizeof("AS")-1) || !strnicmp(pszBuff, "IS", sizeof("IS")-1)) ? false : true;
        pszBuff += sizeof("AS")-1;
        parseError |= isspace(*pszBuff) ? false : true;
        pszBuff += skip_space_and_comments(pszBuff);

        _CHECK_AND_THROW_(!parseError, "Type parsing error: invalid header!");

        if (!(!strnicmp(pszBuff, "TABLE", sizeof(pszBuff)-1) && isspace(pszBuff[sizeof("TABLE")-1])))
        {
            out.PutIndent();
            out.Put("CREATE OR REPLACE TYPE ");
            out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
            out.Put(";");
            out.NewLine();
            out.PutLine("/");
        }
    }

    /// PlsCode ////////////////////////////////////////////////////////////////

    int JavaSource::Write (TextOutput& out, const WriteSettings& settings) const
    {
        int nHeaderLines = 0;
        if (settings.m_GeneratePrompts)
        {
            out.PutIndent();
            out.Put("PROMPT CREATE OR REPLACE JAVA SOURCE ");
            out.Put(m_strType);
            out.Put(" ");
            out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
            out.NewLine();
            nHeaderLines++;
        }

        out.PutIndent();
        out.Put("CREATE OR REPLACE AND COMPILE");

        if (settings.m_SQLPlusCompatibility) 
        {
            out.Put(" ");
        }
        else 
        {
            out.NewLine();
            out.PutIndent();
            nHeaderLines++;
        }

        out.Put("JAVA SOURCE NAMED ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
        out.Put(" AS ");
        out.NewLine();

        write_text_block(out, m_strText,
                         settings.m_SQLPlusCompatibility, false);

        out.PutLine("/");
        out.NewLine();

        return nHeaderLines;
    }

    /// Synonym ////////////////////////////////////////////////////////////////

    int Synonym::Write (TextOutput& out, const WriteSettings& settings) const
    {
        // 16.11.2003 bug fix, missing public keyword for public synonyms
        if (Owner() == "PUBLIC")
        {
            if (settings.m_GeneratePrompts)
            {
                out.PutIndent();
                out.Put("PROMPT CREATE PUBLIC SYNONYM ");
                out.SafeWriteDBName(Name());
                out.NewLine();
            }

            out.PutIndent();
            out.Put("CREATE PUBLIC SYNONYM ");
            out.SafeWriteDBName(Name());
        }
        else
        {
            if (settings.m_GeneratePrompts)
            {
                out.PutIndent();
                out.Put("PROMPT CREATE SYNONYM ");
                out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
                out.NewLine();
            }

            out.PutIndent();
            out.Put("CREATE SYNONYM ");
            out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
        }

        out.Put(" FOR ");
        out.PutOwnerAndName(m_strRefOwner, m_strRefName, settings.m_ShemaName || Owner() != m_strRefOwner);
        if (!m_strRefDBLink.empty()) 
        {
            out.Put("@");
            out.SafeWriteDBName(m_strRefDBLink);
        }
        out.Put(settings.m_EndOfShortStatement);
        out.NewLine();

        return 0;
    }

    /// Cluster /////////////////////////////////////////////////////////////

    Cluster::Cluster (Dictionary& dictionary) 
    : DbObject(dictionary) 
    {
        m_bIsHash =
        m_bCache  = false;
    }

    int Cluster::Write (TextOutput& out, const WriteSettings& settings) const
    {
        if (settings.m_GeneratePrompts)
        {
            out.PutIndent();
            out.Put("PROMPT CREATE CLUSTER ");
            out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
            out.NewLine();
        }

        out.PutIndent();
        out.Put("CREATE");

        if (settings.m_SQLPlusCompatibility) 
        {
            out.Put(" ");
        }
        else 
        {
            out.NewLine();
            out.PutIndent();
        }

        out.Put("CLUSTER ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
        out.Put(" (");
        out.NewLine();

        out.MoveIndent(2);

        ColContainer::const_iterator 
            it(m_Columns.begin()), 
            end(m_Columns.end());

        string type;

        for (int i = m_Columns.size() - 1; it != end; it++, i--) 
        {
            const Column& column = *it->second.get();

            out.PutIndent();
            out.SafeWriteDBName(column.m_strColumnName);
            out.Put(" ");
            column.GetSpecString(type, settings);
            out.Put(type);
            //out.Put(column.m_bNullable ? " NULL" : " NOT NULL");
            if (i) out.Put(",");
            out.NewLine();
        }
        out.MoveIndent(-2);
        out.PutLine(")");
        out.MoveIndent(2);
        
        if (!m_strSize.empty()) 
        {
            out.PutIndent();
            out.Put("SIZE ");
            out.Put(m_strSize);
            out.NewLine();
        }
        
        if (m_bIsHash) 
        {
            out.PutIndent();
            out.Put("HASHKEYS ");
            out.Put(m_strHashKeys);
            out.NewLine();

            if (!m_strHashExpression.empty()) 
            {
                out.PutIndent();
                out.Put("HASH IS ");
                out.Put(m_strHashExpression);
                out.NewLine();
            }
        }

        TableStorage defStorage;
        defStorage = BuildDefault(*this, m_strTablespaceName.GetValue());
        defStorage.m_nIniTrans.SetDefault(2);

        WriteStorage(out, defStorage, settings);

        if (m_bCache) out.PutLine("CACHE");

        out.MoveIndent(-2);
        out.PutLine("/");
        out.NewLine();

        // write indexes
        {
            set<string>::const_iterator it(m_setIndexes.begin()),
                                        end(m_setIndexes.end());
            for (it; it != end; it++)
                GetDictionary().LookupIndex(it->c_str()).Write(out, settings);
        }

        return 0;
    }


    /// DATABASE LINK object ////////////////////////////////////////////////
    
    int DBLink::Write (TextOutput& out, const WriteSettings& settings) const
    {
        if (settings.m_GeneratePrompts)
        {
            out.PutIndent();
            if (Owner() == "PUBLIC")
                out.Put("PROMPT CREATE PUBLIC DATABASE LINK ");
            else
                out.Put("PROMPT CREATE DATABASE LINK ");
            out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
            out.NewLine();
        }

        out.PutIndent();

        // 10.11.2003 bug fix, missing public keyword for public database links
        if (Owner() == "PUBLIC")
            out.Put("CREATE PUBLIC DATABASE LINK ");
        else
            out.Put("CREATE DATABASE LINK ");

        out.SafeWriteDBName(Name()); // don't have owner

        if (!m_strUser.empty() || !m_strHost.empty()) 
        {
            out.NewLine();
            out.MoveIndent(2);
            out.PutIndent();
            if (!m_strUser.empty())
            {
                out.Put("CONNECT TO ");
                out.SafeWriteDBName(m_strUser);
                out.Put(" IDENTIFIED BY ");
                if (!m_strPassword.empty())
                    out.Put( m_strPassword);
                else
                    out.Put("\'NOT ACCESSIBLE\'");
            }
            if (!m_strHost.empty())
            {
                out.Put(" USING \'"); 
                out.Put(m_strHost);    
                out.Put("\'"); 
                out.MoveIndent(-2);
            }
        }
        out.Put(settings.m_EndOfShortStatement);
        out.NewLine();
        out.NewLine();

        return 0;
    }

    /// SNAPSHOT LOG object /////////////////////////////////////////////////

    int SnapshotLog::Write (TextOutput& out, const WriteSettings& settings) const
    {
        if (settings.m_GeneratePrompts)
        {
            out.PutIndent();
            out.Put("PROMPT CREATE SNAPSHOT LOG ON ");
            out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
            out.NewLine();
        }

        out.PutIndent();
        out.Put("CREATE");
        
        if (settings.m_SQLPlusCompatibility) 
        {
            out.Put(" ");
        }
        else 
        {
            out.NewLine();
            out.PutIndent();
        }

        out.Put("SNAPSHOT LOG ON ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
        out.NewLine();

        out.MoveIndent(2);

        TableStorage defStorage;
        defStorage = BuildDefault(*this, m_strTablespaceName.GetValue());
        WriteStorage(out, defStorage, settings);

        if (settings.m_StorageSubstitutedClause)
            write_substituted_clause(out, Name());

        out.MoveIndent(-2);

        out.PutLine("/");
        out.NewLine();

        return 0;
    }

    /// SNAPSHOT object /////////////////////////////////////////////////////

    int Snapshot::Write (TextOutput& out, const WriteSettings& settings) const
    {
        if (settings.m_GeneratePrompts)
        {
            out.PutIndent();
            out.Put("PROMPT CREATE SNAPSHOT ");
            out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);
            out.NewLine();
        }

        out.PutIndent();
        out.Put("CREATE");
        
        if (settings.m_SQLPlusCompatibility) 
        {
            out.Put(" ");
        }
        else 
        {
            out.NewLine();
            out.PutIndent();
        }

        out.Put("SNAPSHOT ");
        out.PutOwnerAndName(Owner(), Name(), settings.m_ShemaName);

        if (settings.m_CommentsAfterColumn
        && !m_strComments.empty()) 
        {
            out.Put(" -- ");
            out.Put(m_strComments);
        }
        out.NewLine();


        out.MoveIndent(2);

        if (m_strClusterName.empty())
        {
            TableStorage defStorage;
            defStorage = BuildDefault(*this, m_strTablespaceName.GetValue());
            WriteStorage(out, defStorage, settings);

            if (settings.m_StorageSubstitutedClause)
                write_substituted_clause(out, Name());
        }
        else 
        {
            out.PutIndent();
            out.Put("CLUSTER ");
            out.SafeWriteDBName(m_strClusterName);
            out.Put(" (");
            out.NewLine();

            out.WriteColumns(m_clusterColumns, 2);

            out.PutLine(")");
        }

        out.MoveIndent(-2);

        //TODO: implement USING INDEX for snapshots

        out.PutLine("REFRESH");
        
        out.MoveIndent(2);
        out.PutIndent();
        out.Put(m_strRefreshType);

        if (!m_strStartWith.empty())
        {
            out.Put(" START WITH ");
            out.Put(m_strStartWith);
        }

        if (!m_strNextTime.empty())
        {
            out.Put(" NEXT ");
            out.Put(m_strNextTime);
        }

        out.MoveIndent(-2);


        out.PutLine("AS");
        write_text_block(out, m_strQuery,
                         settings.m_SQLPlusCompatibility, settings.m_SQLPlusCompatibility);

        out.PutLine("/");
        out.NewLine();

        //TODO: implement WriteComments for snapshots

        return 0;
    }

}// END namespace OraMetaDict
