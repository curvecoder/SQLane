#include "stdafx.h"
#include "HubStatusBar.h"

#include "HubColors.h"

namespace
{
    constexpr int kClientWidth = 240;
    constexpr int kOpenWidth = 80;
    constexpr int kMargin = 8;
}

BEGIN_MESSAGE_MAP(CHubStatusBar, CWnd)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_SIZE()
END_MESSAGE_MAP()

BOOL CHubStatusBar::Create(CWnd* parent, UINT id, CFont& font)
{
    if (!CWnd::Create(nullptr, nullptr, WS_CHILD | WS_VISIBLE, CRect(), parent, id))
        return FALSE;
    m_font = &font;
    CClientDC dc(this);
    CFont* previous = dc.SelectObject(m_font);
    TEXTMETRIC metrics = {};
    dc.GetTextMetrics(&metrics);
    dc.SelectObject(previous);
    m_height = metrics.tmHeight + Scaled(8);
    return TRUE;
}

int CHubStatusBar::Scaled(int value) const
{
    return ::MulDiv(value, static_cast<int>(::GetDpiForWindow(m_hWnd)), USER_DEFAULT_SCREEN_DPI);
}

void CHubStatusBar::SetPaneText(Pane pane, const std::wstring& text)
{
    if (m_texts[pane] == text)
        return;
    m_texts[pane] = text;
    Invalidate();
}

BOOL CHubStatusBar::OnEraseBkgnd(CDC* /*dc*/)
{
    // OnPaint fills the whole line: erasing first would only make it flicker.
    return TRUE;
}

void CHubStatusBar::OnSize(UINT type, int cx, int cy)
{
    CWnd::OnSize(type, cx, cy);
    Invalidate();
}

void CHubStatusBar::OnPaint()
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
    memory.FillSolidRect(client.left, client.top, client.Width(), 1, HubColors::Rule());
    CFont* previousFont = memory.SelectObject(m_font);
    memory.SetBkMode(TRANSPARENT);
    memory.SetTextColor(HubColors::MutedText());
    const int margin = Scaled(kMargin);
    CRect open(client.right - Scaled(kOpenWidth), client.top + 1, client.right - margin, client.bottom);
    CRect clientPane(open.left - Scaled(kClientWidth), open.top, open.left - margin, open.bottom);
    CRect folder(client.left + margin, open.top, clientPane.left - margin, open.bottom);
    const UINT format = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX;
    memory.DrawText(m_texts[Folder].c_str(), folder, format | DT_LEFT);
    memory.DrawText(m_texts[Client].c_str(), clientPane, format | DT_LEFT);
    memory.DrawText(m_texts[Open].c_str(), open, format | DT_RIGHT);
    paint.BitBlt(0, 0, client.Width(), client.Height(), &memory, 0, 0, SRCCOPY);
    memory.SelectObject(previousFont);
    memory.SelectObject(previousBitmap);
}
