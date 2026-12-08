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

#include "stdafx.h"
#include "Markdown/MarkdownPreviewFrame.h"

#include <filesystem>
#include <wrl.h>
#include "OpenEditor/OEDocument.h"
#include "Platform/ConfigFilesLocator.h"
#include "resource.h"
#include "Text/MyUtf.h"

using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

namespace
{
    const wchar_t* const cszSection = L"MarkdownPreview";
    const wchar_t* const cszPlacement = L"WindowPlacement";

    // NavigateToString takes up to 2 MB; a page past that limit is replaced by a notice.
    const std::size_t maxPageLength = 1000000;

    using CreateEnvironmentFunction = HRESULT (STDAPICALLTYPE*)(
        PCWSTR, PCWSTR, ICoreWebView2EnvironmentOptions*, ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*);

    std::filesystem::path ExeFolder ()
    {
        std::wstring path(MAX_PATH, L'\0');
        for (;;)
        {
            const DWORD length = ::GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
            if (length < path.size())
            {
                path.resize(length);
                return std::filesystem::path(path).parent_path();
            }
            path.resize(path.size() * 2);
        }
    }

    // The loader ships beside SQLane.exe and is only looked for there. It stays loaded for the rest of the run:
    // the environments it created keep calling into it.
    CreateEnvironmentFunction LoadCreateEnvironment ()
    {
        static HMODULE loader = ::LoadLibraryExW((ExeFolder() / L"WebView2Loader.dll").c_str(), nullptr,
                                                 LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!loader)
            return nullptr;
        return reinterpret_cast<CreateEnvironmentFunction>(
            ::GetProcAddress(loader, "CreateCoreWebView2EnvironmentWithOptions"));
    }

    bool HasScheme (const wchar_t* uri, const wchar_t* scheme)
    {
        return _wcsnicmp(uri, scheme, wcslen(scheme)) == 0;
    }

    // A link of the page goes to the default browser or mail client; any other scheme is dropped.
    void OpenOutside (const wchar_t* uri)
    {
        if (uri && (HasScheme(uri, L"https:") || HasScheme(uri, L"http:") || HasScheme(uri, L"mailto:")))
            ::ShellExecuteW(nullptr, L"open", uri, nullptr, nullptr, SW_SHOWNORMAL);
    }

    // Mermaid, embedded in the executable, then the call that draws each diagram block of the page. The blocks
    // are moved out of their <pre> first: Mermaid draws the elements it is given in their place. "strict" keeps
    // the labels as text and the diagrams without links.
    const std::wstring& DiagramScript ()
    {
        static const std::wstring script = []() -> std::wstring
        {
            const HINSTANCE module = AfxFindResourceHandle(MAKEINTRESOURCE(IDR_MERMAID_JS), RT_RCDATA);
            const HRSRC resource = ::FindResourceW(module, MAKEINTRESOURCE(IDR_MERMAID_JS), RT_RCDATA);
            const HGLOBAL loaded = resource ? ::LoadResource(module, resource) : nullptr;
            const char* data = loaded ? static_cast<const char*>(::LockResource(loaded)) : nullptr;
            if (!data)
                return std::wstring();
            return Text::wstr(std::string(data, ::SizeofResource(module, resource))) + LR"(
;(function () {
    var blocks = document.querySelectorAll('pre > code.language-mermaid');
    if (!blocks.length || !window.mermaid) return;
    var nodes = [];
    blocks.forEach(function (code) {
        var diagram = document.createElement('div');
        diagram.className = 'mermaid';
        diagram.textContent = code.textContent;
        code.parentNode.replaceWith(diagram);
        nodes.push(diagram);
    });
    var dark = getComputedStyle(document.documentElement).colorScheme === 'dark';
    mermaid.initialize({ startOnLoad: false, securityLevel: 'strict', theme: dark ? 'dark' : 'default',
                         maxTextSize: 1000000, maxEdges: 5000, er: { useMaxWidth: false } });
    // Mermaid draws a generic error picture; its message, which names the line at fault, is shown below.
    mermaid.run({ nodes: nodes }).catch(function (error) {
        var message = document.createElement('pre');
        message.textContent = String(error && error.message || error);
        document.body.appendChild(message);
    });
})();
)";
        }();
        return script;
    }

    std::wstring HexResult (HRESULT result)
    {
        wchar_t text[16];
        swprintf_s(text, L"0x%08X", static_cast<unsigned>(result));
        return text;
    }

    void RestorePlacement (CWnd& window)
    {
        BYTE* data = nullptr;
        UINT size = 0;
        if (!AfxGetApp()->GetProfileBinary(cszSection, cszPlacement, &data, &size))
            return;
        WINDOWPLACEMENT placement {};
        const bool valid = size == sizeof(placement);
        if (valid)
            memcpy(&placement, data, sizeof(placement));
        delete[] data;
        // A placement left on a monitor since unplugged would open the window out of sight.
        if (valid && ::MonitorFromRect(&placement.rcNormalPosition, MONITOR_DEFAULTTONULL))
            window.SetWindowPlacement(&placement);
    }

    CRect DefaultRect ()
    {
        MONITORINFO monitor {};
        monitor.cbSize = sizeof(monitor);
        ::GetMonitorInfoW(::MonitorFromWindow(*AfxGetMainWnd(), MONITOR_DEFAULTTONEAREST), &monitor);
        const CRect work(monitor.rcWork);
        return CRect(work.left + work.Width() / 2, work.top + 50, work.right - 50, work.bottom - 50);
    }
}

