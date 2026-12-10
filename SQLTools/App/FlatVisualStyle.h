/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2020 Aleksey Kochetov

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
*/

#pragma once

// Flat rendering of the docking frame - toolbars, document and pane tabs, pane captions - on a white or
// neutral grey chrome (the WhiteChrome setting) with a single accent colour, in the manner of current
// Windows applications.
// Everything it does not draw itself (menus, combo boxes, status bar, check boxes, scroll buttons)
// stays with the Windows 7 renderer it derives from, so those parts keep following the system theme.
// The highlights and tabs are rounded as in Windows 11, whose rounded corners the floating frames also
// get from the system.
// In high contrast mode every override hands back to that renderer: the user's system colours win.
class FlatVisualStyle : public CMFCVisualManagerWindows7
{
    DECLARE_DYNCREATE(FlatVisualStyle)

public:
    FlatVisualStyle();

    void OnUpdateSystemColors() override;

    void OnFillBarBackground(CDC* pDC, CBasePane* pBar, CRect rectClient, CRect rectClip, BOOL bNCArea = FALSE) override;
    void OnFillButtonInterior(CDC* pDC, CMFCToolBarButton* pButton, CRect rect, CMFCVisualManager::AFX_BUTTON_STATE state) override;
    void OnDrawButtonBorder(CDC* pDC, CMFCToolBarButton* pButton, CRect rect, CMFCVisualManager::AFX_BUTTON_STATE state) override;
    void OnDrawSeparator(CDC* pDC, CBasePane* pBar, CRect rect, BOOL bHorz) override;
    void OnDrawPaneBorder(CDC* pDC, CBasePane* pBar, CRect& rect) override;

    void GetTabFrameColors(const CMFCBaseTabCtrl* pTabWnd, COLORREF& clrDark, COLORREF& clrBlack, COLORREF& clrHighlight,
                           COLORREF& clrFace, COLORREF& clrDarkShadow, COLORREF& clrLight, CBrush*& pbrFace, CBrush*& pbrBlack) override;
    void OnEraseTabsArea(CDC* pDC, CRect rect, const CMFCBaseTabCtrl* pTabWnd) override;
    void OnDrawTab(CDC* pDC, CRect rectTab, int iTab, BOOL bIsActive, const CMFCBaseTabCtrl* pTabWnd) override;
    void OnDrawTabCloseButton(CDC* pDC, CRect rect, const CMFCBaseTabCtrl* pTabWnd, BOOL bIsHighlighted, BOOL bIsPressed, BOOL bIsDisabled) override;

    COLORREF OnDrawPaneCaption(CDC* pDC, CDockablePane* pBar, BOOL bActive, CRect rectCaption, CRect rectButtons) override;
    COLORREF OnFillMiniFrameCaption(CDC* pDC, CRect rectCaption, CPaneFrameWnd* pFrameWnd, BOOL bActive) override;
    void OnDrawCaptionButton(CDC* pDC, CMFCCaptionButton* pButton, BOOL bActive, BOOL bHorz, BOOL bMaximized, BOOL bDisabled, int nImageID = -1) override;
    void OnDrawMiniFrameBorder(CDC* pDC, CPaneFrameWnd* pFrameWnd, CRect rectBorder, CRect rectBorderSize) override;
    void OnDrawFloatingToolbarBorder(CDC* pDC, CMFCBaseToolBar* pToolBar, CRect rectBorder, CRect rectBorderSize) override;

    // The ground for the native toolbars that panes create themselves: the chrome of the active style, or
    // the system button face when this style is not the active one or hands back to the system colours.
    static COLORREF NativeToolBarColor();
    // Gives the title bar of the frame the white of the chrome, when the active style draws one.
    static void MatchCaptionColor(const CWnd* pFrame);
    // Gives a menu bar the white of the chrome, when the active style draws one. Windows draws the bar of a
    // menu with the system menu colour, a grey, unless the menu carries a background brush of its own.
    static void MatchMenuBarColor(HMENU menu);
    // Draws the 1-pixel border Windows 11 puts around the frame in the given colour.
    static void ColorWindowBorder(const CWnd* pFrame, COLORREF color);
    // True when the active style draws the white chrome: the editor margins, the grid headers and the
    // borders of the views then take its rules (RuleColor) instead of the grey of the system.
    static bool DrawsWhiteChrome();
    // The colour of the thin rules of the chrome: the SeparatorColor setting on the white chrome, a
    // neutral grey on the grey one.
    static COLORREF RuleColor();

private:
    static bool UsesSystemColors();
    static bool DrawsTabsOf(const CMFCBaseTabCtrl* pTabWnd);
    static bool IsPopupMenuItem(const CMFCToolBarButton* pButton);

    void CreateBrushes();
    COLORREF ChromeColor() const;
    COLORREF CaptionColor(BOOL bActive) const;
    void DrawFloatingFrameBorder(CDC* pDC, const CRect& rectBorder, const CWnd* pFrame);

    // Read once: the setting takes effect at the next start, as the icon style does.
    const bool m_whiteChrome;
    const COLORREF m_rule;
    CBrush m_brChrome;
    CBrush m_brBorder;
};
