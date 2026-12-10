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
#include "App/RoundedOutline.h"
#include "OpenEditor/OEDocument.h"

#include <dwmapi.h>
#include <algorithm>
#include <gdiplus.h>

#pragma comment(lib, "dwmapi.lib")

IMPLEMENT_DYNCREATE(FlatVisualStyle, CMFCVisualManagerWindows7)

namespace
{
    // Windows 11 light palette. The chrome is white, or the system button face when the WhiteChrome setting
    // is off (see ChromeColor), so that dialog bars and child toolbars, which paint their own background
    // with the button face, blend in.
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
    constexpr COLORREF kWhite         = RGB(255, 255, 255);
    constexpr int kAccentThickness = 2;
    constexpr int kButtonRadius = 4;
    constexpr int kTabRadius = 6;

    Gdiplus::Color ToGdiplus(COLORREF color)
    {
        return Gdiplus::Color(255, GetRValue(color), GetGValue(color), GetBValue(color));
    }

    void AddOutline(Gdiplus::GraphicsPath& path, const CRect& rect, int radius, RoundedOutline::Corners corners)
    {
        const RoundedOutline::Box box{ rect.left, rect.top, rect.right, rect.bottom };
        for (const RoundedOutline::Corner& corner : RoundedOutline::Outline(box, ScaleToScreen(radius), corners))
        {
            if (corner.diameter > 0)
                path.AddArc(corner.left, corner.top, corner.diameter, corner.diameter, static_cast<Gdiplus::REAL>(corner.startAngle), 90.0f);
            else
                path.AddLine(corner.left, corner.top, corner.left, corner.top);
        }
        path.CloseFigure();
    }

    // GDI draws rounded rectangles without antialiasing, which leaves the small radii of Windows 11 jagged.
    void FillRounded(CDC* pDC, const CRect& rect, COLORREF color, int radius, RoundedOutline::Corners corners = RoundedOutline::Corners::All)
    {
        Gdiplus::Graphics graphics(pDC->GetSafeHdc());
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        // Integer coordinates fall on pixel edges, as for GDI fills, rather than on pixel centres.
        graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        Gdiplus::GraphicsPath path;
        AddOutline(path, rect, radius, corners);
        const Gdiplus::SolidBrush brush(ToGdiplus(color));
        graphics.FillPath(&brush, &path);
    }

    void FrameRounded(CDC* pDC, const CRect& rect, COLORREF color, int radius)
    {
        Gdiplus::Graphics graphics(pDC->GetSafeHdc());
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        // A one pixel pen is centred on its line: on pixel centres, the last row and column inside the rectangle.
        Gdiplus::GraphicsPath path;
        AddOutline(path, CRect(rect.left, rect.top, rect.right - 1, rect.bottom - 1), radius, RoundedOutline::Corners::All);
        const Gdiplus::Pen pen(ToGdiplus(color), 1.0f);
        graphics.DrawPath(&pen, &path);
    }

    // Windows 11 rounds the menus, tooltips and the autocomplete list itself, but not the floating frames of
    // MFC, which are plain popup windows. Before Windows 11 the attribute is unknown and the call fails.
    bool RoundWindowCorners(const CWnd* pWnd)
    {
        if (pWnd == nullptr || pWnd->GetSafeHwnd() == nullptr)
            return false;
        const DWM_WINDOW_CORNER_PREFERENCE preference = DWMWCP_ROUND;
        return SUCCEEDED(DwmSetWindowAttribute(pWnd->GetSafeHwnd(), DWMWA_WINDOW_CORNER_PREFERENCE, &preference, sizeof preference));
    }

    RoundedOutline::Corners TabCorners(const CMFCBaseTabCtrl* pTabWnd)
    {
        return pTabWnd->GetLocation() == CMFCBaseTabCtrl::LOCATION_BOTTOM ? RoundedOutline::Corners::Bottom : RoundedOutline::Corners::Top;
    }
}

FlatVisualStyle::FlatVisualStyle()
    : m_whiteChrome(COEDocument::GetSettingsCatalog().GetGlobalSettings()->GetWhiteChrome())
    , m_rule(m_whiteChrome ? static_cast<COLORREF>(COEDocument::GetSettingsCatalog().GetGlobalSettings()->GetSeparatorColor()) : kBorder)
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
    m_brChrome.CreateSolidBrush(ChromeColor());
    m_brBorder.CreateSolidBrush(m_rule);
}

COLORREF FlatVisualStyle::ChromeColor() const
{
    return m_whiteChrome ? kWhite : GetGlobalData()->clrBarFace;
}

COLORREF FlatVisualStyle::NativeToolBarColor()
{
    const FlatVisualStyle* pStyle = DYNAMIC_DOWNCAST(FlatVisualStyle, CMFCVisualManager::GetInstance());
    return pStyle != nullptr && !UsesSystemColors() ? pStyle->ChromeColor() : ::GetSysColor(COLOR_BTNFACE);
}

