/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2004 Aleksey Kochetov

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

// The Markdown preview window, added on 2026-12-08 (roadmap item 12): one window beside the main one, which
// shows an editor document rendered by WebView2, the Edge engine that Windows provides.

#pragma once

#include <string>
#include <wrl/client.h>
#include "Markdown/MarkdownPage.h"
#include "WebView2/include/WebView2.h"

class COEDocument;

// Renders the text of the document and shows it in the preview window, which is opened when needed.
void ShowMarkdownPreview (COEDocument& document);

class MarkdownPreviewFrame : public CFrameWnd
{
public:
    static void ShowPage (const std::wstring& title, const std::wstring& html, Markdown::PageTheme theme);

protected:
    MarkdownPreviewFrame () = default;
    ~MarkdownPreviewFrame () override;

    static MarkdownPreviewFrame* Create ();
    static MarkdownPreviewFrame* FromWindow (HWND hwnd);

    void StartWebView ();
    HRESULT OnEnvironmentCreated (HRESULT result, ICoreWebView2Environment* environment);
    HRESULT OnControllerCreated (HRESULT result, ICoreWebView2Controller* controller);
    void ConfigureWebView ();
    void NavigateToPage ();
    bool HasDiagrams () const;
    void DrawDiagrams ();
    void ShowFailure (const std::wstring& reason);
    void FitWebView ();

    DECLARE_MESSAGE_MAP()
    afx_msg void OnSize (UINT nType, int cx, int cy);
    afx_msg void OnSetFocus (CWnd* pOldWnd);
    afx_msg void OnPaint ();
    afx_msg void OnDestroy ();

private:
    static MarkdownPreviewFrame* s_theOne;

    Microsoft::WRL::ComPtr<ICoreWebView2Controller> m_controller;
    Microsoft::WRL::ComPtr<ICoreWebView2> m_webView;
    std::wstring m_html;
    Markdown::PageTheme m_theme = Markdown::PageTheme::Light;
    // Navigations started by the window itself, let through; any other one is a link, opened outside.
    int m_pendingNavigations = 0;
    // Set when WebView2 cannot run: painted in place of the page.
    std::wstring m_failure;
};
