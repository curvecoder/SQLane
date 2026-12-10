#include "stdafx.h"
#include "HubTabStrip.h"

#include "HubColors.h"

#include <iterator>

namespace
{
    // The item data of a tab: its folder colour, with this bit set when it has one (a COLORREF never uses it).
    constexpr LPARAM kHasColor = 0x01000000;
    constexpr int kLineHeight = 3;
    constexpr int kSwatch = 8;
    constexpr int kCloseWidth = 22;
    constexpr int kTextMargin = 10;
}

BEGIN_MESSAGE_MAP(CHubTabStrip, CTabCtrl)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONUP()
    ON_WM_MBUTTONUP()
    ON_WM_MOUSEMOVE()
    ON_WM_MOUSELEAVE()
END_MESSAGE_MAP()

void CHubTabStrip::InsertTab(int index, const CString& label, std::optional<COLORREF> color)
{
    TCITEMW item = {};
    item.mask = TCIF_TEXT | TCIF_PARAM;
    CString text = label;
    item.pszText = text.GetBuffer();
    item.lParam = color ? static_cast<LPARAM>(*color) | kHasColor : 0;
    InsertItem(index, &item);
    text.ReleaseBuffer();
    Invalidate();
}

void CHubTabStrip::SetTabColor(int index, std::optional<COLORREF> color)
{
    TCITEMW item = {};
    item.mask = TCIF_PARAM;
    item.lParam = color ? static_cast<LPARAM>(*color) | kHasColor : 0;
    SetItem(index, &item);
    Invalidate();
}

int CHubTabStrip::Scaled(int value) const
{
    return ::MulDiv(value, static_cast<int>(::GetDpiForWindow(m_hWnd)), USER_DEFAULT_SCREEN_DPI);
}

CRect CHubTabStrip::CloseArea(const CRect& tab) const
{
    CRect area = tab;
    area.left = area.right - Scaled(kCloseWidth);
    return area;
}

// The tab control lays its tabs out with a margin of its own above and around them; the row ends below the
// lowest tab.
int CHubTabStrip::RowBottom() const
{
    CRect tab;
    if (GetItemCount() > 0 && GetItemRect(0, tab))
        return tab.bottom;
    return 0;
}

CRect CHubTabStrip::PageRect() const
{
    CRect page;
    GetClientRect(page);
    page.top = RowBottom() + 1;
    ClientToScreen(page);
    return page;
}

BOOL CHubTabStrip::OnEraseBkgnd(CDC* /*dc*/)
{
    // OnPaint fills the whole strip: erasing first would only make it flicker.
    return TRUE;
}

// The whole strip is drawn here, in place of the painting of the tab control, which gives its tabs and its
// page the raised frame of the system. The control still lays the tabs out and tracks the current one.
void CHubTabStrip::OnPaint()
{
    CPaintDC paint(this);
    CRect client;
    GetClientRect(client);
    CDC memory;
    memory.CreateCompatibleDC(&paint);
    CBitmap bitmap;
    bitmap.CreateCompatibleBitmap(&paint, client.Width(), client.Height());
    CBitmap* previousBitmap = memory.SelectObject(&bitmap);
    memory.FillSolidRect(client, HubColors::Surface());
    CFont* previousFont = memory.SelectObject(GetFont());
    memory.SetBkMode(TRANSPARENT);
    const int count = GetItemCount();
    if (count == 0)
        PaintEmpty(memory, client);
    else
    {
        memory.FillSolidRect(client.left, RowBottom(), client.Width(), 1, HubColors::Rule());
        for (int index = 0; index < count; ++index)
        {
            CRect tab;
            if (GetItemRect(index, tab))
                PaintTab(memory, index, tab);
        }
    }
    paint.BitBlt(0, 0, client.Width(), client.Height(), &memory, 0, 0, SRCCOPY);
    memory.SelectObject(previousFont);
    memory.SelectObject(previousBitmap);
}

void CHubTabStrip::SetEmptyHint(const CString& hint)
{
    m_emptyHint = hint;
    Invalidate();
}