// Windows 11 paints the title bar in a grey of its own: on a white chrome it gets the same white, so that the
// frame reads as one surface. Windows 10 does not know the attribute and keeps its own caption, which is the
// intended fallback.
void FlatVisualStyle::MatchCaptionColor(const CWnd* pFrame)
{
    const FlatVisualStyle* pStyle = DYNAMIC_DOWNCAST(FlatVisualStyle, CMFCVisualManager::GetInstance());
    if (pStyle == nullptr || !pStyle->m_whiteChrome || UsesSystemColors() || pFrame->GetSafeHwnd() == nullptr)
        return;
    const COLORREF color = kWhite;
    DwmSetWindowAttribute(pFrame->GetSafeHwnd(), DWMWA_CAPTION_COLOR, &color, sizeof color);
}

// The brush is a stock object: it is never freed, so the menu may keep it for its whole life.
void FlatVisualStyle::MatchMenuBarColor(HMENU menu)
{
    const FlatVisualStyle* pStyle = DYNAMIC_DOWNCAST(FlatVisualStyle, CMFCVisualManager::GetInstance());
    if (pStyle == nullptr || !pStyle->m_whiteChrome || UsesSystemColors() || menu == nullptr)
        return;
    MENUINFO info = {};
    info.cbSize = sizeof info;
    info.fMask = MIM_BACKGROUND;
    info.hbrBack = static_cast<HBRUSH>(::GetStockObject(WHITE_BRUSH));
    ::SetMenuInfo(menu, &info);
}

// Windows 10 does not know the attribute either and keeps its own frame. In high contrast the border keeps the
// colour of the system, as everything else this style draws.
bool FlatVisualStyle::DrawsWhiteChrome()
{
    const FlatVisualStyle* pStyle = DYNAMIC_DOWNCAST(FlatVisualStyle, CMFCVisualManager::GetInstance());
    return pStyle != nullptr && pStyle->m_whiteChrome && !UsesSystemColors();
}

COLORREF FlatVisualStyle::RuleColor()
{
    const FlatVisualStyle* pStyle = DYNAMIC_DOWNCAST(FlatVisualStyle, CMFCVisualManager::GetInstance());
    return pStyle != nullptr ? pStyle->m_rule : kBorder;
}

void FlatVisualStyle::ColorWindowBorder(const CWnd* pFrame, COLORREF color)
{
    if (UsesSystemColors() || pFrame->GetSafeHwnd() == nullptr)
        return;
    DwmSetWindowAttribute(pFrame->GetSafeHwnd(), DWMWA_BORDER_COLOR, &color, sizeof color);
}

COLORREF FlatVisualStyle::CaptionColor(BOOL bActive) const
{
    return bActive ? kAccent : ChromeColor();
}

// The Windows renderer paints a floating frame with the theme's small caption, the light blue frame of
// Windows 7, around a flat caption and flat content.
// A frame that Windows rounds gets its border from the system: a square one drawn here would be cut at
// the corners.
void FlatVisualStyle::DrawFloatingFrameBorder(CDC* pDC, const CRect& rectBorder, const CWnd* pFrame)
{
    pDC->FillRect(rectBorder, &m_brChrome);
    if (!RoundWindowCorners(pFrame))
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
    // The status bar keeps the themed ground of the base renderer on the grey chrome, which it matches.
    const bool isWhiteStatusBar = m_whiteChrome && pBar->IsKindOf(RUNTIME_CLASS(CMFCStatusBar));

    if (UsesSystemColors() || (!isToolBar && !isDockSite && !isWhiteStatusBar))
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
        FillRounded(pDC, rect, kPressed, kButtonRadius);
    else if (state == ButtonsIsHighlighted)
        FillRounded(pDC, rect, isChecked ? kChecked : kHover, kButtonRadius);
    else if (isChecked)
        FillRounded(pDC, rect, kChecked, kButtonRadius);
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
        FrameRounded(pDC, rect, kAccent, kButtonRadius);
}

// One flat rule in the middle of the separator, shorter than the bar by a few pixels at each end, where
// the theme of the base renderer draws an etched groove.
void FlatVisualStyle::OnDrawSeparator(CDC* pDC, CBasePane* pBar, CRect rect, BOOL bHorz)
{
    if (UsesSystemColors() || DYNAMIC_DOWNCAST(CMFCPopupMenuBar, pBar) != nullptr || pBar->IsDialogControl())
    {
        CMFCVisualManagerWindows7::OnDrawSeparator(pDC, pBar, rect, bHorz);
        return;
    }

    const int inset = ScaleToScreen(3);
    if (bHorz)
        pDC->FillSolidRect(rect.CenterPoint().x, rect.top + inset, 1, (std::max)(0, rect.Height() - 2 * inset), m_rule);
    else
        pDC->FillSolidRect(rect.left + inset, rect.CenterPoint().y, (std::max)(0, rect.Width() - 2 * inset), 1, m_rule);
}