void ShowMarkdownPreview (COEDocument& document)
{
    const std::string title = Text::str(std::wstring(document.GetTitle()));
    const Markdown::PageTheme theme = Markdown::ThemeForBackground(
        document.GetSettings().GetVisualAttributesSet().FindByName("Text").m_Background);

    std::string page = Markdown::RenderMarkdownPage(title, theme, Text::str(document.GetStorage().GetTextW()));
    if (page.size() > maxPageLength)
        page = Markdown::RenderMarkdownPage(
            title, theme, "The document is too large for the preview: it is shown as text in the editor.\n");

    MarkdownPreviewFrame::ShowPage(std::wstring(document.GetTitle()), Text::wstr(page), theme);
}

MarkdownPreviewFrame* MarkdownPreviewFrame::s_theOne = nullptr;

BEGIN_MESSAGE_MAP(MarkdownPreviewFrame, CFrameWnd)
    ON_WM_SIZE()
    ON_WM_SETFOCUS()
    ON_WM_PAINT()
    ON_WM_DESTROY()
END_MESSAGE_MAP()

MarkdownPreviewFrame::~MarkdownPreviewFrame ()
{
    if (s_theOne == this)
        s_theOne = nullptr;
}

void MarkdownPreviewFrame::ShowPage (const std::wstring& title, const std::wstring& html, Markdown::PageTheme theme)
{
    const bool created = !s_theOne;
    if (created)
        s_theOne = Create();

    s_theOne->m_html = html;
    s_theOne->m_theme = theme;
    s_theOne->SetWindowText((L"Markdown Preview - " + title).c_str());

    if (created)
        s_theOne->StartWebView();
    else
        s_theOne->NavigateToPage();

    if (s_theOne->IsIconic())
        s_theOne->ShowWindow(SW_RESTORE);
    s_theOne->ShowWindow(SW_SHOW);
}

MarkdownPreviewFrame* MarkdownPreviewFrame::Create ()
{
    auto* frame = new MarkdownPreviewFrame;
    const DWORD style = WS_POPUPWINDOW | WS_CAPTION | WS_THICKFRAME | WS_MAXIMIZEBOX | WS_MINIMIZEBOX;
    LPCTSTR className = AfxRegisterWndClass(CS_VREDRAW | CS_HREDRAW, ::LoadCursor(nullptr, IDC_ARROW),
                                            nullptr, AfxGetApp()->LoadIcon(IDR_MAINFRAME));
    // Not deleted on failure: a window created then destroyed by CreateEx has already deleted it in PostNcDestroy.
    if (!frame->CreateEx(0, className, L"Markdown Preview", style, DefaultRect(), AfxGetMainWnd(), 0))
    {
        AfxMessageBox(L"The Markdown preview window could not be created.", MB_OK | MB_ICONERROR);
        AfxThrowUserException();
    }
    RestorePlacement(*frame);
    return frame;
}

