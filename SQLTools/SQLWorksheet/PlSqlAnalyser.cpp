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

// 13.12.2004 bug fix, '/' might be recognized as a statement separator at any position
// 13.03.2005 (ak) R1105003: Bind variables
// 20.03.2005 (ak) bug fix, unnecessary bug report on statement, like this "select * from dual;;"
// 28.09.2006 (ak) bXXXXXXX: EXEC does not support bind variables
// 2017-12-03 added support for 12c WITH FUNCTION/PROCEDURE queries

#include "stdafx.h"
#include <sstream>
#include <assert.h>
#include "PlSqlAnalyser.h"

/*
TODO:
    - add m_lostSqlType, reduce calls of findMatch
    - fix syntax analyzer
    - remove EToken tokens[RECOGNITION_LENGTH] = { EToken::etNONE
*/

    // tokens for pl/sql, probably it can be reduced
	static struct
    {
		EToken token;
		const char* keyword;
	}
    g_plsqlTokens[] =
    {
		EToken::etDECLARE,				"DECLARE",
		EToken::etFUNCTION,				"FUNCTION",
		EToken::etPROCEDURE,			"PROCEDURE",
		EToken::etPACKAGE,				"PACKAGE",
		EToken::etBODY,					"BODY",
		EToken::etBEGIN,				"BEGIN",
		EToken::etEXCEPTION,			"EXCEPTION",
		EToken::etEND,					"END",
		EToken::etIF,					"IF",
		EToken::etTHEN,					"THEN",
		EToken::etELSE,					"ELSE",
		EToken::etELSIF,				"ELSIF",
		EToken::etFOR,					"FOR",
		EToken::etWHILE,				"WHILE",
		EToken::etLOOP,					"LOOP",
		EToken::etEXIT,					"EXIT",
		EToken::etIS,					"IS",
		EToken::etAS,					"AS",
		EToken::etSEMICOLON,			";",
		EToken::etQUOTE,				"'",
		EToken::etDOUBLE_QUOTE,			"\"",
		EToken::etLEFT_ROUND_BRACKET,	"(",
		EToken::etRIGHT_ROUND_BRACKET,	")",
		EToken::etMINUS,				"-",
		EToken::etSLASH,				"/",
		EToken::etSTAR,					"*",
		EToken::etSELECT,				"SELECT",
		EToken::etINSERT,				"INSERT",
		EToken::etUPDATE,				"UPDATE",
		EToken::etDELETE,				"DELETE",
		EToken::etALTER,				"ALTER",
		EToken::etANALYZE,				"ANALYZE",
		EToken::etCREATE,				"CREATE",
		EToken::etDROP,					"DROP",
		EToken::etFROM,					"FROM",
		EToken::etWHERE,				"WHERE",
		EToken::etSET,					"SET",
		EToken::etOPEN,                 "OPEN",
        EToken::etLANGUAGE,             "LANGUAGE",
        EToken::etLESS,                 "<",
        EToken::etGREATER,              ">",
        EToken::etTRIGGER,              "TRIGGER",
        EToken::etTYPE,                 "TYPE",
        EToken::etOR,                   "OR",
        EToken::etREPLACE,              "REPLACE",
        EToken::etDOT,                  ".",
        EToken::etCOLON,			    ":",
        EToken::etEQUAL,                "=",
        EToken::etCOMPOUND,             "COMPOUND",
        EToken::etJAVA,                 "JAVA",
        EToken::etSOURCE,               "SOURCE",
        EToken::etAND,                  "AND",
        EToken::etCOMPILE,              "COMPILE",
        EToken::etNAMED,                "NAMED",
        EToken::etWITH,                 "WITH",
	};


