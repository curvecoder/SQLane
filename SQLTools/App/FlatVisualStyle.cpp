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

#include "stdafx.h"
#include "App/FlatVisualStyle.h"
#include "Controls/ScreenScale.h"

IMPLEMENT_DYNCREATE(FlatVisualStyle, CMFCVisualManagerWindows7)

namespace
{
    // Windows 11 light palette. The chrome itself is the system button face (see CreateBrushes), so
    // that dialog bars and child toolbars, which paint their own background with it, blend in.
    constexpr COLORREF kAccent        = RGB(0, 103, 192);
    constexpr COLORREF kAccentHover   = RGB(25, 125, 210);
    constexpr COLORREF kAccentPressed = RGB(0, 84, 158);
    constexpr COLORREF kChecked       = RGB(204, 228, 247);
    constexpr COLORREF kHover         = RGB(224, 224, 224);
    constexpr COLORREF kPressed       = RGB(208, 208, 208);
    constexpr COLORREF kBorder        = RGB(212, 212, 212);
    constexpr COLORREF kText          = RGB(26, 26, 26);
    constexpr COLORREF kInactiveText  = RGB(96, 96, 96);
    constexpr COLORREF kCaptionText   = RGB(255, 255, 255);
    constexpr int kAccentThickness = 2;
}

FlatVisualStyle::FlatVisualStyle()
{
    // The base constructor refreshes the system colours before this class exists, so its own
    // OnUpdateSystemColors cannot have run yet.
    CreateBrushes();
}

bool FlatVisualStyle::UsesSystemColors()
{
    return GetGlobalData()->IsHighContrastMode() || GetGlobalData()->m_nBitsPerPixel <= 8;
}

// Flat, rounded and dialog tab controls (sheet tabs, property pages) have their own geometry and keep
// the inherited rendering; only the document and docking pane tabs are redrawn.
bool FlatVisualStyle::DrawsTabsOf(const CMFCBaseTabCtrl* pTabWnd)
{
    return !UsesSystemColors()
        && !pTabWnd->IsFlatTab()
        && !pTabWnd->IsLeftRightRounded()
        && !pTabWnd->IsDialogControl();
}

// Popup menu items are toolbar buttons too, but the inherited menu rendering draws their image column
// and highlight to match each other: filling them here would break that pairing.
bool FlatVisualStyle::IsPopupMenuItem(const CMFCToolBarButton* pButton)
{
    return DYNAMIC_DOWNCAST(CMFCPopupMenuBar, pButton->GetParentWnd()) != nullptr;
}

void FlatVisualStyle::CreateBrushes()
{
    m_brChrome.DeleteObject();
    m_brBorder.DeleteObject();
    m_brChrome.CreateSolidBrush(GetGlobalData()->clrBarFace);
    m_brBorder.CreateSolidBrush(kBorder);
}

COLORREF FlatVisualStyle::CaptionColor(BOOL bActive) const
{
    return bActive ? kAccent : GetGlobalData()->clrBarFace;
}

// The Windows renderer paints a floating frame with the theme's small caption, the light blue frame of
// Windows 7, around a flat caption and flat content.
void FlatVisualStyle::DrawFloatingFrameBorder(CDC* pDC, const CRect& rectBorder)
{
    pDC->FillRect(rectBorder, &m_brChrome);
    pDC->FrameRect(rectBorder, &m_brBorder);
}

void FlatVisualStyle::OnUpdateSystemColors()
{
    CMFCVisualManagerWindows7::OnUpdateSystemColors();
    CreateBrushes();
}

void FlatVisualStyle::OnFillBarBackground(CDC* pDC, CBasePane* pBar, CRect rectClient, CRect rectClip, BOOL bNCArea)
{
    const bool isToolBar = pBar->IsKindOf(RUNTIME_CLASS(CMFCToolBar)) && !pBar->IsKindOf(RUNTIME_CLASS(CMFCPopupMenuBar));
    const bool isDockSite = pBar->IsKindOf(RUNTIME_CLASS(CDockSite)) != FALSE;

    if (UsesSystemColors() || (!isToolBar && !isDockSite))
    {
        CMFCVisualManagerWindows7::OnFillBarBackground(pDC, pBar, rectClient, rectClip, bNCArea);
        return;
    }

    pDC->FillRect(rectClip.IsRectEmpty() ? rectClient : rectClip, &m_brChrome);
}

