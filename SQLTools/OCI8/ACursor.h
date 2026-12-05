/* 
	SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2020 Aleksey Kochetov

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
// 16.12.2004 (Ken Clubok) Add IsStringField method, to support CSV prefix option
// 03.01.2005 (ak) Inverse logic: if a field is not number and datetime, it is a plain text
// 07.02.2005 (Ken Clubok) R1105003: Bind variables

#pragma once
#include "OCI8/Statement.h"
#include "OCI8/Datatypes.h"
#include "SqlValues/SqlFormat.h"

namespace OCI8
{
    using namespace std;
	using std::shared_ptr;

#define OCI8_DECLARE_PROPERTY(T,N) \
    protected: \
        T m_##N; \
    public: \
        const T& Get##N () const { return m_##N; }; \
        void  Set##N (const T& val) { m_##N = val; }

///////////////////////////////////////////////////////////////////////////////
// AutoCursor - auto cursor
///////////////////////////////////////////////////////////////////////////////

class AutoCursor : protected Statement
{
public:
    AutoCursor (Connect&, const char* sttm, int prefetch = 100, int strLimit = 4000, int blobHexRowLength = 32);
    AutoCursor (Connect&, int prefetch = 100, int strLimit = 4000, int blobHexRowLength = 32);

    ~AutoCursor ();

    void Attach (RefCursorVariable&);

    using Statement::IsOpen;
    using Statement::Close;
	
    using Statement::Prepare;
    void Execute ();
    bool Fetch ();
	void Bind (Variable*, const string&);

    int GetFieldCount() const;
    const string& GetFieldName (int) const;

    void GetString (int, string&) const;

    // Stage 2 (plan §4.1): typed access to the current row. GetValue writes the cell into the
    // grid arena and returns its payload offset (NullOffset == NULL); GetFieldKind reports the
    // kind a column will produce, which is known before the first row is fetched.
    SqlValues::SqlArena::CellOffset GetValue (int, SqlValues::SqlArena&) const;
    SqlValues::SqlValueKind         GetFieldKind (int) const;

    // The fractional seconds precision OCI describes for a TIMESTAMP column (6 for a TIMESTAMP(6)),
    // which a bare FF writes; nine digits for every other column.
    SqlValues::FractionalPrecision  GetFieldPrecision (int) const;

    //bool IsGood (int) const;
    bool IsNull (int) const;
    //bool IsTruncated (int) const;

    using Statement::GetConnect;
    using Statement::GetType;
    using Statement::GetRowCount;
    using Statement::GetSQLFunctionCode;
    using Statement::GetSQLFunctionDescription;
    using Statement::PossibleCompilationErrors;
    using Statement::GetParseErrorOffset;
    using Statement::GetText;
    using Statement::EnableAutocommit;
    using Statement::IsStateInitialized;
    using Statement::IsStateExecuted;
    using Statement::IsStateEndOfFetch;

    OCI8_DECLARE_PROPERTY(string, NumberFormat     );
    OCI8_DECLARE_PROPERTY(string, DateFormat       );
    OCI8_DECLARE_PROPERTY(string, TimeFormat       );
    OCI8_DECLARE_PROPERTY(string, TimestampFormat  );
    OCI8_DECLARE_PROPERTY(string, TimestampTzFormat);

    OCI8_DECLARE_PROPERTY(string, StringNull);
    OCI8_DECLARE_PROPERTY(int,    IntNull   );
    OCI8_DECLARE_PROPERTY(double, DoubleNull);
    
    OCI8_DECLARE_PROPERTY(int, StringLimit);
    OCI8_DECLARE_PROPERTY(int, BlobHexRowLength);
    OCI8_DECLARE_PROPERTY(bool, SkipLobs);

    OCI8_DECLARE_PROPERTY(double, ExecutionTime);

protected:
    void Define();
    vector<string> m_fieldNames;
    vector<SqlValues::FractionalPrecision> m_fieldPrecisions;
    vector<shared_ptr<Variable> > m_fields;
    map<string, shared_ptr<Variable> > m_boundFields;
    bool m_endOfFetch, m_restore_lda;
private:
    // copy-constraction & assign-operation is not supported
    AutoCursor (const AutoCursor&);
    void operator = (const AutoCursor&);
};

///////////////////////////////////////////////////////////////////////////////

inline
int AutoCursor::GetFieldCount() const
{
    return m_fieldNames.size();
}

inline
const string& AutoCursor::GetFieldName (int col) const
{
    return m_fieldNames.at(col);
}

inline
void AutoCursor::GetString (int col, string& buffstr) const
{  
    m_fields.at(col)->GetString(buffstr, m_StringNull); 
}

// Stage 2 (plan §4.1): the typed value path. The grid worker calls GetValue for every cell; on the
// Stage 5 lazy path no GetString is made at all and SqlValues::SqlFormat renders the display text from
// this payload. GetString survives only behind the eager fallback switch.
inline
SqlValues::SqlArena::CellOffset AutoCursor::GetValue (int col, SqlValues::SqlArena& arena) const
{
    return m_fields.at(col)->GetValue(arena);
}

inline
SqlValues::SqlValueKind AutoCursor::GetFieldKind (int col) const
{
    return m_fields.at(col)->GetKind();
}

inline
SqlValues::FractionalPrecision AutoCursor::GetFieldPrecision (int col) const
{
    return m_fieldPrecisions.at(col);
}



//inline
//bool AutoCursor::IsGood (int col) const
//{  
//    return m_fields.at(col)->IsGood(); 
//}

inline
bool AutoCursor::IsNull (int col) const
{  
    return m_fields.at(col)->IsNull(); 
}

//inline
//bool AutoCursor::IsTruncated (int col) const
//{  
//    return m_fields.at(col)->IsTruncated(); 
//}

///////////////////////////////////////////////////////////////////////////////
};