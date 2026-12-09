// The status line of the Hub: the folder or the state of the file on the left, then the Oracle client and the
// number of SQLanes open, on white under a rule. A plain window rather than a CStatusBar, whose panes MFC
// draws grey and in which the frame would write the prompts of the menu items.

#pragma once

#include <array>
#include <string>

class CHubStatusBar : public CWnd
{
public:
    enum Pane { Folder, Client, Open, PaneCount };

    BOOL Create(CWnd* parent, UINT id, CFont& font);
    void SetPaneText(Pane pane, const std::wstring& text);
    int Height() const { return m_height; }

protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* dc);
    afx_msg void OnSize(UINT type, int cx, int cy);
    DECLARE_MESSAGE_MAP()

private:
    int Scaled(int value) const;

    std::array<std::wstring, PaneCount> m_texts;
    CFont* m_font = nullptr;
    int m_height = 0;
};
