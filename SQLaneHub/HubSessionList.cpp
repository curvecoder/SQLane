#include "stdafx.h"
#include "HubSessionList.h"

#include "resource.h"

#include <uxtheme.h>

#include <algorithm>

using namespace ConnectProfiles;

BOOL CHubSessionList::Create(CWnd* parent, UINT id, CFont& font)
{
    const DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_NOCOLUMNHEADER | LVS_SINGLESEL | LVS_SHOWSELALWAYS;
    if (!CListCtrl::Create(style, CRect(), parent, id))
        return FALSE;
    ::SetWindowTheme(m_hWnd, L"Explorer", nullptr);
    SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    SetFont(&font);
    InsertColumn(0, L"");
    m_images.Create(m_hWnd);
    const int size = ::GetSystemMetricsForDpi(SM_CXSMICON, ::GetDpiForWindow(m_hWnd));
    HICON sqlane = static_cast<HICON>(::LoadImageW(AfxGetResourceHandle(), MAKEINTRESOURCEW(IDR_MAINFRAME), IMAGE_ICON, size, size, 0));
    m_sqlaneImage = m_images.Add(sqlane);
    ::DestroyIcon(sqlane);
    SetImageList(CImageList::FromHandle(m_images.Handle()), LVSIL_SMALL);
    return TRUE;
}

void CHubSessionList::Show(const std::vector<SessionRow>& rows)
{
    if (rows == m_rows)
        return;
    const std::optional<DWORD> selected = SelectedProcess();
    SetRedraw(FALSE);
    DeleteAllItems();
    m_rows = rows;
    for (std::size_t row = 0; row < m_rows.size(); ++row)
    {
        // A SQLane whose connection is in a coloured folder shows that folder; the others, the icon of SQLane.
        const int image = m_rows[row].color ? m_images.FolderImage(m_rows[row].color) : m_sqlaneImage;
        const int item = InsertItem(static_cast<int>(row), m_rows[row].label.c_str(), image);
        SetItemData(item, m_rows[row].processId);
        if (selected == std::optional<DWORD>(m_rows[row].processId))
            SetItemState(item, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    }
    FitColumn();
    SetRedraw(TRUE);
    Invalidate();
}

std::optional<DWORD> CHubSessionList::SelectedProcess() const
{
    const int item = GetNextItem(-1, LVNI_SELECTED);
    if (item < 0)
        return std::nullopt;
    return static_cast<DWORD>(GetItemData(item));
}

void CHubSessionList::Select(int row)
{
    if (row < 0 || row >= GetItemCount())
        return;
    SetItemState(row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    EnsureVisible(row, FALSE);
}

int CHubSessionList::HeightFor(int rows) const
{
    const UINT dpi = ::GetDpiForWindow(m_hWnd);
    const int icon = ::GetSystemMetricsForDpi(SM_CYSMICON, dpi);
    CClientDC dc(const_cast<CHubSessionList*>(this));
    CFont* previous = dc.SelectObject(GetFont());
    TEXTMETRIC metrics = {};
    dc.GetTextMetrics(&metrics);
    dc.SelectObject(previous);
    const int row = (std::max)(static_cast<int>(metrics.tmHeight), icon) + ::MulDiv(6, static_cast<int>(dpi), USER_DEFAULT_SCREEN_DPI);
    return rows * row + ::MulDiv(4, static_cast<int>(dpi), USER_DEFAULT_SCREEN_DPI);
}

void CHubSessionList::FitColumn()
{
    CRect client;
    GetClientRect(client);
    SetColumnWidth(0, client.Width());
}
