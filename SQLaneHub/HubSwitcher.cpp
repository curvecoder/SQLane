#include "stdafx.h"
#include "HubSwitcher.h"

#include "HubColors.h"
#include "StartedSQLane.h"

#include <algorithm>
#include <optional>
#include <string>

using namespace ConnectProfiles;

namespace
{
    constexpr UINT kFilterId = 1;
    constexpr UINT kListId = 2;
    constexpr int kWidth = 520;
    constexpr int kRows = 8;
    constexpr int kPadding = 10;
}

BEGIN_MESSAGE_MAP(CHubSwitcher, CWnd)
    ON_WM_ACTIVATE()
    ON_WM_ERASEBKGND()
    ON_EN_CHANGE(kFilterId, &CHubSwitcher::OnFilterChange)
    ON_NOTIFY(NM_DBLCLK, kListId, &CHubSwitcher::OnListOpen)
END_MESSAGE_MAP()

int CHubSwitcher::Scaled(int value) const
{
    return ::MulDiv(value, static_cast<int>(::GetDpiForWindow(m_hWnd)), USER_DEFAULT_SCREEN_DPI);
}

void CHubSwitcher::Open(CWnd* owner, CFont& font, const std::vector<SessionRow>& rows, DWORD currentProcess)
{
    if (GetSafeHwnd())
    {
        MoveSelection(1);
        return;
    }
    m_rows = rows;
    m_choosing = false;
    const CString windowClass = AfxRegisterWndClass(CS_DROPSHADOW, ::LoadCursor(nullptr, IDC_ARROW));
    // Owned by the Hub, even hidden in the notification area, so that the switcher has no button in the taskbar.
    if (!CreateEx(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, windowClass, L"Switch SQLane Session", WS_POPUP | WS_BORDER,
                  CRect(0, 0, 0, 0), owner, 0))
        return;
    if (!m_filter.Create(WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, CRect(), this, kFilterId)
        || !m_list.Create(this, kListId, font))
    {
        DestroyWindow();
        return;
    }
    m_filter.SetFont(&font);
    m_list.Reset();
    m_filter.SetCueBanner(L"Type to filter, Enter to switch, Esc to close", TRUE);

    // Over the screen the user is looking at: the one of the window in front, else the one of the mouse.
    HMONITOR monitor = ::MonitorFromWindow(::GetForegroundWindow(), MONITOR_DEFAULTTONEAREST);
    MONITORINFO info = { sizeof info };
    ::GetMonitorInfoW(monitor, &info);
    const CRect work(info.rcWork);
    const int padding = Scaled(kPadding);
    const int filterHeight = Scaled(26);
    const int width = Scaled(kWidth);
    const int height = padding + filterHeight + padding + m_list.HeightFor(kRows) + padding;
    SetWindowPos(&wndTopMost, work.left + (work.Width() - width) / 2, work.top + (work.Height() - height) / 3, width, height, SWP_NOACTIVATE);
    CRect client;
    GetClientRect(client);
    m_filter.MoveWindow(padding, padding, client.Width() - 2 * padding, filterHeight);
    m_list.MoveWindow(padding, padding + filterHeight + padding, client.Width() - 2 * padding, m_list.HeightFor(kRows));
    ShowRows();
    const auto other = std::find_if(m_rows.begin(), m_rows.end(), [currentProcess](const SessionRow& row) { return row.processId != currentProcess; });
    m_list.Select(other != m_rows.end() ? static_cast<int>(other - m_rows.begin()) : 0);
    ShowWindow(SW_SHOW);
    // The Hub received the shortcut, which gives it the right to take the foreground.
    SetForegroundWindow();
    m_filter.SetFocus();
}

void CHubSwitcher::ShowRows()
{
    CString filter;
    m_filter.GetWindowText(filter);
    m_list.Show(FilterSessionRows(m_rows, static_cast<const wchar_t*>(filter)));
    if (!m_list.SelectedProcess())
        m_list.Select(0);
}

void CHubSwitcher::MoveSelection(int step)
{
    const int count = m_list.GetItemCount();
    if (count == 0)
        return;
    const int current = m_list.GetNextItem(-1, LVNI_SELECTED);
    m_list.Select(((current < 0 ? 0 : current + step) % count + count) % count);
}

void CHubSwitcher::Choose()
{
    const std::optional<DWORD> process = m_list.SelectedProcess();
    m_choosing = true;
    DestroyWindow();
    if (process)
        ActivateSQLane(*process);
}

BOOL CHubSwitcher::PreTranslateMessage(MSG* message)
{
    if (message->message < WM_KEYFIRST || message->message > WM_KEYLAST)
        return CWnd::PreTranslateMessage(message);
    if (message->message == WM_KEYDOWN)
    {
        switch (message->wParam)
        {
        case VK_ESCAPE: DestroyWindow(); return TRUE;
        case VK_RETURN: Choose(); return TRUE;
        case VK_DOWN: MoveSelection(1); return TRUE;
        case VK_UP: MoveSelection(-1); return TRUE;
        case VK_TAB: MoveSelection(::GetKeyState(VK_SHIFT) < 0 ? -1 : 1); return TRUE;
        default: break;
        }
    }
    // The keys typed here are the filter's: MFC would otherwise hand them to the menu shortcuts of the Hub
    // (Delete, F2, Ctrl+N) once the switcher declined them.
    ::TranslateMessage(message);
    ::DispatchMessage(message);
    return TRUE;
}

void CHubSwitcher::OnActivate(UINT state, CWnd* other, BOOL minimized)
{
    CWnd::OnActivate(state, other, minimized);
    // A click elsewhere closes the switcher, as it closes a menu; posted, the window going while Windows
    // still activates another.
    if (state == WA_INACTIVE && !m_choosing)
        PostMessage(WM_CLOSE);
}

BOOL CHubSwitcher::OnEraseBkgnd(CDC* dc)
{
    CRect client;
    GetClientRect(client);
    dc->FillSolidRect(client, HubColors::Surface());
    CRect filter;
    m_filter.GetWindowRect(filter);
    ScreenToClient(filter);
    filter.InflateRect(Scaled(4), Scaled(3));
    CPen pen(PS_SOLID, 1, HubColors::Accent());
    CPen* previousPen = dc->SelectObject(&pen);
    CBrush* previousBrush = static_cast<CBrush*>(dc->SelectStockObject(NULL_BRUSH));
    dc->RoundRect(filter, CPoint(Scaled(8), Scaled(8)));
    dc->SelectObject(previousBrush);
    dc->SelectObject(previousPen);
    return TRUE;
}

void CHubSwitcher::OnFilterChange()
{
    ShowRows();
}

void CHubSwitcher::OnListOpen(NMHDR* /*header*/, LRESULT* result)
{
    *result = 0;
    Choose();
}

// The frame keeps the switcher as a member: the window goes, the object stays for the next shortcut.
void CHubSwitcher::PostNcDestroy()
{
    m_rows.clear();
}