TokenMapPtr PlSqlAnalyser::getTokenMap ()
{
    TokenMapPtr map(new TokenMap);
	for (int i(0); i < sizeof(g_plsqlTokens)/sizeof(g_plsqlTokens[0]); i++)
		map->insert(TokenMap::value_type(g_plsqlTokens[i].keyword, g_plsqlTokens[i].token));
    return map;
}

    const int RECOGNITION_LENGTH = 9;

    struct PlSqlAnalyser::RecognitionSeq
    {
        PlSqlAnalyser::ESQLType sqlType;
        unsigned int length;
        EToken tokens[RECOGNITION_LENGTH];
    }
    PlSqlAnalyser::g_recognitionSeq[] =
    {
        { WITH_QUERY_12C, 2,   EToken::etWITH,     EToken::etPROCEDURE,                                              },
        { WITH_QUERY_12C, 2,   EToken::etWITH,     EToken::etFUNCTION,                                               },
        { BLOCK,          2,   EToken::etLESS,     EToken::etLESS,                                                   },
        { BLOCK,          1,   EToken::etDECLARE,                                                            },
        { BLOCK,          1,   EToken::etBEGIN,                                                              },
        { FUNCTION,       2,   EToken::etCREATE,   EToken::etFUNCTION,                                               },
        { PACKAGE_BODY,   3,   EToken::etCREATE,   EToken::etPACKAGE,     EToken::etBODY,                                    },
        { PACKAGE,        2,   EToken::etCREATE,   EToken::etPACKAGE,                                                },
        { PROCEDURE,      2,   EToken::etCREATE,   EToken::etPROCEDURE,                                              },
        { TRIGGER,        2,   EToken::etCREATE,   EToken::etTRIGGER,                                                },
        { TYPE_BODY,      3,   EToken::etCREATE,   EToken::etTYPE,        EToken::etBODY,                                    },
        { TYPE,           2,   EToken::etCREATE,   EToken::etTYPE,                                                   },
        { FUNCTION,       4,   EToken::etCREATE,   EToken::etOR,          EToken::etREPLACE,   EToken::etFUNCTION,                   },
        { PACKAGE_BODY,   5,   EToken::etCREATE,   EToken::etOR,          EToken::etREPLACE,   EToken::etPACKAGE,     EToken::etBODY,        },
        { PACKAGE,        4,   EToken::etCREATE,   EToken::etOR,          EToken::etREPLACE,   EToken::etPACKAGE,                    },
        { PROCEDURE,      4,   EToken::etCREATE,   EToken::etOR,          EToken::etREPLACE,   EToken::etPROCEDURE,                  },
        { TRIGGER,        4,   EToken::etCREATE,   EToken::etOR,          EToken::etREPLACE,   EToken::etTRIGGER,                    },
        { TYPE_BODY,      5,   EToken::etCREATE,   EToken::etOR,          EToken::etREPLACE,   EToken::etTYPE,        EToken::etBODY,        },
        { TYPE,           4,   EToken::etCREATE,   EToken::etOR,          EToken::etREPLACE,   EToken::etTYPE,                       },

        { JAVA_SOURCE,    8,   EToken::etCREATE,   EToken::etOR,          EToken::etREPLACE,   EToken::etAND,    EToken::etCOMPILE,   EToken::etJAVA,    EToken::etSOURCE,   EToken::etNAMED,     },
        { JAVA_SOURCE,    6,   EToken::etCREATE,   EToken::etOR,          EToken::etREPLACE,   EToken::etJAVA,   EToken::etSOURCE,    EToken::etNAMED,                            },
        { JAVA_SOURCE,    6,   EToken::etCREATE,   EToken::etAND,         EToken::etCOMPILE,   EToken::etJAVA,   EToken::etSOURCE,    EToken::etNAMED,                            },
        { JAVA_SOURCE,    4,   EToken::etCREATE,   EToken::etJAVA,        EToken::etSOURCE,    EToken::etNAMED,                                                   },

        { JAVA,           6,   EToken::etCREATE,   EToken::etOR,          EToken::etREPLACE,   EToken::etAND,    EToken::etCOMPILE,   EToken::etJAVA,     },
        { JAVA,           4,   EToken::etCREATE,   EToken::etOR,          EToken::etREPLACE,   EToken::etJAVA,                            },
        { JAVA,           4,   EToken::etCREATE,   EToken::etAND,         EToken::etCOMPILE,   EToken::etJAVA,                            },
        { JAVA,           2,   EToken::etCREATE,   EToken::etJAVA,                                                        },
    };

