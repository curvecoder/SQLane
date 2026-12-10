// The tabs of the Hub, one per SQLane, drawn flat on white: the label, a square in the colour of the
// connection's folder, a line under the current tab in that colour, and a cross that asks the SQLane to
// close. A click on the cross, or a middle click on a tab, sends WM_HUB_CLOSE_TAB to the parent with the
// index of the tab. With no tab, the strip says how to open one.

#pragma once

#include <optional>

constexpr UINT WM_HUB_CLOSE_TAB = WM_APP + 1;

class CHubTabStrip : public CTabCtrl
{
public:
    void InsertTab(int index, const CString& label, std::optional<COLORREF> color);
    void SetTabColor(int index, std::optional<COLORREF> color);
    // The text shown with no tab open, which names how to open a connection.
    void SetEmptyHint(const CString& hint);
    // Where the SQLane of the current tab goes, in screen coordinates: the strip below the row of tabs.
    CRect PageRect() const;

protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* dc);
    afx_msg void OnLButtonDown(UINT flags, CPoint point);
    afx_msg void OnLButtonUp(UINT flags, CPoint point);
    afx_msg void OnMButtonUp(UINT flags, CPoint point);
    afx_msg void OnMouseMove(UINT flags, CPoint point);
    afx_msg void OnMouseLeave();
    DECLARE_MESSAGE_MAP()

private:
    void PaintTab(CDC& dc, int index, const CRect& tab);
    void PaintEmpty(CDC& dc, const CRect& client);
    int TabAt(CPoint point);
    // The close cross under the mouse when the button went down: a tab closes only when the button is
    // released over the cross it was pressed on.
    int CrossAt(CPoint point);
    CRect CloseArea(const CRect& tab) const;
    int RowBottom() const;
    int Scaled(int value) const;

    int m_pressedCross = -1;
    int m_hotTab = -1;
    bool m_tracking = false;
    CString m_emptyHint;
};
