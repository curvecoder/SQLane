#include "stdafx.h"
#include "HubFrame.h"

#include <algorithm>
#include <string>

using namespace ConnectProfiles;

namespace
{
    constexpr int kDefaultTreeWidth = 280;
    constexpr int kMinimumPane = 120;
    constexpr int kGap = 5;
    constexpr const wchar_t* kLayoutSection = L"Layout";
    constexpr const wchar_t* kTreeWidthEntry = L"TreeWidth";

    bool IsBlank(const std::wstring& text)
    {
        return text.find_first_not_of(L" \t") == std::wstring::npos;
    }
}

void CHubFrame::SetUpLayout()
{
    m_search.SetFont(&m_font);
    m_search.SetCueBanner(L"Search connections (Ctrl+F)", TRUE);
    CClientDC dc(&m_search);
    CFont* previous = dc.SelectObject(&m_font);
    TEXTMETRIC metrics = {};
    dc.GetTextMetrics(&metrics);
    dc.SelectObject(previous);
    m_searchHeight = metrics.tmHeight + Scaled(8);
    m_treeWidth = static_cast<int>(AfxGetApp()->GetProfileInt(kLayoutSection, kTreeWidthEntry, kDefaultTreeWidth));
}

void CHubFrame::RecalcLayout(BOOL notify)
{
    CFrameWnd::RecalcLayout(notify);
    if (!m_tree.GetSafeHwnd())
        return;
    CRect area;
    RepositionBars(AFX_IDW_CONTROLBAR_FIRST, AFX_IDW_CONTROLBAR_LAST, 0, reposQuery, area);
    const int gap = Scaled(kGap);
    const int treeWidth = SplitPosition(Scaled(m_treeWidth), { area.Width() - gap, Scaled(kMinimumPane) });
    m_search.MoveWindow(area.left, area.top, treeWidth, m_searchHeight);
    const int treeTop = area.top + m_searchHeight + gap;
    m_tree.MoveWindow(area.left, treeTop, treeWidth, (std::max)(0, static_cast<int>(area.bottom) - treeTop));
    m_splitter = CRect(area.left + treeWidth, area.top, area.left + treeWidth + gap, area.bottom);
    m_tabs.MoveWindow(m_splitter.right, area.top, (std::max)(0, static_cast<int>(area.right - m_splitter.right)), area.Height());
    PlaceHosted();
}

BOOL CHubFrame::OnSetCursor(CWnd* window, UINT hitTest, UINT message)
{
    CPoint point;
    ::GetCursorPos(&point);
    ScreenToClient(&point);
    if (window == this && hitTest == HTCLIENT && (m_dragging || m_splitter.PtInRect(point)))
    {
        ::SetCursor(::LoadCursor(nullptr, IDC_SIZEWE));
        return TRUE;
    }
    return CFrameWnd::OnSetCursor(window, hitTest, message);
}

void CHubFrame::OnLButtonDown(UINT flags, CPoint point)
{
    if (!m_splitter.PtInRect(point))
    {
        CFrameWnd::OnLButtonDown(flags, point);
        return;
    }
    m_dragging = true;
    m_dragOffset = point.x - m_splitter.left;
    SetCapture();
}

void CHubFrame::OnMouseMove(UINT flags, CPoint point)
{
    if (m_dragging)
        MoveSplitter(point.x - m_dragOffset);
    CFrameWnd::OnMouseMove(flags, point);
}

void CHubFrame::OnLButtonUp(UINT flags, CPoint point)
{
    // Releasing the capture ends the drag in OnCaptureChanged, which also sees a capture taken away.
    if (m_dragging)
        ::ReleaseCapture();
    CFrameWnd::OnLButtonUp(flags, point);
}

void CHubFrame::OnCaptureChanged(CWnd* window)
{
    if (m_dragging)
    {
        m_dragging = false;
        AfxGetApp()->WriteProfileInt(kLayoutSection, kTreeWidthEntry, m_treeWidth);
    }
    CFrameWnd::OnCaptureChanged(window);
}

// `x`, where the left edge of the splitter goes, is kept within the window; the width is stored at 96 dpi,
// so that it stays the same on a screen of another scale.
void CHubFrame::MoveSplitter(int x)
{
    CRect area;
    RepositionBars(AFX_IDW_CONTROLBAR_FIRST, AFX_IDW_CONTROLBAR_LAST, 0, reposQuery, area);
    const int width = SplitPosition(x - area.left, { area.Width() - Scaled(kGap), Scaled(kMinimumPane) });
    m_treeWidth = ::MulDiv(width, USER_DEFAULT_SCREEN_DPI, static_cast<int>(::GetDpiForWindow(m_hWnd)));
    RecalcLayout();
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