PlSqlAnalyser::PlSqlAnalyser ()
: m_state(TYPE_RECOGNITION), m_sqlType(SQL)
{
#ifdef _DEBUG
    unsigned int i = 0;
    for (; i < sizeof(g_recognitionSeq)/sizeof(g_recognitionSeq[0]); ++i)
    {
        unsigned int j = 0;
        for (; j < sizeof(g_recognitionSeq[0].tokens)/sizeof(g_recognitionSeq[0].tokens[0]); ++j)
        {
            if (g_recognitionSeq[i].tokens[j] == 0)
                break;
        }

        ASSERT(g_recognitionSeq[i].length == j);
    }
#endif
}

void PlSqlAnalyser::Clear ()
{
    m_sqlType = SQL;
    m_state = TYPE_RECOGNITION;
    m_tokens.clear();
    m_bindVarTokens.clear();
    m_nameTokens[0] = Token();
    m_nameTokens[1] = Token();
    m_lastToken = Token();
}

const char* PlSqlAnalyser::GetSqlType () const
{
    switch (m_sqlType)
    {
    case SQL:          return "SQL";
    case WITH_QUERY_12C: return "WITH_QUERY_12C";
    case BLOCK:        return "BLOCK";
    case FUNCTION:     return "FUNCTION";
    case PROCEDURE:    return "PROCEDURE";
    case PACKAGE:      return "PACKAGE";
    case PACKAGE_BODY: return "PACKAGE BODY";
    case TRIGGER:      return "TRIGGER";
    case TYPE:         return "TYPE";
    case TYPE_BODY:    return "TYPE BODY";
    case JAVA:         return "JAVA";
    case JAVA_SOURCE:  return "JAVA SOURCE";
    }
    assert(0);
    return "SQL";
}

bool PlSqlAnalyser::mustHaveClosingSemicolon () const
{
    switch (m_sqlType)
    {
    case SQL:
    case WITH_QUERY_12C:
    case JAVA:
    case JAVA_SOURCE:
        return false;
    case BLOCK:
    case FUNCTION:
    case PROCEDURE:
    case PACKAGE:
    case PACKAGE_BODY:
    case TRIGGER:
    case TYPE:
    case TYPE_BODY:
        return true;
    }
    assert(0);
    return false;
}

bool PlSqlAnalyser::mayHaveCompilationErrors () const
{
    switch (m_sqlType)
    {
    case SQL:
    case WITH_QUERY_12C:
    case BLOCK:
        return false;
    case FUNCTION:
    case PROCEDURE:
    case PACKAGE:
    case PACKAGE_BODY:
    case TRIGGER:
    case TYPE:
    case TYPE_BODY:
    case JAVA:
    case JAVA_SOURCE:
        return true;
    }
    assert(0);
    return false;
}

bool PlSqlAnalyser::GetNameTokens (Token& owner, Token& name) const
{
    if (m_nameTokens[1].token != EToken::etNONE)
    {
        owner = m_nameTokens[0];
        name  = m_nameTokens[1];
        return true;
    }
    else if (m_nameTokens[0].token != EToken::etNONE)
    {
        name  = m_nameTokens[0];
        return true;
    }
    return false;
}

Token PlSqlAnalyser::GetCompilationErrorBaseToken () const
{
    std::vector<Token>::const_reverse_iterator it = m_tokens.rbegin();

    if (it != m_tokens.rend())
    {
        if (it->token == EToken::etBODY)
            ++it;

        if (it != m_tokens.rend())
            return *it;
    }

    return Token();
}