// The callbacks of WebView2 arrive later, on this thread: the window may have been closed meanwhile.
MarkdownPreviewFrame* MarkdownPreviewFrame::FromWindow (HWND hwnd)
{
    return dynamic_cast<MarkdownPreviewFrame*>(CWnd::FromHandlePermanent(hwnd));
}

void MarkdownPreviewFrame::StartWebView ()
{
    const CreateEnvironmentFunction createEnvironment = LoadCreateEnvironment();
    if (!createEnvironment)
    {
        ShowFailure(L"WebView2Loader.dll is missing beside SQLane.exe.");
        return;
    }
    // The engine keeps its profile under the settings folder, which a portable copy can write to, unlike the
    // folder of the executable.
    const std::filesystem::path userData = std::filesystem::path(Platform::ConfigFilesLocator::GetBaseFolder()) / L"WebView2";
    const HWND hwnd = m_hWnd;
    const HRESULT result = createEnvironment(nullptr, userData.c_str(), nullptr,
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [hwnd](HRESULT completion, ICoreWebView2Environment* environment) -> HRESULT
            {
                MarkdownPreviewFrame* frame = FromWindow(hwnd);
                return frame ? frame->OnEnvironmentCreated(completion, environment) : S_OK;
            }).Get());
    if (FAILED(result))
        ShowFailure(L"The Microsoft Edge WebView2 Runtime could not be started (" + HexResult(result) + L").");
}

HRESULT MarkdownPreviewFrame::OnEnvironmentCreated (HRESULT result, ICoreWebView2Environment* environment)
{
    if (FAILED(result) || !environment)
    {
        ShowFailure(L"The Microsoft Edge WebView2 Runtime is not installed (" + HexResult(result) + L").");
        return S_OK;
    }
    const HWND hwnd = m_hWnd;
    return environment->CreateCoreWebView2Controller(m_hWnd,
        Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
            [hwnd](HRESULT completion, ICoreWebView2Controller* controller) -> HRESULT
            {
                MarkdownPreviewFrame* frame = FromWindow(hwnd);
                return frame ? frame->OnControllerCreated(completion, controller) : S_OK;
            }).Get());
}

HRESULT MarkdownPreviewFrame::OnControllerCreated (HRESULT result, ICoreWebView2Controller* controller)
{
    if (FAILED(result) || !controller)
    {
        ShowFailure(L"The WebView2 view could not be created (" + HexResult(result) + L").");
        return S_OK;
    }
    m_controller = controller;
    m_controller->get_CoreWebView2(&m_webView);
    ConfigureWebView();
    FitWebView();
    NavigateToPage();
    return S_OK;
}

void MarkdownPreviewFrame::ConfigureWebView ()
{
    // Nothing of the page runs: the Markdown is turned into HTML without scripts, and these settings hold even
    // if some markup got through. NavigateToPage turns JavaScript on for a page holding a diagram, whose policy
    // still keeps it to the script SQLane runs there.
    ComPtr<ICoreWebView2Settings> settings;
    if (SUCCEEDED(m_webView->get_Settings(&settings)))
    {
        settings->put_IsScriptEnabled(FALSE);
        settings->put_IsWebMessageEnabled(FALSE);
        settings->put_AreHostObjectsAllowed(FALSE);
        settings->put_AreDevToolsEnabled(FALSE);
        settings->put_IsStatusBarEnabled(FALSE);
    }

    const HWND hwnd = m_hWnd;
    EventRegistrationToken token {};
    m_webView->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
        [hwnd](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT
        {
            MarkdownPreviewFrame* frame = FromWindow(hwnd);
            if (frame && frame->m_pendingNavigations > 0)
            {
                --frame->m_pendingNavigations;
                return S_OK;
            }
            LPWSTR uri = nullptr;
            if (SUCCEEDED(args->get_Uri(&uri)))
                OpenOutside(uri);
            ::CoTaskMemFree(uri);
            return args->put_Cancel(TRUE);
        }).Get(), &token);

    m_webView->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>(
        [hwnd](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* args) -> HRESULT
        {
            BOOL success = FALSE;
            MarkdownPreviewFrame* frame = FromWindow(hwnd);
            if (frame && SUCCEEDED(args->get_IsSuccess(&success)) && success)
                frame->DrawDiagrams();
            return S_OK;
        }).Get(), &token);

    m_webView->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>(
        [](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT
        {
            LPWSTR uri = nullptr;
            if (SUCCEEDED(args->get_Uri(&uri)))
                OpenOutside(uri);
            ::CoTaskMemFree(uri);
            return args->put_Handled(TRUE);
        }).Get(), &token);
}

