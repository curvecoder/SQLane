#include "stdafx.h"
#include "HubFrame.h"

#include "HubColors.h"

#include <dwmapi.h>

#include <algorithm>
#include <string>

using namespace ConnectProfiles;

namespace
{
    constexpr int kPadding = 8;
    // The list of the open sessions shows this many rows; more scroll.
    constexpr int kSessionRows = 6;
    constexpr int kSearchIconWidth = 26;
    // The magnifier of Segoe MDL2 Assets, a font of Windows 10 and 11.
    constexpr wchar_t kSearchGlyph = L'\uE721';

    bool IsBlank(const std::wstring& text)
    {
        return text.find_first_not_of(L" \t") == std::wstring::npos;
    }

    int TextHeight(CWnd& window, CFont& font)
    {
        CClientDC dc(&window);
        CFont* previous = dc.SelectObject(&font);
        TEXTMETRIC metrics = {};
        dc.GetTextMetrics(&metrics);
        dc.SelectObject(previous);
        return metrics.tmHeight;
    }
}

void CHubFrame::SetUpLayout()
{
    m_search.SetFont(&m_font);
    m_search.SetCueBanner(L"Search connections (Ctrl+F)", TRUE);
    const int textHeight = TextHeight(m_search, m_font);
    m_searchHeight = textHeight + Scaled(12);
    m_tree.SetItemHeight(static_cast<SHORT>(textHeight + Scaled(8)));
    LOGFONTW icon = {};
    icon.lfHeight = -Scaled(12);
    icon.lfWeight = FW_NORMAL;
    icon.lfCharSet = DEFAULT_CHARSET;
    wcscpy_s(icon.lfFaceName, L"Segoe MDL2 Assets");
    m_iconFont.CreateFontIndirect(&icon);
    // Windows 11 gives the title bar a grey of its own: white, the frame reads as one surface with the menu
    // bar. Windows 10 does not know the attribute and keeps its caption; high contrast keeps the system's.
    if (!HubColors::UsesSystemColors())
    {
        const COLORREF caption = HubColors::Surface();
        ::DwmSetWindowAttribute(m_hWnd, DWMWA_CAPTION_COLOR, &caption, sizeof caption);
    }
}

// The client area less the status line, where the search box, the tree and the open sessions go.
CRect CHubFrame::PaneArea() const
{
    CRect area;
    GetClientRect(area);
    area.bottom = (std::max)(area.top, area.bottom - m_status.Height());
    return area;
}

void CHubFrame::RecalcLayout(BOOL notify)
{
    CFrameWnd::RecalcLayout(notify);
    if (!m_tree.GetSafeHwnd())
        return;
    CRect client;
    GetClientRect(client);
    const CRect area = PaneArea();
    m_status.MoveWindow(client.left, area.bottom, client.Width(), client.bottom - area.bottom);
    const int padding = Scaled(kPadding);
    // The edit box has no border of its own: the frame draws a rounded one around it, with the magnifier.
    m_searchBox = CRect(area.left + padding, area.top + padding, area.right - padding, area.top + padding + m_searchHeight);
    const int editHeight = TextHeight(m_search, m_font) + 2;
    m_search.MoveWindow(m_searchBox.left + Scaled(kSearchIconWidth), m_searchBox.top + (m_searchBox.Height() - editHeight) / 2,
                        (std::max)(0, m_searchBox.Width() - Scaled(kSearchIconWidth) - padding), editHeight);
    const int treeTop = m_searchBox.bottom + padding / 2;
    const int listTop = (std::max)(treeTop, static_cast<int>(area.bottom) - m_sessions.HeightFor(kSessionRows));
    m_sessionsTitle = CRect(area.left + padding, (std::max)(treeTop, listTop - m_searchHeight), area.right - padding, listTop);
    m_tree.MoveWindow(area.left, treeTop, area.Width(), (std::max)(0, static_cast<int>(m_sessionsTitle.top) - treeTop));
    m_sessions.MoveWindow(area.left, listTop, area.Width(), (std::max)(0, static_cast<int>(area.bottom) - listTop));
    m_sessions.FitColumn();
    Invalidate();
}

