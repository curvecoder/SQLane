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

#include "stdafx.h"
#include "App/FlatBorderRenderer.h"

#include <commctrl.h>

#include <array>

#pragma comment(lib, "comctl32.lib")

namespace
{
    constexpr UINT_PTR kSubclassId = 0x464C4252; // "FLBR"

    HHOOK g_hook = nullptr;
    COLORREF g_rule = RGB(212, 212, 212);

    // Controls whose theme already draws a flat border, or that draw none of their own.
    bool KeepsOwnBorder(HWND hwnd)
    {
        static const std::array<const wchar_t*, 9> kClasses = {
            L"Edit", L"ComboBox", L"ComboBoxEx32", L"ComboLBox", L"Button", L"Static",
            L"RICHEDIT50W", L"msctls_trackbar32", L"SysDateTimePick32" };
        wchar_t name[64] = {};
        ::GetClassNameW(hwnd, name, static_cast<int>(std::size(name)));
        for (const wchar_t* candidate : kClasses)
            if (_wcsicmp(name, candidate) == 0)
                return true;
        return false;
    }

    bool InDialog(HWND hwnd)
    {
        const HWND root = ::GetAncestor(hwnd, GA_ROOT);
        wchar_t name[16] = {};
        ::GetClassNameW(root, name, static_cast<int>(std::size(name)));
        return wcscmp(name, L"#32770") == 0;
    }

    void PaintBorder(HWND hwnd)
    {
        const LONG_PTR style = ::GetWindowLongPtrW(hwnd, GWL_STYLE);
        const LONG_PTR exStyle = ::GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        const bool clientEdge = (exStyle & WS_EX_CLIENTEDGE) != 0;
        if (!clientEdge && (exStyle & WS_EX_STATICEDGE) == 0 && (style & WS_BORDER) == 0)
            return;

        RECT window = {};
        ::GetWindowRect(hwnd, &window);
        RECT outer = { 0, 0, window.right - window.left, window.bottom - window.top };
        const HDC dc = ::GetWindowDC(hwnd);
        if (dc == nullptr)
            return;
        const HBRUSH rule = ::CreateSolidBrush(g_rule);
        ::FrameRect(dc, &outer, rule);
        ::DeleteObject(rule);
        if (clientEdge)
        {
            ::InflateRect(&outer, -1, -1);
            ::FrameRect(dc, &outer, ::GetSysColorBrush(COLOR_WINDOW));
        }
        ::ReleaseDC(hwnd, dc);
    }

    LRESULT CALLBACK BorderProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
        if (message == WM_NCDESTROY)
            ::RemoveWindowSubclass(hwnd, BorderProc, kSubclassId);
        const LRESULT result = ::DefSubclassProc(hwnd, message, wParam, lParam);
        // After Windows: its own painting of the frame comes first and is then covered.
        if (message == WM_NCPAINT)
            PaintBorder(hwnd);
        return result;
    }

    // Windows ends the menu bar with a grey line, in the non-client area of the frame, which the white
    // menu background does not cover. It is painted over in the window colour: the top rule of the
    // toolbars just below then parts the menu from them. The client area is left out, so nothing of
    // the toolbars is touched.
    void CoverMenuBarLine(HWND frame)
    {
        MENUBARINFO bar = {};
        bar.cbSize = sizeof bar;
        if (!::GetMenuBarInfo(frame, OBJID_MENU, 0, &bar))
            return;
        RECT window = {};
        ::GetWindowRect(frame, &window);
        POINT clientOrigin = {};
        ::ClientToScreen(frame, &clientOrigin);
        const int top = bar.rcBar.bottom - window.top - 1;
        const int bottom = clientOrigin.y - window.top;
        if (bottom <= top)
            return;
        const HDC dc = ::GetWindowDC(frame);
        if (dc == nullptr)
            return;
        RECT line = { bar.rcBar.left - window.left, top, bar.rcBar.right - window.left, bottom };
        ::FillRect(dc, &line, ::GetSysColorBrush(COLOR_WINDOW));
        ::ReleaseDC(frame, dc);
    }

    LRESULT CALLBACK FrameProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
        if (message == WM_NCDESTROY)
            ::RemoveWindowSubclass(hwnd, FrameProc, kSubclassId);
        const LRESULT result = ::DefSubclassProc(hwnd, message, wParam, lParam);
        if (message == WM_NCPAINT || message == WM_NCACTIVATE)
            CoverMenuBarLine(hwnd);
        return result;
    }

    void Attach(HWND hwnd)
    {
        if ((::GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CHILD) == 0 || KeepsOwnBorder(hwnd) || InDialog(hwnd))
            return;
        ::SetWindowSubclass(hwnd, BorderProc, kSubclassId, 0);
    }

    // HCBT_CREATEWND comes before WM_NCCREATE: the window exists with its class, but its styles are
    // read again at each WM_NCPAINT, since a view may still change them once created.
    LRESULT CALLBACK CreationHook(int code, WPARAM wParam, LPARAM lParam)
    {
        if (code == HCBT_CREATEWND)
        {
            const auto* creation = reinterpret_cast<const CBT_CREATEWND*>(lParam);
            if (creation->lpcs != nullptr && (creation->lpcs->style & WS_CHILD) != 0)
            {
                const HWND parent = creation->lpcs->hwndParent;
                if (parent != nullptr && !InDialog(parent))
                {
                    const HWND hwnd = reinterpret_cast<HWND>(wParam);
                    if (!KeepsOwnBorder(hwnd))
                        ::SetWindowSubclass(hwnd, BorderProc, kSubclassId, 0);
                }
            }
        }
        return ::CallNextHookEx(g_hook, code, wParam, lParam);
    }

    BOOL CALLBACK AttachChild(HWND hwnd, LPARAM)
    {
        Attach(hwnd);
        return TRUE;
    }
}

void FlatBorderRenderer::Install(const CWnd& frame, COLORREF rule)
{
    if (g_hook != nullptr)
        return;
    g_rule = rule;
    g_hook = ::SetWindowsHookExW(WH_CBT, CreationHook, nullptr, ::GetCurrentThreadId());
    ::SetWindowSubclass(frame.GetSafeHwnd(), FrameProc, kSubclassId, 0);
    ::EnumChildWindows(frame.GetSafeHwnd(), AttachChild, 0);
    ::RedrawWindow(frame.GetSafeHwnd(), nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
}

void FlatBorderRenderer::Uninstall()
{
    if (g_hook == nullptr)
        return;
    ::UnhookWindowsHookEx(g_hook);
    g_hook = nullptr;
}