void MarkdownPreviewFrame::NavigateToPage ()
{
    if (!m_webView)
        return;

    // Painted before the page arrives: without it a dark page flashes white first.
    ComPtr<ICoreWebView2Controller2> controller2;
    if (SUCCEEDED(m_controller.As(&controller2)))
    {
        const COREWEBVIEW2_COLOR dark { 255, 0x1E, 0x1E, 0x1E };
        const COREWEBVIEW2_COLOR light { 255, 0xFF, 0xFF, 0xFF };
        controller2->put_DefaultBackgroundColor(m_theme == Markdown::PageTheme::Dark ? dark : light);
    }
    // Mermaid draws asynchronously, which needs JavaScript in the page: it is turned on for a page holding a
    // diagram only. The policy of the page still lets no script of its own run, and its text has no markup.
    ComPtr<ICoreWebView2Settings> settings;
    if (SUCCEEDED(m_webView->get_Settings(&settings)))
        settings->put_IsScriptEnabled(HasDiagrams() ? TRUE : FALSE);

    ++m_pendingNavigations;
    if (FAILED(m_webView->NavigateToString(m_html.c_str())))
        --m_pendingNavigations;
}

bool MarkdownPreviewFrame::HasDiagrams () const
{
    return m_html.find(L"language-mermaid") != std::wstring::npos && !DiagramScript().empty();
}

// Run only on a page that holds a diagram, so that the others do not pay for loading Mermaid.
void MarkdownPreviewFrame::DrawDiagrams ()
{
    if (!m_webView || !HasDiagrams())
        return;
    m_webView->ExecuteScript(DiagramScript().c_str(), nullptr);
}

void MarkdownPreviewFrame::ShowFailure (const std::wstring& reason)
{
    m_failure = reason + L"\n\nThe Markdown preview needs the Microsoft Edge WebView2 Runtime, part of Windows 11 "
                         L"and of up-to-date Windows 10. The document stays open as text in the editor.";
    Invalidate();
}

void MarkdownPreviewFrame::FitWebView ()
{
    if (!m_controller)
        return;
    CRect client;
    GetClientRect(client);
    m_controller->put_Bounds(client);
}

void MarkdownPreviewFrame::OnSize (UINT nType, int cx, int cy)
{
    CFrameWnd::OnSize(nType, cx, cy);
    FitWebView();
}

void MarkdownPreviewFrame::OnSetFocus (CWnd* pOldWnd)
{
    CFrameWnd::OnSetFocus(pOldWnd);
    if (m_controller)
        m_controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
}

void MarkdownPreviewFrame::OnPaint ()
{
    CPaintDC dc(this);
    CRect client;
    GetClientRect(client);
    dc.FillSolidRect(client, ::GetSysColor(COLOR_WINDOW));
    if (m_failure.empty())
        return;
    client.DeflateRect(16, 16);
    dc.SetBkMode(TRANSPARENT);
    dc.SetTextColor(::GetSysColor(COLOR_WINDOWTEXT));
    CFont* oldFont = dc.SelectObject(CFont::FromHandle(static_cast<HFONT>(::GetStockObject(DEFAULT_GUI_FONT))));
    dc.DrawText(m_failure.c_str(), static_cast<int>(m_failure.size()), client, DT_WORDBREAK | DT_NOPREFIX);
    dc.SelectObject(oldFont);
}

// Saved here rather than on WM_CLOSE: the window is also destroyed, without being closed, when SQLane exits.
void MarkdownPreviewFrame::OnDestroy ()
{
    WINDOWPLACEMENT placement {};
    placement.length = sizeof(placement);
    if (GetWindowPlacement(&placement))
        AfxGetApp()->WriteProfileBinary(cszSection, cszPlacement, reinterpret_cast<LPBYTE>(&placement),
                                        sizeof(placement));
    if (m_controller)
        m_controller->Close();
    m_webView.Reset();
    m_controller.Reset();
    CFrameWnd::OnDestroy();
}