BOOL CHubFrame::OnEraseBkgnd(CDC* dc)
{
    CRect client;
    GetClientRect(client);
    dc->FillSolidRect(client, HubColors::Surface());
    // A rule over the title of the open sessions parts them from the tree.
    dc->FillSolidRect(client.left, m_sessionsTitle.top, client.Width(), 1, HubColors::Rule());
    CFont* titleFont = dc->SelectObject(&m_font);
    dc->SetBkMode(TRANSPARENT);
    dc->SetTextColor(HubColors::MutedText());
    const std::wstring title = L"Open sessions (" + std::to_wstring(m_sessionCount) + L")";
    CRect titleArea = m_sessionsTitle;
    dc->DrawText(title.c_str(), static_cast<int>(title.size()), titleArea, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    dc->SelectObject(titleFont);
    const bool focused = ::GetFocus() == m_search.GetSafeHwnd();
    CPen pen(PS_SOLID, 1, focused ? HubColors::Accent() : HubColors::FieldBorder());
    CPen* previousPen = dc->SelectObject(&pen);
    CBrush* previousBrush = static_cast<CBrush*>(dc->SelectStockObject(NULL_BRUSH));
    dc->RoundRect(m_searchBox, CPoint(Scaled(8), Scaled(8)));
    dc->SelectObject(previousBrush);
    dc->SelectObject(previousPen);
    CFont* previousFont = dc->SelectObject(&m_iconFont);
    dc->SetBkMode(TRANSPARENT);
    dc->SetTextColor(HubColors::MutedText());
    CRect icon(m_searchBox.left, m_searchBox.top, m_searchBox.left + Scaled(kSearchIconWidth), m_searchBox.bottom);
    dc->DrawText(&kSearchGlyph, 1, icon, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
    dc->SelectObject(previousFont);
    return TRUE;
}

void CHubFrame::OnSearchFocus()
{
    CRect box = m_searchBox;
    box.InflateRect(1, 1);
    InvalidateRect(box);
}

std::wstring CHubFrame::SearchText() const
{
    CString text;
    m_search.GetWindowText(text);
    return std::wstring(text);
}

void CHubFrame::FillTree()
{
    m_tree.Fill(m_catalog, m_searching ? std::vector<FolderPath>() : m_collapsed, SearchText());
}

void CHubFrame::ClearSearch()
{
    if (m_search.GetWindowTextLength() > 0)
        m_search.SetWindowText(L"");
}

void CHubFrame::OnSearchChange()
{
    const TreeSelection selection = CurrentSelection();
    const bool searching = !IsBlank(SearchText());
    if (searching && !m_searching)
        m_collapsed = m_tree.CollapsedFolders();
    m_searching = searching;
    FillTree();
    Reselect(selection);
    // The selection was left out by the search: the first connection found takes it, ready for Enter.
    if (m_searching && !m_tree.GetSelectedItem())
    {
        if (HTREEITEM first = m_tree.FirstVisibleConnection())
            m_tree.SelectItem(first);
    }
    UpdateStatus();
}

void CHubFrame::OnFind()
{
    m_search.SetFocus();
    m_search.SetSel(0, -1);
}

// Down and Enter go from the search box to the connections found; Escape empties the box, from the box or
// from the tree, unless a folder name is being typed.
bool CHubFrame::HandleSearchKey(const MSG& message)
{
    if (message.message != WM_KEYDOWN)
        return false;
    const bool inSearch = message.hwnd == m_search.GetSafeHwnd();
    const bool inTree = message.hwnd == m_tree.GetSafeHwnd() && !m_tree.GetEditControl();
    if (message.wParam == VK_ESCAPE && (inSearch || inTree) && m_search.GetWindowTextLength() > 0)
    {
        ClearSearch();
        return true;
    }
    if (inSearch && (message.wParam == VK_DOWN || message.wParam == VK_RETURN))
    {
        m_tree.SetFocus();
        return true;
    }
    return false;
}