void FlatVisualStyle::OnFillButtonInterior(CDC* pDC, CMFCToolBarButton* pButton, CRect rect, CMFCVisualManager::AFX_BUTTON_STATE state)
{
    if (UsesSystemColors() || IsPopupMenuItem(pButton))
    {
        CMFCVisualManagerWindows7::OnFillButtonInterior(pDC, pButton, rect, state);
        return;
    }

    const bool isChecked = (pButton->m_nStyle & TBBS_CHECKED) != 0;

    if (state == ButtonsIsPressed)
        pDC->FillSolidRect(rect, kPressed);
    else if (state == ButtonsIsHighlighted)
        pDC->FillSolidRect(rect, isChecked ? kChecked : kHover);
    else if (isChecked)
        pDC->FillSolidRect(rect, kChecked);
}

void FlatVisualStyle::OnDrawButtonBorder(CDC* pDC, CMFCToolBarButton* pButton, CRect rect, CMFCVisualManager::AFX_BUTTON_STATE state)
{
    if (UsesSystemColors() || IsPopupMenuItem(pButton))
    {
        CMFCVisualManagerWindows7::OnDrawButtonBorder(pDC, pButton, rect, state);
        return;
    }

    // Only a checked button keeps an outline: on a flat bar its fill alone is too faint to tell a
    // toggled option from a hovered one.
    if ((pButton->m_nStyle & TBBS_CHECKED) != 0)
        pDC->Draw3dRect(rect, kAccent, kAccent);
}

void FlatVisualStyle::GetTabFrameColors(const CMFCBaseTabCtrl* pTabWnd, COLORREF& clrDark, COLORREF& clrBlack, COLORREF& clrHighlight,
                                        COLORREF& clrFace, COLORREF& clrDarkShadow, COLORREF& clrLight, CBrush*& pbrFace, CBrush*& pbrBlack)
{
    CMFCVisualManagerWindows7::GetTabFrameColors(pTabWnd, clrDark, clrBlack, clrHighlight, clrFace, clrDarkShadow, clrLight, pbrFace, pbrBlack);

    if (!DrawsTabsOf(pTabWnd))
        return;

    // The tab control draws its frame as 3D edges from these colours; giving every edge the same
    // colour turns them into a single flat line.
    clrDark = clrBlack = clrHighlight = clrDarkShadow = clrLight = kBorder;
    clrFace = GetGlobalData()->clrBarFace;
    pbrFace = &m_brChrome;
    pbrBlack = &m_brBorder;
}

void FlatVisualStyle::OnEraseTabsArea(CDC* pDC, CRect rect, const CMFCBaseTabCtrl* pTabWnd)
{
    if (!DrawsTabsOf(pTabWnd))
    {
        CMFCVisualManagerWindows7::OnEraseTabsArea(pDC, rect, pTabWnd);
        return;
    }

    pDC->FillRect(rect, &m_brChrome);
}

void FlatVisualStyle::OnDrawTab(CDC* pDC, CRect rectTab, int iTab, BOOL bIsActive, const CMFCBaseTabCtrl* pTabWnd)
{
    if (!DrawsTabsOf(pTabWnd))
    {
        CMFCVisualManagerWindows7::OnDrawTab(pDC, rectTab, iTab, bIsActive, pTabWnd);
        return;
    }

    // OneNote and VS2005 tabs are laid out so that each one slides under its left neighbour's slanted
    // edge: CMFCTabCtrl::AdjustTabs advances by (width + 1 - overlap), with an overlap of
    // (strip height - image margin - 1) and tabs 2 pixels shorter than the strip. Drawn as rectangles,
    // each tab gives that overlap up, so the tabs tile edge to edge instead of painting over each
    // other's labels.
    if ((pTabWnd->IsOneNoteStyle() || pTabWnd->IsVS2005Style()) && !pTabWnd->IsFirstTab(iTab))
    {
        const int stripHeight = rectTab.Height() + 2;
        const int overlap = stripHeight - CMFCBaseTabCtrl::AFX_TAB_IMAGE_MARGIN - 1;
        rectTab.left += overlap - 1;
    }

    const COLORREF clrTab = pTabWnd->GetTabBkColor(iTab);

    if (bIsActive)
    {
        pDC->FillSolidRect(rectTab, clrTab != (COLORREF)-1 ? clrTab : GetGlobalData()->clrWindow);

        const int accentThickness = ScaleToScreen(kAccentThickness);
        CRect rectAccent = rectTab;
        if (pTabWnd->GetLocation() == CMFCBaseTabCtrl::LOCATION_BOTTOM)
            rectAccent.top = rectAccent.bottom - accentThickness;
        else
            rectAccent.bottom = rectAccent.top + accentThickness;
        pDC->FillSolidRect(rectAccent, kAccent);
    }
    else if (iTab == pTabWnd->GetHighlightedTab())
    {
        pDC->FillSolidRect(rectTab, kHover);
    }
    else if (clrTab != (COLORREF)-1)
    {
        pDC->FillSolidRect(rectTab, clrTab);
    }

    OnDrawTabContent(pDC, rectTab, iTab, bIsActive, pTabWnd, bIsActive ? kText : kInactiveText);
}

