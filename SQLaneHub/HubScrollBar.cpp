#include "stdafx.h"
#include "HubScrollBar.h"

#include "HubColors.h"

#include <algorithm>
#include <string>

namespace
{
    constexpr int kThinWidth = 4;     // the thumb at rest, a line as in Windows 11
    constexpr int kWideWidth = 8;     // under the mouse or while dragged, easier to grab
    constexpr int kEndMargin = 2;     // between the ends of the track and the edges of the bar
    constexpr int kMinThumbLength = 24;
}

BEGIN_MESSAGE_MAP(CHubScrollBar, CWnd)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONUP()
    ON_WM_MOUSEMOVE()
    ON_WM_MOUSELEAVE()
    ON_WM_MOUSEWHEEL()
    ON_WM_CAPTURECHANGED()
END_MESSAGE_MAP()

BOOL CHubScrollBar::Create(CWnd& host, int bar)
{
    if (!CWnd::Create(nullptr, nullptr, WS_CHILD, CRect(), host.GetParent(), 0))
        return FALSE;
    m_host = host.m_hWnd;
    m_bar = bar;
    std::wstring className(32, L'\0');
    className.resize(static_cast<size_t>(::GetClassNameW(m_host, className.data(), static_cast<int>(className.size()))));
    m_listView = className == WC_LISTVIEWW;
    host.ModifyStyle(0, WS_CLIPSIBLINGS);
    // Two bars may hook the same tree: each one subclasses it under its own address.
    if (!::SetWindowSubclass(m_host, HostProc, reinterpret_cast<UINT_PTR>(this), reinterpret_cast<DWORD_PTR>(this)))
        return FALSE;
    Sync();
    return TRUE;
}

LRESULT CALLBACK CHubScrollBar::HostProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR data)
{
    const LRESULT result = ::DefSubclassProc(hwnd, message, wParam, lParam);
    switch (message)
    {
    case WM_NCDESTROY:
        ::RemoveWindowSubclass(hwnd, HostProc, id);
        break;
    // Every change of the scroll range or position repaints the control or follows one of these.
    case WM_PAINT:
    case WM_NCPAINT:
    case WM_SIZE:
    case WM_WINDOWPOSCHANGED:
    case WM_STYLECHANGED:
    case WM_SHOWWINDOW:
    case WM_VSCROLL:
    case WM_HSCROLL:
    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL:
        reinterpret_cast<CHubScrollBar*>(data)->Sync();
        break;
    default:
        break;
    }
    return result;
}

int CHubScrollBar::Scaled(int value) const
{
    return ::MulDiv(value, static_cast<int>(::GetDpiForWindow(m_host)), USER_DEFAULT_SCREEN_DPI);
}

bool CHubScrollBar::HostShowsBar() const
{
    const LONG_PTR style = ::GetWindowLongPtrW(m_host, GWL_STYLE);
    return (style & WS_VISIBLE) != 0 && (style & (Vertical() ? WS_VSCROLL : WS_HSCROLL)) != 0;
}

CRect CHubScrollBar::BarRectInParent() const
{
    CRect host;
    ::GetWindowRect(m_host, &host);
    GetParent()->ScreenToClient(&host);
    const UINT dpi = ::GetDpiForWindow(m_host);
    const int verticalWidth = ::GetSystemMetricsForDpi(SM_CXVSCROLL, dpi);
    if (Vertical())
        // Down to the bottom, over the grey square left in the corner when both bars show.
        return CRect(host.right - verticalWidth, host.top, host.right, host.bottom);
    const bool besideVertical = (::GetWindowLongPtrW(m_host, GWL_STYLE) & WS_VSCROLL) != 0;
    return CRect(host.left, host.bottom - ::GetSystemMetricsForDpi(SM_CYHSCROLL, dpi), host.right - (besideVertical ? verticalWidth : 0),
                 host.bottom);
}

int CHubScrollBar::TrackLength() const
{
    CRect client;
    GetClientRect(&client);
    int length = Vertical() ? client.Height() : client.Width();
    if (Vertical() && (::GetWindowLongPtrW(m_host, GWL_STYLE) & WS_HSCROLL) != 0)
        length -= ::GetSystemMetricsForDpi(SM_CYHSCROLL, ::GetDpiForWindow(m_host));
    return (std::max)(0, length - 2 * Scaled(kEndMargin));
}

ScrollThumbGeometry::ScrollRange CHubScrollBar::ReadRange() const
{
    SCROLLINFO info = { sizeof info, SIF_ALL };
    if (!::GetScrollInfo(m_host, m_bar, &info))
        return {};
    return { info.nMin, info.nMax, static_cast<int>(info.nPage), info.nPos };
}

ScrollThumbGeometry::ThumbSpan CHubScrollBar::Thumb() const
{
    auto thumb = ScrollThumbGeometry::ThumbOnTrack(m_range, { TrackLength(), Scaled(kMinThumbLength) });
    thumb.start += Scaled(kEndMargin);
    return thumb;
}

void CHubScrollBar::Sync()
{
    if (!GetSafeHwnd())
        return;
    if (!HostShowsBar())
    {
        if (IsWindowVisible())
            ShowWindow(SW_HIDE);
        return;
    }
    const CRect wanted = BarRectInParent();
    CRect current;
    GetWindowRect(&current);
    GetParent()->ScreenToClient(&current);
    const ScrollThumbGeometry::ScrollRange range = ReadRange();
    const bool moved = !IsWindowVisible() || current != wanted;
    if (moved)
        SetWindowPos(&wndTop, wanted.left, wanted.top, wanted.Width(), wanted.Height(), SWP_NOACTIVATE | SWP_SHOWWINDOW);
    if (moved || range.min != m_range.min || range.max != m_range.max || range.page != m_range.page || range.pos != m_range.pos)
    {
        m_range = range;
        Invalidate(FALSE);
    }
}

