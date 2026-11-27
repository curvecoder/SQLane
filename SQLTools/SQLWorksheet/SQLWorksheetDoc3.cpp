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

#include "stdafx.h"
#include "App/SQLTools.h"
#include "SQLWorksheetDoc.h"
#include "COMMON/TempFilesManager.h"
#include <Common/Substitutor.h>
#include "COMMON/AppGlobal.h"
#include "SQLWorksheet/SqlPlusLaunch.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

namespace
{
    // Types `text` then Enter into the console of process `pid`, as at its keyboard. SQL*Plus reads its
    // password from that console with echo off, so the password reaches it without ever being written
    // on a command line, which any process of the session can read, or to a file. False when the
    // console could not be reached; the user then types the password at the prompt.
    bool TypeIntoConsoleOf (DWORD pid, const std::wstring& text)
    {
        // A console program started from a GUI one gets its console while it initialises, which can
        // end after CreateProcess has returned: hence a few tries before giving up.
        bool attached = false;
        for (int attempt = 0; attempt < 50 && !attached; ++attempt)
        {
            attached = AttachConsole(pid) != FALSE;
            if (!attached)
                Sleep(100);
        }
        if (!attached)
            return false;

        bool typed = false;
        HANDLE input = CreateFileW(L"CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                   nullptr, OPEN_EXISTING, 0, nullptr);
        if (input != INVALID_HANDLE_VALUE)
        {
            std::vector<INPUT_RECORD> keys;
            auto press = [&keys](wchar_t c, WORD virtualKey)
            {
                for (const BOOL down : { TRUE, FALSE })
                {
                    INPUT_RECORD key = {};
                    key.EventType = KEY_EVENT;
                    key.Event.KeyEvent.bKeyDown = down;
                    key.Event.KeyEvent.wRepeatCount = 1;
                    key.Event.KeyEvent.wVirtualKeyCode = virtualKey;
                    key.Event.KeyEvent.uChar.UnicodeChar = c;
                    keys.push_back(key);
                }
            };
            for (const wchar_t c : text)
                press(c, 0);
            press(L'\r', VK_RETURN);

            DWORD written = 0;
            typed = WriteConsoleInputW(input, keys.data(), static_cast<DWORD>(keys.size()), &written) != FALSE
                 && written == keys.size();

            // The records spell the password: wiped before the vector frees them.
            SecureZeroMemory(keys.data(), keys.size() * sizeof(INPUT_RECORD));
            CloseHandle(input);
        }

        FreeConsole();
        return typed;
    }
}


/////////////////////////////////////////////////////////////////////////////
// CPLSWorksheetDoc

/*
    check if sqlplus can be found (if not then use the current oracle home as path )

    //            SetCurrentDirectory(path);
    //            Common::Substitutor subst;
    //            subst.AddPair("$(SQLPLUS)", sqlplus.c_str());
    //            subst << GetSQLToolsSettings().GetSQLPlusExecutable().c_str();
    //            string sqlplusExecutable = subst.GetResult();
    //            if (PathFindOnPath(sqlplusExecutable.c_str()))
    //            {
    //            ....
    //            }
*/

/*
    2011.09.30 Execute in SQL*Plus taken from sqltools++ with minor changes
*/
void CPLSWorksheetDoc::OnSqlExecuteInSQLPlus ()
{
    const SqlPlusLaunch::ConnectionState state { theApp.GetConnectOpen(), theApp.GetConnectReadOnly() };
    if (const std::optional<std::string> refusal = SqlPlusLaunch::Refusal(state))
    {
        MessageBeep((UINT)-1);
        AfxMessageBox(Common::wstr(*refusal).c_str(), MB_OK|MB_ICONSTOP);
        return;
    }

    bool bWriteToTempFile;
    std::wstring sFilename;
    OpenEditor::Square sel;
    m_pEditor->GetSelection(sel);
    sel.normalize();
    int nlines = m_pEditor->GetLineCount();

    bWriteToTempFile = false;

    if (sel.is_empty())
    {
        if (IsModified())
        {
            switch (AfxMessageBox(L"Do you want to save the file before executing SQL*Plus?", MB_YESNOCANCEL|MB_ICONQUESTION))
            {
            case IDCANCEL:
                return;
            case IDYES:
                if (DoFileSave())
                {
                    sFilename = GetPathName();
                }
                else
                    return;

                break;

            case IDNO:
                bWriteToTempFile = true;
                sel.start.line = 0;
                sel.end.line = nlines - 1;
                sel.start.column = 0;
                sel.end.column = INT_MAX;
            }
        }
        else
        {
            sFilename = GetPathName();
            if (sFilename.empty() || (sFilename == L""))
            {
                MessageBeep((UINT)-1);
                AfxMessageBox(L"Running an empty document in SQL*Plus is not supported.", MB_OK|MB_ICONSTOP);
                return;
            }
        }
    }
    else
    {
        bWriteToTempFile = true;
    }

    if (bWriteToTempFile)
    {
        sel.start.column = m_pEditor->PosToInx(sel.start.line, sel.start.column);
        sel.end.column   = m_pEditor->PosToInx(sel.end.line, sel.end.column);

        sFilename = TempFilesManager::CreateFile(L"SQL");

        if (!sFilename.empty())
        {
            HANDLE hFile = ::CreateFile(sFilename.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

            if (hFile == INVALID_HANDLE_VALUE)
            {
                MessageBeep((UINT)-1);
                AfxMessageBox(L"Cannot open temporary file for SQL*Plus.", MB_OK|MB_ICONSTOP);
                return;
            }
            DWORD written;

            int line = sel.start.line;
            int offset = sel.start.column;
            const char lf[] = "\r\n";

//TODO: test!
            for (; line < nlines && line <= sel.end.line; line++)
            {
                Common::OEStringW wbuff;
                m_pEditor->GetLineW(line, wbuff);

                int len = wbuff.length();
                if (line == sel.end.line)
                    len = min(len, sel.end.column);

                string utf8buff = Common::str(wbuff.data() + offset, len - offset);

                if (utf8buff.length() > 0)
                    WriteFile(hFile, utf8buff.c_str(), utf8buff.length(), &written, 0);

                WriteFile(hFile, lf, sizeof(lf) - 1, &written, 0);
                
				offset = 0;
            }

            CloseHandle(hFile);
        }
        else
        {
            MessageBeep((UINT)-1);
            AfxMessageBox(L"Cannot generate a temporary file for SQL*Plus.", MB_OK|MB_ICONSTOP);
            return;
        }
    }

    SqlPlusLaunch::Logon logon;
    logon.user = theApp.GetConnectUID();
    logon.connectString = theApp.GetConnectAlias();
    switch (theApp.GetConnectMode())
    {
        case OCI8::ecmSysDba:  logon.sysPrivs = " AS SYSDBA"; break;
        case OCI8::ecmSysOper: logon.sysPrivs = " AS SYSOPER"; break;
    }
    logon.fileName = Common::str(sFilename);
    logon.hasPassword = !theApp.GetConnectPassword().empty();

    std::wstring sParameter = Common::wstr(SqlPlusLaunch::BuildCommandLine(
        GetSQLToolsSettings().GetSQLPlusExecutable(), GetSQLToolsSettings().GetSQLPlusCommandLine(), logon));

    {
        CString path = bWriteToTempFile ? sFilename.c_str() : GetPathName();
        if (!path.IsEmpty())
        {
            PathRemoveFileSpec(path.LockBuffer());
            path.UnlockBuffer();
            if (!path.IsEmpty())
            {
                SetCurrentDirectory(path);
                Global::SetStatusText("Executing SQL*Plus from " + path);
            }
        }
    }

    STARTUPINFO si;
    PROCESS_INFORMATION pi;

    ZeroMemory( &si, sizeof(si) );
    si.cb = sizeof(si);
    ZeroMemory( &pi, sizeof(pi) );

    // Start the child process. 
    if( !CreateProcess( NULL, // module name
        (LPWSTR) sParameter.c_str(),// Command line
        NULL,           // Process handle not inheritable
        NULL,           // Thread handle not inheritable
        FALSE,          // Set handle inheritance to FALSE                              `
        CREATE_NEW_CONSOLE, // a console of its own, which TypeIntoConsoleOf types the password into
        NULL,           // Use parent's environment block
        NULL,           // Use parent's starting directory 
        &si,            // Pointer to STARTUPINFO structure
        &pi )           // Pointer to PROCESS_INFORMATION structure
    ) 
    {
        MessageBeep((UINT)-1);
        // The line holds no password (SqlPlusLaunch::BuildCommandLine), so it can be shown as it was run.
        AfxMessageBox(((L"Spawning SQL*Plus failed. Command line used:\n") + sParameter).c_str(), MB_OK|MB_ICONSTOP);
        return;
    }

    if (logon.hasPassword)
    {
        std::wstring password = Common::wstr(theApp.GetConnectPassword());
        const bool typed = TypeIntoConsoleOf(pi.dwProcessId, password);
        SecureZeroMemory(password.data(), password.size() * sizeof(wchar_t));

        if (!typed)
            AfxMessageBox(L"SQL*Plus was started, but the password could not be typed into its window.\n\n"
                          L"Please type it at its \"Enter password:\" prompt.", MB_OK|MB_ICONINFORMATION);
    }

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}