void PlSqlAnalyser::PutToken (const Token& token)
{
    if (token.token == EToken::etCOMMENT) return;

    switch (m_state)
    {
    case TYPE_RECOGNITION:
        switch (m_sqlType)
        {
        case SQL: // unknown sql type
            if (token.token != EToken::etEOL) // skip EOL
            {
                m_tokens.push_back(token);
                ESQLType sqlType;
                switch (findMatch(sqlType))
                {
                case INCOMPLETE_MATCH:  // incomplete math
                case EXACT_MATCH:       // math, but we'll try again because a longer sequence may exist
                    break;              // do nothing;
                case NO_MATCH:          // no match but check the previous sequence
                    m_tokens.pop_back();

                    if (findMatch(sqlType) == EXACT_MATCH)
                    {
                        m_sqlType = sqlType;
                        m_state = NAME_RECOGNITION;
                    }
                    else
                        m_state = PENDING;
                }
            }
        }
        if (m_state != NAME_RECOGNITION)
            break;
    case NAME_RECOGNITION:
        {
            if (m_nameTokens[0].token == EToken::etNONE)
                m_nameTokens[0] = token;
            else if (token.token != EToken::etDOT && m_lastToken.token == EToken::etDOT)
                m_nameTokens[1] = token;
            else if (token.token != EToken::etDOT)
                m_state = PENDING;
        }
        break;
    case PENDING:
        switch (m_sqlType)
        {
        case SQL:
            if (token.token == EToken::etSEMICOLON || token.token == EToken::etEOS)
            {
                m_state = COMPLETED;
                m_endOfStatementTocken = token;
            }
            break;
        case WITH_QUERY_12C:
            if (token.token == EToken::etEOS)
            {
                m_state = COMPLETED;
                m_endOfStatementTocken = token;
            }
            break;
        case TRIGGER:
            if (m_tokens.rbegin()->token == EToken::etTRIGGER
            && (token.token == EToken::etDECLARE || token.token == EToken::etBEGIN || token.token == EToken::etCOMPOUND))
                m_tokens.push_back(token);
        default:
            if (token.token == EToken::etEOF || token.token == EToken::etEOS)
            {
                m_state = COMPLETED;
                m_endOfStatementTocken = token;
            }
        }
        break;
    
    // 20.03.2005 (ak) bug fix, unnecessary bug report on statement, like this "select * from dual;;"
    // The following section was commented out because std::exception is handled as a critical application error
    // PlSqlAnalyser and CommandParser cannot process this problem as an input error so will pass such statement 
    // to a server and receive oracle error responce (sql*plus behaviour)

    //case COMPLETED:
    //    if (token != EToken::etEOL && token != EToken::etEOF) // skip EOL and EToken::etEOF
    //    {
    //        std::ostringstream out;
    //        out << "Unexpected token at (" << token.line << ',' << token.offset << ')';
    //        ASSERT_EXCEPTION_FRAME;
    //        throw std::exception(out.str().c_str());
    //    }
    };

    if (m_lastToken.token == EToken::etCOLON && token.token != EToken::etEQUAL)
        m_bindVarTokens.push_back(token);

    m_lastToken = token;
}

PlSqlAnalyser::EMatch
PlSqlAnalyser::findMatch (ESQLType& sqlType) const
{
    //EToken tokens[RECOGNITION_LENGTH] = { EToken::etNONE/*, EToken::etNONE, EToken::etNONE, EToken::etNONE, EToken::etNONE, EToken::etNONE*/ };
    //std::vector<Token>::const_iterator it = m_tokens.begin();
    //for (int i = 0; i < RECOGNITION_LENGTH && it != m_tokens.end(); ++it, i++)
    //    tokens[i] = *it;

    EMatch retCode = NO_MATCH;
    for (int i = 0; i < sizeof(g_recognitionSeq)/sizeof(g_recognitionSeq[0]); i++)
    {
        if (m_tokens.size() <= g_recognitionSeq[i].length)
        {
            bool match = true;

            int ncount = min<int>(m_tokens.size(),  g_recognitionSeq[i].length);

            for (int j = 0; j <  ncount; j++)
            {
                if (g_recognitionSeq[i].tokens[j] != m_tokens[j].token) {
                    match = false;
                    break;
                }
            }

            if (match && m_tokens.size() == g_recognitionSeq[i].length) {
                sqlType = g_recognitionSeq[i].sqlType;
                retCode = EXACT_MATCH;
                break;
            }

            if (match)
                retCode = INCOMPLETE_MATCH;
        }
    }
    return retCode;
}