void CHubTabStrip::PaintEmpty(CDC& dc, const CRect& client)
{
    dc.SetTextColor(HubColors::MutedText());
    CRect text = client;
    dc.DrawText(m_emptyHint, text, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
}

void CHubTabStrip::PaintTab(CDC& dc, int index, const CRect& tab)
{
    wchar_t text[256] = {};
    TCITEMW item = {};
    item.mask = TCIF_TEXT | TCIF_PARAM;
    item.pszText = text;
    item.cchTextMax = static_cast<int>(std::size(text));
    GetItem(index, &item);
    const bool selected = index == GetCurSel();
    const std::optional<COLORREF> color = (item.lParam & kHasColor) != 0
        ? std::optional<COLORREF>(static_cast<COLORREF>(item.lParam & ~kHasColor)) : std::nullopt;

    if (!selected && index == m_hotTab)
        dc.FillSolidRect(tab.left, tab.top, tab.Width(), tab.Height() - 1, HubColors::Hover());
    if (selected)
        dc.FillSolidRect(tab.left, tab.bottom - Scaled(kLineHeight), tab.Width(), Scaled(kLineHeight), color.value_or(HubColors::Accent()));

    CRect label = tab;
    label.left += Scaled(kTextMargin);
    label.right = CloseArea(tab).left;
    if (color)
    {
        const int swatch = Scaled(kSwatch);
        const int top = tab.top + (tab.Height() - swatch) / 2;
        CBrush brush(*color);
        CBrush* previousBrush = dc.SelectObject(&brush);
        CPen* previousPen = static_cast<CPen*>(dc.SelectStockObject(NULL_PEN));
        dc.RoundRect(label.left, top, label.left + swatch + 1, top + swatch + 1, Scaled(3), Scaled(3));
        dc.SelectObject(previousPen);
        dc.SelectObject(previousBrush);
        label.left += swatch + Scaled(6);
    }
    dc.SetTextColor(selected ? HubColors::Text() : HubColors::MutedText());
    dc.DrawText(text, -1, label, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
    dc.SetTextColor(HubColors::MutedText());
    CRect close = CloseArea(tab);
    dc.DrawText(L"\u00D7", 1, close, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
}

int CHubTabStrip::TabAt(CPoint point)
{
    TCHITTESTINFO hit = {};
    hit.pt = point;
    return HitTest(&hit);
}

int CHubTabStrip::CrossAt(CPoint point)
{
    const int index = TabAt(point);
    if (index < 0)
        return -1;
    CRect tab;
    GetItemRect(index, tab);
    return CloseArea(tab).PtInRect(point) ? index : -1;
}

void CHubTabStrip::OnMouseMove(UINT flags, CPoint point)
{
    CTabCtrl::OnMouseMove(flags, point);
    if (!m_tracking)
    {
        TRACKMOUSEEVENT track = { sizeof track, TME_LEAVE, m_hWnd, 0 };
        m_tracking = ::TrackMouseEvent(&track) != FALSE;
    }
    const int hot = TabAt(point);
    if (hot == m_hotTab)
        return;
    m_hotTab = hot;
    Invalidate();
}

void CHubTabStrip::OnMouseLeave()
{
    m_tracking = false;
    if (m_hotTab < 0)
        return;
    m_hotTab = -1;
    Invalidate();
}

void CHubTabStrip::OnLButtonDown(UINT flags, CPoint point)
{
    m_pressedCross = CrossAt(point);
    CTabCtrl::OnLButtonDown(flags, point);
    Invalidate();
}

void CHubTabStrip::OnLButtonUp(UINT flags, CPoint point)
{
    CTabCtrl::OnLButtonUp(flags, point);
    const int pressed = m_pressedCross;
    m_pressedCross = -1;
    if (pressed >= 0 && CrossAt(point) == pressed)
        GetParent()->PostMessage(WM_HUB_CLOSE_TAB, static_cast<WPARAM>(pressed));
}

void CHubTabStrip::OnMButtonUp(UINT flags, CPoint point)
{
    CTabCtrl::OnMButtonUp(flags, point);
    const int index = TabAt(point);
    if (index >= 0)
        GetParent()->PostMessage(WM_HUB_CLOSE_TAB, static_cast<WPARAM>(index));
}