BOOL CHubScrollBar::OnEraseBkgnd(CDC* /*dc*/)
{
    // OnPaint fills the whole bar: erasing first would only make it flicker.
    return TRUE;
}

void CHubScrollBar::OnPaint()
{
    CPaintDC paint(this);
    CRect client;
    GetClientRect(&client);
    paint.FillSolidRect(&client, HubColors::Surface());
    const bool wide = m_hover || m_dragging;
    const int thickness = Scaled(wide ? kWideWidth : kThinWidth);
    const int across = Vertical() ? client.Width() : client.Height();
    const int crossStart = (across - thickness) / 2;
    const auto rectAlong = [&](int start, int length) {
        return Vertical() ? CRect(crossStart, start, crossStart + thickness, start + length)
                          : CRect(start, crossStart, start + length, crossStart + thickness);
    };

    CGdiObject* previousPen = paint.SelectStockObject(NULL_PEN);
    if (wide)
    {
        CBrush track(HubColors::Hover());
        CBrush* previous = paint.SelectObject(&track);
        const CRect trackRect = rectAlong(Scaled(kEndMargin), TrackLength());
        paint.RoundRect(&trackRect, CPoint(thickness, thickness));
        paint.SelectObject(previous);
    }
    const auto thumb = Thumb();
    CBrush accent(HubColors::Accent());
    CBrush* previous = paint.SelectObject(&accent);
    const CRect thumbRect = rectAlong(thumb.start, thumb.length);
    paint.RoundRect(&thumbRect, CPoint(thickness, thickness));
    paint.SelectObject(previous);
    paint.SelectObject(previousPen);
}

void CHubScrollBar::OnLButtonDown(UINT flags, CPoint point)
{
    CWnd::OnLButtonDown(flags, point);
    const auto thumb = Thumb();
    const int along = Along(point);
    if (along < thumb.start || along >= thumb.start + thumb.length)
    {
        ScrollHostByPage(along >= thumb.start + thumb.length);
        return;
    }
    m_dragging = true;
    m_grabOffset = along - thumb.start;
    SetCapture();
    Invalidate(FALSE);
}

void CHubScrollBar::OnLButtonUp(UINT flags, CPoint point)
{
    CWnd::OnLButtonUp(flags, point);
    if (m_dragging)
        ::ReleaseCapture();
}

void CHubScrollBar::OnCaptureChanged(CWnd* wnd)
{
    CWnd::OnCaptureChanged(wnd);
    if (!m_dragging)
        return;
    m_dragging = false;
    ::SendMessageW(m_host, Vertical() ? WM_VSCROLL : WM_HSCROLL, SB_ENDSCROLL, 0);
    Invalidate(FALSE);
}

void CHubScrollBar::OnMouseMove(UINT flags, CPoint point)
{
    CWnd::OnMouseMove(flags, point);
    if (!m_hover)
    {
        m_hover = true;
        TRACKMOUSEEVENT track = { sizeof track, TME_LEAVE, m_hWnd, 0 };
        ::TrackMouseEvent(&track);
        Invalidate(FALSE);
    }
    if (!m_dragging)
        return;
    const int thumbStart = Along(point) - m_grabOffset - Scaled(kEndMargin);
    const int position = ScrollThumbGeometry::PositionForThumb(m_range, { TrackLength(), Scaled(kMinThumbLength) }, thumbStart);
    if (position != m_range.pos)
        ScrollHostTo(position);
}

void CHubScrollBar::OnMouseLeave()
{
    CWnd::OnMouseLeave();
    m_hover = false;
    Invalidate(FALSE);
}

BOOL CHubScrollBar::OnMouseWheel(UINT flags, short delta, CPoint point)
{
    // Windows sends the wheel to the window under the mouse: the bar hands it to the control it covers.
    ::SendMessageW(m_host, WM_MOUSEWHEEL, MAKEWPARAM(flags, static_cast<WORD>(delta)), MAKELPARAM(point.x, point.y));
    return TRUE;
}

void CHubScrollBar::ScrollHostTo(int position)
{
    if (m_listView)
    {
        // A list in report mode scrolls by rows but LVM_SCROLL counts pixels.
        CRect row;
        if (ListView_GetItemRect(m_host, 0, &row, LVIR_BOUNDS))
            ListView_Scroll(m_host, 0, (position - m_range.pos) * row.Height());
    }
    else if (Vertical())
    {
        // A tree takes SB_THUMBPOSITION from its own drag of the thumb and ignores the position given with
        // it vertically: the position counts the visible rows, so the row at that index becomes the first one.
        HTREEITEM item = TreeView_GetRoot(m_host);
        for (int row = m_range.min; item && row < position; ++row)
            item = TreeView_GetNextVisible(m_host, item);
        if (item)
            TreeView_Select(m_host, item, TVGN_FIRSTVISIBLE);
    }
    else
        ::SendMessageW(m_host, WM_HSCROLL, MAKEWPARAM(SB_THUMBPOSITION, static_cast<WORD>(position)), 0);
    Sync();
}

void CHubScrollBar::ScrollHostByPage(bool forward)
{
    // SB_PAGEDOWN and SB_PAGERIGHT are the same code, as are SB_PAGEUP and SB_PAGELEFT.
    ::SendMessageW(m_host, Vertical() ? WM_VSCROLL : WM_HSCROLL, forward ? SB_PAGEDOWN : SB_PAGEUP, 0);
    Sync();
}
