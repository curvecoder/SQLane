// The Hub in the background: the global shortcut that opens the session switcher, the icon in the notification
// area, and the close button that hides the Hub there rather than end it, so that the shortcut keeps working.

#include "stdafx.h"
#include "HubFrame.h"

#include "resource.h"
#include "StartedSQLane.h"

#include "Platform/ActivityLogFolder.h"

#include <shellapi.h>
#include <windowsx.h>

#include <string>

namespace
{
    constexpr int kSwitchHotKey = 1;
    constexpr UINT kTrayIconId = 1;
    constexpr const wchar_t* kShortcutText = L"Ctrl+Alt+S";

    NOTIFYICONDATAW TrayIcon(HWND window)
    {
        NOTIFYICONDATAW icon = { sizeof icon };
        icon.hWnd = window;
        icon.uID = kTrayIconId;
        return icon;
    }
}

void CHubFrame::StartBackground()
{
    ::SetPropW(m_hWnd, kHubFrameProperty, reinterpret_cast<HANDLE>(1));
    // MOD_NOREPEAT: a key held down opens the switcher once, rather than moving its selection on and on.
    m_hotKey = ::RegisterHotKey(m_hWnd, kSwitchHotKey, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'S') != FALSE;
    if (!m_hotKey)
        Platform::LogWarning(L"The shortcut " + std::wstring(kShortcutText) + L" is held by another program: the session switcher opens from the menus only");
    AddTrayIcon();
}

void CHubFrame::AddTrayIcon()
{
    NOTIFYICONDATAW icon = TrayIcon(m_hWnd);
    icon.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE | NIF_SHOWTIP;
    icon.uCallbackMessage = WM_HUB_TRAY;
    const int size = ::GetSystemMetricsForDpi(SM_CXSMICON, ::GetDpiForWindow(m_hWnd));
    icon.hIcon = static_cast<HICON>(::LoadImageW(AfxGetResourceHandle(), MAKEINTRESOURCEW(IDR_MAINFRAME), IMAGE_ICON, size, size, LR_SHARED));
    const std::wstring tip = m_hotKey ? L"SQLane Hub - " + std::wstring(kShortcutText) + L" switches session" : std::wstring(L"SQLane Hub");
    wcsncpy_s(icon.szTip, tip.c_str(), _TRUNCATE);
    if (!::Shell_NotifyIconW(NIM_ADD, &icon))
    {
        Platform::LogWarning("The icon of the Hub could not be added to the notification area");
        return;
    }
    icon.uVersion = NOTIFYICON_VERSION_4;
    ::Shell_NotifyIconW(NIM_SETVERSION, &icon);
}

// Explorer restarted: the notification area is new and empty.
LRESULT CHubFrame::OnTaskbarCreated(WPARAM, LPARAM)
{
    AddTrayIcon();
    return 0;
}

void CHubFrame::OnClose()
{
    if (m_exiting)
    {
        CFrameWnd::OnClose();
        return;
    }
    ShowWindow(SW_HIDE);
    if (m_toldHidden)
        return;
    m_toldHidden = true;
    NOTIFYICONDATAW icon = TrayIcon(m_hWnd);
    icon.uFlags = NIF_INFO;
    icon.dwInfoFlags = NIIF_INFO | NIIF_RESPECT_QUIET_TIME;
    wcsncpy_s(icon.szInfoTitle, L"SQLane Hub keeps running", _TRUNCATE);
    const std::wstring text = (m_hotKey ? std::wstring(kShortcutText) + L" switches between the SQLane sessions. " : std::wstring())
        + L"Double-click this icon to show the Hub; File > Exit ends it.";
    wcsncpy_s(icon.szInfo, text.c_str(), _TRUNCATE);
    ::Shell_NotifyIconW(NIM_MODIFY, &icon);
}

void CHubFrame::OnDestroy()
{
    if (m_switcher.GetSafeHwnd())
        m_switcher.DestroyWindow();
    if (m_hotKey)
        ::UnregisterHotKey(m_hWnd, kSwitchHotKey);
    NOTIFYICONDATAW icon = TrayIcon(m_hWnd);
    ::Shell_NotifyIconW(NIM_DELETE, &icon);
    ::RemovePropW(m_hWnd, kHubFrameProperty);
    CFrameWnd::OnDestroy();
}

void CHubFrame::OnHotKey(UINT id, UINT modifiers, UINT key)
{
    if (id == kSwitchHotKey)
        OnSwitchSession();
    else
        CFrameWnd::OnHotKey(id, modifiers, key);
}

void CHubFrame::OnSwitchSession()
{
    if (m_modal)
        return;
    DWORD current = 0;
    ::GetWindowThreadProcessId(::GetForegroundWindow(), &current);
    m_switcher.Open(this, m_font, m_sessionRows, current);
}

// NOTIFYICON_VERSION_4: the event is in the low word; the menu opens on WM_CONTEXTMENU, at the point given.
LRESULT CHubFrame::OnTrayNotify(WPARAM wParam, LPARAM event)
{
    switch (LOWORD(event))
    {
    case NIN_SELECT:
    case NIN_KEYSELECT:
        ShowHub();
        break;
    case WM_CONTEXTMENU:
    {
        CMenu menu;
        if (!menu.LoadMenu(IDR_TRAY_MENU))
            break;
        CMenu* popup = menu.GetSubMenu(0);
        popup->SetDefaultItem(ID_HUB_SHOW);
        // The Hub must be in front for the menu to close when the user clicks elsewhere.
        SetForegroundWindow();
        const ModalScope modal(m_modal);
        popup->TrackPopupMenu(TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, GET_X_LPARAM(wParam), GET_Y_LPARAM(wParam), this);
        PostMessage(WM_NULL);
        break;
    }
    default:
        break;
    }
    return 0;
}

LRESULT CHubFrame::OnShowHub(WPARAM, LPARAM)
{
    ShowHub();
    return 0;
}

void CHubFrame::OnShowHubCommand()
{
    ShowHub();
}

void CHubFrame::ShowHub()
{
    ShowWindow(IsIconic() ? SW_RESTORE : SW_SHOW);
    SetForegroundWindow();
}