void FlatVisualStyle::OnDrawTabCloseButton(CDC* pDC, CRect rect, const CMFCBaseTabCtrl* pTabWnd, BOOL bIsHighlighted, BOOL bIsPressed, BOOL bIsDisabled)
{
    if (!DrawsTabsOf(pTabWnd))
    {
        CMFCVisualManagerWindows7::OnDrawTabCloseButton(pDC, rect, pTabWnd, bIsHighlighted, bIsPressed, bIsDisabled);
        return;
    }

    if (bIsHighlighted && !bIsDisabled)
        pDC->FillSolidRect(rect, bIsPressed ? kPressed : kHover);

    CMenuImages::Draw(pDC, CMenuImages::IdClose, rect, bIsDisabled ? CMenuImages::ImageGray : CMenuImages::ImageDkGray);
}

COLORREF FlatVisualStyle::OnDrawPaneCaption(CDC* pDC, CDockablePane* pBar, BOOL bActive, CRect rectCaption, CRect rectButtons)
{
    if (UsesSystemColors())
        return CMFCVisualManagerWindows7::OnDrawPaneCaption(pDC, pBar, bActive, rectCaption, rectButtons);

    pDC->FillSolidRect(rectCaption, CaptionColor(bActive));
    return bActive ? kCaptionText : kText;
}

// A floating pane draws the same caption buttons as a docked one: its caption must use the same
// colours, or the white glyphs of an active caption would be lost on the themed background.
COLORREF FlatVisualStyle::OnFillMiniFrameCaption(CDC* pDC, CRect rectCaption, CPaneFrameWnd* pFrameWnd, BOOL bActive)
{
    if (UsesSystemColors())
        return CMFCVisualManagerWindows7::OnFillMiniFrameCaption(pDC, rectCaption, pFrameWnd, bActive);

    pDC->FillSolidRect(rectCaption, CaptionColor(bActive));
    return bActive ? kCaptionText : kText;
}

void FlatVisualStyle::OnDrawCaptionButton(CDC* pDC, CMFCCaptionButton* pButton, BOOL bActive, BOOL bHorz, BOOL bMaximized, BOOL bDisabled, int nImageID)
{
    if (UsesSystemColors())
    {
        CMFCVisualManagerWindows7::OnDrawCaptionButton(pDC, pButton, bActive, bHorz, bMaximized, bDisabled, nImageID);
        return;
    }

    const CRect rect = pButton->GetRect();
    const bool isPressed = pButton->m_bPushed && (pButton->m_bFocused || pButton->m_bDroppedDown);
    const bool isHot = pButton->m_bFocused || pButton->m_bDroppedDown;

    if (!bDisabled && isPressed)
        pDC->FillSolidRect(rect, bActive ? kAccentPressed : kPressed);
    else if (!bDisabled && isHot)
        pDC->FillSolidRect(rect, bActive ? kAccentHover : kHover);

    const CMenuImages::IMAGES_IDS id = nImageID != -1
        ? static_cast<CMenuImages::IMAGES_IDS>(nImageID)
        : pButton->GetIconID(bHorz, bMaximized);

    if (id == static_cast<CMenuImages::IMAGES_IDS>(-1))
        return;

    const CMenuImages::IMAGE_STATE state = bDisabled ? CMenuImages::ImageGray
                                         : bActive   ? CMenuImages::ImageWhite
                                                     : CMenuImages::ImageDkGray;
    CMenuImages::Draw(pDC, id, rect, state);
}

void FlatVisualStyle::OnDrawMiniFrameBorder(CDC* pDC, CPaneFrameWnd* pFrameWnd, CRect rectBorder, CRect rectBorderSize)
{
    if (UsesSystemColors())
    {
        CMFCVisualManagerWindows7::OnDrawMiniFrameBorder(pDC, pFrameWnd, rectBorder, rectBorderSize);
        return;
    }

    DrawFloatingFrameBorder(pDC, rectBorder);
}

void FlatVisualStyle::OnDrawFloatingToolbarBorder(CDC* pDC, CMFCBaseToolBar* pToolBar, CRect rectBorder, CRect rectBorderSize)
{
    if (UsesSystemColors())
    {
        CMFCVisualManagerWindows7::OnDrawFloatingToolbarBorder(pDC, pToolBar, rectBorder, rectBorderSize);
        return;
    }

    DrawFloatingFrameBorder(pDC, rectBorder);
}
