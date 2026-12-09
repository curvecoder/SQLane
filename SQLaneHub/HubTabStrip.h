// The tabs of the Hub, one per SQLane: a band in the colour of the connection's folder above the label,
// and a cross that asks the SQLane to close. A click on the cross, or a middle click on a tab, sends
// WM_HUB_CLOSE_TAB to the parent with the index of the tab.

#pragma once

#include <optional>

constexpr UINT WM_HUB_CLOSE_TAB = WM_APP + 1;

class CHubTabStrip : public CTabCtrl
{
public:
    void InsertTab(int index, const CString& label, std::optional<COLORREF> color);
    void SetTabColor(int index, std::optional<COLORREF> color);

protected:
    void DrawItem(LPDRAWITEMSTRUCT drawItem) override;
    afx_msg void OnLButtonDown(UINT flags, CPoint point);
    afx_msg void OnLButtonUp(UINT flags, CPoint point);
    afx_msg void OnMButtonUp(UINT flags, CPoint point);
    DECLARE_MESSAGE_MAP()

private:
    int TabAt(CPoint point);
    // The close cross under the mouse when the button went down: a tab closes only when the button is
    // released over the cross it was pressed on.
    int CrossAt(CPoint point);
    int m_pressedCross = -1;
    CRect CloseArea(const CRect& tab) const;
    int Scaled(int value) const;
};
