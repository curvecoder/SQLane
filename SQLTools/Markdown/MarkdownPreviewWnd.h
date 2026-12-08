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

// The Markdown preview, added on 2026-12-08 (roadmap item 12): a tab among the editor tabs for each document
// previewed, which shows it rendered by WebView2, the Edge engine that Windows provides.

#pragma once

#include <string>
#include <vector>
#include <wrl/client.h>
#include "Markdown/MarkdownPage.h"

class COEDocument;
struct ICoreWebView2;
struct ICoreWebView2Controller;
struct ICoreWebView2Environment;

// Renders the text of the document and shows it in its preview tab, opened beside the editor tabs if needed.
void ShowMarkdownPreview (COEDocument& document);
// Renders the document again if the preview shows it; called once it has been saved.
void RefreshMarkdownPreview (COEDocument& document);
// Called when the document closes: the preview keeps its page but can no longer refresh it.
void ForgetMarkdownPreview (const COEDocument& document);

class MarkdownPreviewWnd : public CWnd
{
public:
    // Out of line, like the destructor: the WebView2 interfaces are only declared here.
    MarkdownPreviewWnd ();
    ~MarkdownPreviewWnd () override;
    MarkdownPreviewWnd (const MarkdownPreviewWnd&) = delete;
    MarkdownPreviewWnd& operator= (const MarkdownPreviewWnd&) = delete;

    // The window fills the preview tab given as parent.
    BOOL Create (CWnd* frame, UINT id);

    // The preview of the document, or of its file when the document was closed and opened again; none if none.
    static MarkdownPreviewWnd* Find (const COEDocument& document);
    static std::vector<MarkdownPreviewWnd*>& All ();

    void Display (COEDocument& document);
    COEDocument* GetDocument () const { return m_document; }
    void Forget () { m_document = nullptr; UpdateHeader(); }

protected:
    static MarkdownPreviewWnd* FromWindow (HWND hwnd);

    void StartWebView ();
    HRESULT OnEnvironmentCreated (HRESULT result, ICoreWebView2Environment* environment);
    HRESULT OnControllerCreated (HRESULT result, ICoreWebView2Controller* controller);
    void ConfigureWebView ();
    void NavigateToPage ();
    void ReloadAtSameScroll ();
    void RestoreScroll ();
    void TryRestoreScroll ();
    void WatchRerun ();
    void EndRerunWatch ();
    bool HasDiagrams () const;
    void DrawDiagrams ();
    void ShowFailure (const std::wstring& reason);
    void UpdateHeader ();
    int HeaderHeight () const;
    void Layout ();

    DECLARE_MESSAGE_MAP()
    afx_msg int OnCreate (LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnSize (UINT nType, int cx, int cy);
    afx_msg void OnSetFocus (CWnd* pOldWnd);
    afx_msg void OnPaint ();
    afx_msg BOOL OnEraseBkgnd (CDC* pDC);
    afx_msg void OnDestroy ();
    afx_msg void OnTimer (UINT_PTR nIDEvent);
    afx_msg void OnRefresh ();
    afx_msg void OnRerun ();
    afx_msg void OnStop ();

private:
    CButton m_rerun;
    CButton m_stop;
    CButton m_refresh;
    Microsoft::WRL::ComPtr<ICoreWebView2Controller> m_controller;
    Microsoft::WRL::ComPtr<ICoreWebView2> m_webView;
    bool m_webViewStarted = false;
    // The document shown, until it closes; Refresh and saving render it again.
    COEDocument* m_document = nullptr;
    std::wstring m_title;
    // The file of the document shown: the same file loaded again keeps the place of the reader.
    std::wstring m_path;
    std::wstring m_html;
    Markdown::PageTheme m_theme = Markdown::PageTheme::Light;
    // Navigations started by the window itself, let through; any other one is a link, opened outside.
    int m_pendingNavigations = 0;
    // Where the reader was in the page, restored once the same document has been loaded again.
    int m_scrollY = 0;
    // Attempts left to bring the page back to m_scrollY; 0 when no restore is under way.
    int m_restoreAttempts = 0;
    // A report run again from this tab: Stop cancels it while it runs. The run starts once the background
    // thread takes the task, so the watch waits for it a few seconds before giving up.
    bool m_rerunStarted = false;
    int m_rerunWaitTicks = 0;
    // Set when WebView2 cannot run: painted in place of the page.
    std::wstring m_failure;
};

// The tab of a preview: a child of the main window without a document, so that the editor commands pass it by.
// It deletes itself once closed, as MFC frames do.
class MarkdownPreviewChild : public CMDIChildWndEx
{
public:
    static MarkdownPreviewChild* Open (const std::wstring& title);

    MarkdownPreviewWnd& Preview () { return m_preview; }
    void SetTabTitle (const std::wstring& title);

protected:
    DECLARE_MESSAGE_MAP()
    afx_msg int OnCreate (LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnSetFocus (CWnd* pOldWnd);

private:
    MarkdownPreviewWnd m_preview;
};