// The borders a docked bar asks for (CBRS_BORDER_*) as single rules, where the base renderer draws a
// highlight on two sides and a shadow on the others. The rectangle shrinks by the same pixel per side,
// so the layout of the bar does not move.
// Toolbars docked side by side or in stacked rows would each draw the edge they share, a rule two
// pixels thick: a horizontal toolbar draws only its top and right edges, the bar below or to the right
// giving the other two.
void FlatVisualStyle::OnDrawPaneBorder(CDC* pDC, CBasePane* pBar, CRect& rect)
{
    const DWORD style = pBar->GetPaneStyle();
    if (UsesSystemColors() || pBar->IsFloating() || (style & CBRS_BORDER_ANY) == 0)
    {
        CMFCVisualManagerWindows7::OnDrawPaneBorder(pDC, pBar, rect);
        return;
    }

    const bool rowOfToolbars = DYNAMIC_DOWNCAST(CMFCToolBar, pBar) != nullptr && pBar->IsHorizontal();
    const DWORD drawn = rowOfToolbars ? (style & ~(CBRS_BORDER_LEFT | CBRS_BORDER_BOTTOM)) : style;
    const COLORREF previous = pDC->GetBkColor();
    if (drawn & CBRS_BORDER_LEFT)
        pDC->FillSolidRect(rect.left, rect.top, 1, rect.Height(), m_rule);
    if (drawn & CBRS_BORDER_TOP)
        pDC->FillSolidRect(rect.left, rect.top, rect.Width(), 1, m_rule);
    if (drawn & CBRS_BORDER_RIGHT)
        pDC->FillSolidRect(rect.right - 1, rect.top, 1, rect.Height(), m_rule);
    if (drawn & CBRS_BORDER_BOTTOM)
        pDC->FillSolidRect(rect.left, rect.bottom - 1, rect.Width(), 1, m_rule);
    pDC->SetBkColor(previous);
    // The edges left to the neighbouring bar still belong to this one, and nothing else paints them: the
    // connection bar (WS_EX_COMPOSITED) showed them black.
    const DWORD undrawn = style & ~drawn;
    if (undrawn & CBRS_BORDER_LEFT)
        pDC->FillRect(CRect(rect.left, rect.top, rect.left + 1, rect.bottom), &m_brChrome);
    if (undrawn & CBRS_BORDER_BOTTOM)
        pDC->FillRect(CRect(rect.left, rect.bottom - 1, rect.right, rect.bottom), &m_brChrome);

    if (style & CBRS_BORDER_LEFT)
        ++rect.left;
    if (style & CBRS_BORDER_TOP)
        ++rect.top;
    if (style & CBRS_BORDER_RIGHT)
        --rect.right;
    if (style & CBRS_BORDER_BOTTOM)
        --rect.bottom;
}

void FlatVisualStyle::GetTabFrameColors(const CMFCBaseTabCtrl* pTabWnd, COLORREF& clrDark, COLORREF& clrBlack, COLORREF& clrHighlight,
                                        COLORREF& clrFace, COLORREF& clrDarkShadow, COLORREF& clrLight, CBrush*& pbrFace, CBrush*& pbrBlack)
{
    CMFCVisualManagerWindows7::GetTabFrameColors(pTabWnd, clrDark, clrBlack, clrHighlight, clrFace, clrDarkShadow, clrLight, pbrFace, pbrBlack);

    if (!DrawsTabsOf(pTabWnd))
        return;

    // The tab control draws its frame as 3D edges from these colours; giving every edge the same
    // colour turns them into a single flat line.
    clrDark = clrBlack = clrHighlight = clrDarkShadow = clrLight = m_rule;
    clrFace = ChromeColor();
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
    const RoundedOutline::Corners corners = TabCorners(pTabWnd);

    if (bIsActive)
    {
        FillRounded(pDC, rectTab, clrTab != (COLORREF)-1 ? clrTab : GetGlobalData()->clrWindow, kTabRadius, corners);

        // The accent runs along the square edge, the one the tab shares with its content.
        const int accentThickness = ScaleToScreen(kAccentThickness);
        CRect rectAccent = rectTab;
        if (corners == RoundedOutline::Corners::Bottom)
            rectAccent.bottom = rectAccent.top + accentThickness;
        else
            rectAccent.top = rectAccent.bottom - accentThickness;
        pDC->FillSolidRect(rectAccent, kAccent);
    }
    else if (iTab == pTabWnd->GetHighlightedTab())
    {
        FillRounded(pDC, rectTab, kHover, kTabRadius, corners);
    }
    else if (clrTab != (COLORREF)-1)
    {
        FillRounded(pDC, rectTab, clrTab, kTabRadius, corners);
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
        FillRounded(pDC, rect, bIsPressed ? kPressed : kHover, kButtonRadius);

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

    DrawFloatingFrameBorder(pDC, rectBorder, pFrameWnd);
}

void FlatVisualStyle::OnDrawFloatingToolbarBorder(CDC* pDC, CMFCBaseToolBar* pToolBar, CRect rectBorder, CRect rectBorderSize)
{
    if (UsesSystemColors())
    {
        CMFCVisualManagerWindows7::OnDrawFloatingToolbarBorder(pDC, pToolBar, rectBorder, rectBorderSize);
        return;
    }

    DrawFloatingFrameBorder(pDC, rectBorder, pToolBar->GetParentMiniFrame());
}
