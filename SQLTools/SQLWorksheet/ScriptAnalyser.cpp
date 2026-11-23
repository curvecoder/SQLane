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
// 07.02.2005 (Ken Clubok) R1105003: Bind variables
// 28.09.2006 (ak) bXXXXXXX: EXEC does not support bind variables

#include "stdafx.h"
#include "ScriptAnalyser.h"

    // tokens for script mode
	static struct 
    {
		EToken token;
		const char* keyword;
        unsigned int minLength;
	} 
    g_scriptTokens[] = 
    {
		EToken::etSEMICOLON,	    ";",                1,        
		EToken::etQUOTE,		    "'",	            1,	
		EToken::etDOUBLE_QUOTE,	    "\"",	            1,	
		EToken::etMINUS,		    "-",	            1,	
		EToken::etSLASH,		    "/",	            1,	
		EToken::etSTAR,			    "*",                1,
		EToken::etCOMMERCIAL_AT,    "@",                1,
        EToken::etLEFT_ROUND_BRACKET,	"(",			1,		
		EToken::etRIGHT_ROUND_BRACKET,	")",			1,		
        EToken::etACCEPT,           "ACCEPT",           3,
        EToken::etARCHIVE,          "ARCHIVE",          7,
        EToken::etAPPEND,           "APPEND",           1,
        EToken::etATTRIBUTE,        "ATTRIBUTE",        9,
        EToken::etBREAK,            "BREAK",            3,
        EToken::etBTITLE,           "BTITLE",           3,
        EToken::etCLEAR,            "CLEAR",            2,
        EToken::etCOLUMN,           "COLUMN",           3,
        EToken::etCOMPUTE,          "COMPUTE",          4,
        EToken::etCONNECT,          "CONNECT",          4,
        EToken::etCOPY,             "COPY",             4,
        EToken::etDEFINE,           "DEFINE",           3,
        EToken::etDESCRIBE,         "DESCRIBE",         4,
        EToken::etDISCONNECT,       "DISCONNECT",       4,
        EToken::etEXECUTE,          "EXECUTE",          4,
        EToken::etEXIT,             "EXIT",             4,
        EToken::etEXIT,             "QUIT",             4,
        EToken::etHELP,             "HELP",             4,
        EToken::etHOST,             "HOST",             4,
        EToken::etPAUSE,            "PAUSE",            3,
        EToken::etPRINT,            "PRINT",            3,
        EToken::etPROMPT,           "PROMPT",           3,
        EToken::etRECOVER,          "RECOVER",          7,
        EToken::etREMARK,           "REMARK",           3,
        EToken::etREPFOOTER,        "REPFOOTER",        9,
        EToken::etREPHEADER,        "REPHEADER",        9,
        EToken::etRUN,              "RUN",              1,
        EToken::etSET,              "SET",              3,
        EToken::etSHOW,             "SHOW",             3,
        EToken::etSHUTDOWN,         "SHUTDOWN",         8,
        EToken::etSPOOL,            "SPOOL",            3,
        EToken::etSTART,            "START",            3,
        EToken::etSTARTUP,          "STARTUP",          7,
        EToken::etTIMING,           "TIMING",           6,
        EToken::etTTITLE,           "TTITLE",           3,
        EToken::etUNDEFINE,         "UNDEFINE",         5,
        EToken::etVARIABLE,         "VARIABLE",         3,
        EToken::etWHENEVER,         "WHENEVER",         8,
        // SET parameters
        EToken::etAPPINFO,          "APPINFO",          2,
        EToken::etARRAYSIZE,        "ARRAYSIZE",        5,
        EToken::etAUTOCOMMIT,       "AUTOCOMMIT",       4,
        EToken::etAUTOPRINT,        "AUTOPRINT",        5,
        EToken::etAUTORECOVERY,     "AUTORECOVERY",     12,
        EToken::etAUTOTRACE,        "AUTOTRACE",        5,
        EToken::etBLOCKTERMINATOR,  "BLOCKTERMINATOR",  3,
        EToken::etCMDSEP,           "CMDSEP",           4,
        EToken::etCOLSEP,           "COLSEP",           6,
        EToken::etCOMPATIBILITY,    "COMPATIBILITY",    3,
        EToken::etCONCAT,           "CONCAT",           3,
        EToken::etCOPYCOMMIT,       "COPYCOMMIT",       5,
        EToken::etCOPYTYPECHECK,    "COPYTYPECHECK",    13,
        EToken::etDEFINE,           "DEFINE",           3,
        EToken::etDESCRIBE,         "DESCRIBE",         8,
        EToken::etECHO,             "ECHO",             4,
        EToken::etEDITFILE,         "EDITFILE",         5,
        EToken::etEMBEDDED,         "EMBEDDED",         3,
        EToken::etESCAPE,           "ESCAPE",           3,
        EToken::etFEEDBACK,         "FEEDBACK",         4,
        EToken::etFLAGGER,          "FLAGGER",          7,
        EToken::etFLUSH,            "FLUSH",            3,
        EToken::etHEADING,          "HEADING",          3,
        EToken::etHEADSEP,          "HEADSEP",          5,
        EToken::etINSTANCE,         "INSTANCE",         8,
        EToken::etLINESIZE,         "LINESIZE",         3,
        EToken::etLOBOFFSET,        "LOBOFFSET",        5,
        EToken::etLOGSOURCE,        "LOGSOURCE",        9,
        EToken::etLONG,             "LONG",             4,
        EToken::etLONGCHUNKSIZE,    "LONGCHUNKSIZE",    5,
        EToken::etMARKUP,           "MARKUP",           4,
        EToken::etNEWPAGE,          "NEWPAGE",          4,
        EToken::etNULL,             "NULL",             4,
        EToken::etNUMFORMAT,        "NUMFORMAT",        4,
        EToken::etNUMWIDTH,         "NUMWIDTH",         3,
        EToken::etPAGESIZE,         "PAGESIZE",         5,
        EToken::etPAUSE,            "PAUSE",            3,
        EToken::etRECSEP,           "RECSEP",           6,
        EToken::etRECSEPCHAR,       "RECSEPCHAR",       10,
        EToken::etSCAN,             "SCAN",             4,
        EToken::etSERVEROUTPUT,     "SERVEROUTPUT",     9,
        EToken::etSHIFTINOUT,       "SHIFTINOUT",       5,
        EToken::etSHOWMODE,         "SHOWMODE",         4,
        EToken::etSQLBLANKLINES,    "SQLBLANKLINES",    5,
        EToken::etSQLCASE,          "SQLCASE",          4,
        EToken::etSQLCONTINUE,      "SQLCONTINUE",      5,
        EToken::etSQLNUMBER,        "SQLNUMBER",        4,
        EToken::etSQLPLUSCOMPATIBILITY, "SQLPLUSCOMPATIBILITY", 13,
        EToken::etSQLPREFIX,        "SQLPREFIX",        6,
        EToken::etSQLPROMPT,        "SQLPROMPT",        4,
        EToken::etSQLTERMINATOR,    "SQLTERMINATOR",    4,
        EToken::etSUFFIX,           "SUFFIX",           3,
        EToken::etTAB,              "TAB",              3,
        EToken::etTERMOUT,          "TERMOUT",          4,
        EToken::etTIME,             "TIME",             2,
        EToken::etTIMING,           "TIMING",           4,
        EToken::etTRIMOUT,          "TRIMOUT",          4,
        EToken::etTRIMSPOOL,        "TRIMSPOOL",        5,
        EToken::etUNDERLINE,        "UNDERLINE",        3,
        EToken::etVERIFY,           "VERIFY",           3,
        EToken::etWRAP,             "WRAP",             3,
        EToken::etEQUAL,            "=",                1,       
        EToken::etCOLON,            ":",                1,       
    };

