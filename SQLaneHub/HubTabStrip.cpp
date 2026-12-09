#include "stdafx.h"
#include "HubTabStrip.h"

namespace
{
    // The item data of a tab: its folder colour, with this bit set when it has one (a COLORREF never uses it).
    constexpr LPARAM kHasColor = 0x01000000;
    constexpr int kBandHeight = 3;
    constexpr int kCloseWidth = 18;
    constexpr int kTextMargin = 6;
}

BEGIN_MESSAGE_MAP(CHubTabStrip, CTabCtrl)
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONUP()
    ON_WM_MBUTTONUP()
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
}

void CHubTabStrip::SetTabColor(int index, std::optional<COLORREF> color)
{
    TCITEMW item = {};
    item.mask = TCIF_PARAM;
    item.lParam = color ? static_cast<LPARAM>(*color) | kHasColor : 0;
    SetItem(index, &item);
    CRect tab;
    if (GetItemRect(index, tab))
        InvalidateRect(tab);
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

void CHubTabStrip::DrawItem(LPDRAWITEMSTRUCT drawItem)
{
    CDC* dc = CDC::FromHandle(drawItem->hDC);
    const CRect tab(drawItem->rcItem);
    const bool selected = (drawItem->itemState & ODS_SELECTED) != 0;
    dc->FillSolidRect(tab, ::GetSysColor(selected ? COLOR_WINDOW : COLOR_BTNFACE));

    wchar_t text[256] = {};
    TCITEMW item = {};
    item.mask = TCIF_TEXT | TCIF_PARAM;
    item.pszText = text;
    item.cchTextMax = static_cast<int>(std::size(text));
    GetItem(static_cast<int>(drawItem->itemID), &item);
    if (item.lParam & kHasColor)
        dc->FillSolidRect(tab.left, tab.top, tab.Width(), Scaled(kBandHeight), static_cast<COLORREF>(item.lParam & ~kHasColor));

    CFont* font = dc->SelectObject(GetFont());
    dc->SetBkMode(TRANSPARENT);
    dc->SetTextColor(::GetSysColor(selected ? COLOR_WINDOWTEXT : COLOR_GRAYTEXT));
    CRect label = tab;
    label.left += Scaled(kTextMargin);
    label.right = CloseArea(tab).left;
    dc->DrawText(text, -1, label, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
    CRect close = CloseArea(tab);
    dc->DrawText(L"\u00D7", 1, close, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
    dc->SelectObject(font);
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

void CHubTabStrip::OnLButtonDown(UINT flags, CPoint point)
{
    m_pressedCross = CrossAt(point);
    CTabCtrl::OnLButtonDown(flags, point);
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
