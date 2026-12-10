#include "stdafx.h"
#include "HubFrame.h"

#include "HubColors.h"

#include <dwmapi.h>

#include <algorithm>
#include <string>

using namespace ConnectProfiles;

namespace
{
    constexpr int kDefaultTreeWidth = 280;
    constexpr int kMinimumPane = 120;
    constexpr int kGap = 5;
    constexpr int kPadding = 8;
    constexpr int kSearchIconWidth = 26;
    constexpr const wchar_t* kLayoutSection = L"Layout";
    constexpr const wchar_t* kTreeWidthEntry = L"TreeWidth";
    constexpr const wchar_t* kTreeShownEntry = L"TreeShown";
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
    m_treeWidth = static_cast<int>(AfxGetApp()->GetProfileInt(kLayoutSection, kTreeWidthEntry, kDefaultTreeWidth));
    m_treeShown = AfxGetApp()->GetProfileInt(kLayoutSection, kTreeShownEntry, 1) != 0;
    // Windows 11 gives the title bar a grey of its own: white, the frame reads as one surface with the menu
    // bar. Windows 10 does not know the attribute and keeps its caption; high contrast keeps the system's.
    if (!HubColors::UsesSystemColors())
    {
        const COLORREF caption = HubColors::Surface();
        ::DwmSetWindowAttribute(m_hWnd, DWMWA_CAPTION_COLOR, &caption, sizeof caption);
    }
}

// The client area less the status line, where the search box, the tree and the tabs go.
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
    m_search.ShowWindow(m_treeShown ? SW_SHOW : SW_HIDE);
    m_tree.ShowWindow(m_treeShown ? SW_SHOW : SW_HIDE);
    m_tabs.SetEmptyHint(m_treeShown ? L"Double-click a connection to open it"
                                    : L"Ctrl+B or View > Connections Pane shows the connections");
    if (!m_treeShown)
    {
        // Empty, the search box and the splitter are neither drawn nor grabbed.
        m_searchBox.SetRectEmpty();
        m_splitter.SetRectEmpty();
        m_tabs.MoveWindow(area);
        Invalidate();
        PlaceHosted();
        return;
    }
    const int gap = Scaled(kGap);
    const int padding = Scaled(kPadding);
    const int treeWidth = SplitPosition(Scaled(m_treeWidth), { area.Width() - gap, Scaled(kMinimumPane) });
    // The edit box has no border of its own: the frame draws a rounded one around it, with the magnifier.
    m_searchBox = CRect(area.left + padding, area.top + padding, area.left + treeWidth - padding, area.top + padding + m_searchHeight);
    const int editHeight = TextHeight(m_search, m_font) + 2;
    m_search.MoveWindow(m_searchBox.left + Scaled(kSearchIconWidth), m_searchBox.top + (m_searchBox.Height() - editHeight) / 2,
                        (std::max)(0, m_searchBox.Width() - Scaled(kSearchIconWidth) - padding), editHeight);
    const int treeTop = m_searchBox.bottom + padding / 2;
    m_tree.MoveWindow(area.left, treeTop, treeWidth, (std::max)(0, static_cast<int>(area.bottom) - treeTop));
    m_splitter = CRect(area.left + treeWidth, area.top, area.left + treeWidth + gap, area.bottom);
    m_tabs.MoveWindow(m_splitter.right, area.top, (std::max)(0, static_cast<int>(area.right - m_splitter.right)), area.Height());
    Invalidate();
    PlaceHosted();
}

BOOL CHubFrame::OnEraseBkgnd(CDC* dc)
{
    CRect client;
    GetClientRect(client);
    dc->FillSolidRect(client, HubColors::Surface());
    const int rule = m_splitter.left + m_splitter.Width() / 2;
    dc->FillSolidRect(rule, m_splitter.top, 1, m_splitter.Height(), HubColors::Rule());
    if (m_searchBox.IsRectEmpty())
        return TRUE;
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

// A press soon after another on the same spot comes as a double click: on the splitter it starts a drag too.
void CHubFrame::OnLButtonDblClk(UINT flags, CPoint point)
{
    if (m_splitter.PtInRect(point))
        OnLButtonDown(flags, point);
    else
        CFrameWnd::OnLButtonDblClk(flags, point);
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
    const CRect area = PaneArea();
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
    ShowTree(true);
    m_search.SetFocus();
    m_search.SetSel(0, -1);
}

void CHubFrame::OnToggleTree()
{
    ShowTree(!m_treeShown);
}

void CHubFrame::OnUpdateToggleTree(CCmdUI* cmdUI)
{
    cmdUI->SetCheck(m_treeShown ? 1 : 0);
}

void CHubFrame::ShowTree(bool shown)
{
    if (shown == m_treeShown)
        return;
    m_treeShown = shown;
    AfxGetApp()->WriteProfileInt(kLayoutSection, kTreeShownEntry, shown ? 1 : 0);
    RecalcLayout();
    if (shown)
    {
        m_tree.SetFocus();
        return;
    }
    // The focus would stay in a hidden window: it goes to the SQLane shown, or to the tabs without one.
    const int current = m_tabs.GetCurSel();
    if (current >= 0 && static_cast<std::size_t>(current) < m_hosted.size())
        m_hosted[static_cast<std::size_t>(current)]->Activate();
    else
        m_tabs.SetFocus();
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
