// A thin scroll bar in the blue of the Hub, laid over the scroll bar Windows draws grey in a tree or a
// list. The control keeps its own scroll bar and its scrolling: this window, a sibling above it, only
// covers that bar, draws the thumb from the control's SCROLLINFO and turns a drag or a click into the
// scroll messages of the control. The control needs WS_CLIPSIBLINGS so that it does not paint over it.

#pragma once

#include "Controls/ScrollThumbGeometry.h"

class CHubScrollBar : public CWnd
{
public:
    // bar is SB_VERT or SB_HORZ; host is a tree view or a list view in report mode, already created.
    BOOL Create(CWnd& host, int bar);

    // Places the bar over the scroll bar of the host and redraws the thumb when the host scrolled.
    void Sync();

protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* dc);
    afx_msg void OnLButtonDown(UINT flags, CPoint point);
    afx_msg void OnLButtonUp(UINT flags, CPoint point);
    afx_msg void OnMouseMove(UINT flags, CPoint point);
    afx_msg void OnMouseLeave();
    afx_msg BOOL OnMouseWheel(UINT flags, short delta, CPoint point);
    afx_msg void OnCaptureChanged(CWnd* wnd);
    DECLARE_MESSAGE_MAP()

private:
    static LRESULT CALLBACK HostProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR data);

    int Scaled(int value) const;
    bool Vertical() const { return m_bar == SB_VERT; }
    bool HostShowsBar() const;
    CRect BarRectInParent() const;
    int TrackLength() const;
    ScrollThumbGeometry::ScrollRange ReadRange() const;
    ScrollThumbGeometry::ThumbSpan Thumb() const;
    int Along(CPoint point) const { return Vertical() ? point.y : point.x; }
    void ScrollHostTo(int position);
    void ScrollHostByPage(bool forward);

    HWND m_host = nullptr;
    int m_bar = SB_VERT;
    bool m_listView = false;
    ScrollThumbGeometry::ScrollRange m_range = {};
    bool m_hover = false;
    bool m_dragging = false;
    int m_grabOffset = 0;
};