TokenMapPtr ScriptAnalyser::getTokenMap ()
{
    TokenMapPtr map(new TokenMap);
	for (int i(0); i < sizeof(g_scriptTokens)/sizeof(g_scriptTokens[0]); i++)
    {
        string keyword = g_scriptTokens[i].keyword;
        while (keyword.length() > 0
        && keyword.length() >=  g_scriptTokens[i].minLength)
        {
		    map->insert(TokenMap::value_type(keyword, g_scriptTokens[i].token));
            keyword.resize(keyword.length()-1);
        } 
    }
    return map;
}

void ScriptAnalyser::Clear ()
{
    m_state = PENDING; 
    m_tokens.clear();
    m_bindVarTokens.clear();
    m_lastToken = Token(); 
}

void ScriptAnalyser::PutToken (const Token& token)
{
    if (token.token == EToken::etCOMMENT) return;

    switch (m_state)
    {
    case PENDING:
        switch (token.token)
        {
        case EToken::etACCEPT:
        case EToken::etARCHIVE:
        case EToken::etAPPEND:
        case EToken::etATTRIBUTE:
        case EToken::etBREAK:
        case EToken::etBTITLE:
        case EToken::etCLEAR:
        case EToken::etCOLUMN:
        case EToken::etCOMPUTE:
        case EToken::etCONNECT:
        case EToken::etCOPY:
        case EToken::etDEFINE:
        case EToken::etDESCRIBE:
        case EToken::etDISCONNECT:
        case EToken::etEXECUTE:
        case EToken::etEXIT:
        case EToken::etHELP:
        case EToken::etHOST:
        case EToken::etPAUSE:
        case EToken::etPRINT:
        case EToken::etPROMPT:
        case EToken::etRECOVER:
        case EToken::etREMARK:
        case EToken::etREPFOOTER:
        case EToken::etREPHEADER:
        case EToken::etRUN:
        case EToken::etSET:
        case EToken::etSHOW:
        case EToken::etSHUTDOWN:
        case EToken::etSPOOL:
        case EToken::etSTART:
        case EToken::etSTARTUP:
        case EToken::etTIMING:
        case EToken::etTTITLE:
        case EToken::etUNDEFINE:
        case EToken::etVARIABLE:
        case EToken::etWHENEVER:
        case EToken::etCOMMERCIAL_AT:
            m_state = RECOGNIZED;
            m_tokens.push_back(token);
            break;
        case EToken::etCOMMENT:
        case EToken::etEOL:
        case EToken::etEOF:
            break;
        default:
            m_state = UNRECOGNIZED;
            ;
        }
        break;
    case RECOGNIZED:
        switch (token.token)
        {
        case EToken::etEOL:
        case EToken::etEOF:
            m_state = COMPLETED;
            break;
        default:
            if (m_tokens.size() == 1 
            && m_tokens.at(0).token == EToken::etSET)
            {
                switch (token.token)
                {
                default:
                    m_tokens.clear();
                    m_state = UNRECOGNIZED;
                    break;
                case EToken::etAPPINFO:
                case EToken::etARRAYSIZE:
                case EToken::etAUTOCOMMIT:
                case EToken::etAUTOPRINT:
                case EToken::etAUTORECOVERY:
                case EToken::etAUTOTRACE:
                case EToken::etBLOCKTERMINATOR:
                case EToken::etCMDSEP:
                case EToken::etCOLSEP:      
                case EToken::etCOMPATIBILITY:
                case EToken::etCONCAT:
                case EToken::etCOPYCOMMIT:
                case EToken::etCOPYTYPECHECK:
                case EToken::etDEFINE:
                case EToken::etDESCRIBE:
                case EToken::etECHO:         
                case EToken::etEDITFILE:     
                case EToken::etEMBEDDED:     
                case EToken::etESCAPE:       
                case EToken::etFEEDBACK:     
                case EToken::etFLAGGER:      
                case EToken::etFLUSH:        
                case EToken::etHEADING:      
                case EToken::etHEADSEP:      
                case EToken::etINSTANCE:     
                case EToken::etLINESIZE:     
                case EToken::etLOBOFFSET:    
                case EToken::etLOGSOURCE:    
                case EToken::etLONG:         
                case EToken::etLONGCHUNKSIZE:
                case EToken::etMARKUP:       
                case EToken::etNEWPAGE:      
                case EToken::etNULL:         
                case EToken::etNUMFORMAT:    
                case EToken::etNUMWIDTH:     
                case EToken::etPAGESIZE:     
                case EToken::etPAUSE:
                case EToken::etRECSEP:       
                case EToken::etRECSEPCHAR:   
                case EToken::etSCAN: 
                case EToken::etSERVEROUTPUT: 
                case EToken::etSHIFTINOUT:   
                case EToken::etSHOWMODE:     
                case EToken::etSQLBLANKLINES:
                case EToken::etSQLCASE:      
                case EToken::etSQLCONTINUE:  
                case EToken::etSQLNUMBER:    
                case EToken::etSQLPLUSCOMPATIBILITY:
                case EToken::etSQLPREFIX:    
                case EToken::etSQLPROMPT:    
                case EToken::etSQLTERMINATOR:
                case EToken::etSUFFIX:       
                case EToken::etTAB:          
                case EToken::etTERMOUT:      
                case EToken::etTIME:         
                case EToken::etTIMING:
                case EToken::etTRIMOUT:      
                case EToken::etTRIMSPOOL:    
                case EToken::etUNDERLINE:    
                case EToken::etVERIFY:       
                case EToken::etWRAP: 
                    ; // this is a known SET parameter
                }
            }

            if (!m_tokens.empty() 
            && m_tokens.at(0).token == EToken::etEXECUTE)
            {
                if (m_lastToken.token == EToken::etCOLON && token.token != EToken::etEQUAL)
                    m_bindVarTokens.push_back(token);

                m_lastToken = token;
            }

            if (m_state != UNRECOGNIZED)
                m_tokens.push_back(token);
            break;
        }
        break;
    case UNRECOGNIZED:
        ;// just skip
    }
}
