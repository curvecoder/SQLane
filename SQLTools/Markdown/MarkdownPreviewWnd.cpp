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
#include "Markdown/MarkdownPreviewWnd.h"
#include "Markdown/PreviewTabPlacement.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <wrl.h>
#include "App/SQLTools.h"
#include "HealthCheck/ReportDocument.h"
#include "OpenEditor/OEDocument.h"
#include "Platform/ConfigFilesLocator.h"
#include "resource.h"
#include "Text/MyUtf.h"
#include "WebView2/include/WebView2.h"

using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

namespace
{
    const UINT IDC_REFRESH = 1;
    const UINT IDC_RERUN = 2;
    const UINT IDC_STOP = 3;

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

    // MFC reorders MDI tabs only by swapping neighbours, as a tab dragged along the bar does: the preview is
    // carried one tab at a time to the place that follows its document.
    void PlaceAfterDocument (CWnd& previewFrame, const COEDocument& document)
    {
        POSITION viewPosition = document.GetFirstViewPosition();
        CView* view = viewPosition ? document.GetNextView(viewPosition) : nullptr;
        CFrameWnd* documentFrame = view ? view->GetParentFrame() : nullptr;
        auto* mainFrame = dynamic_cast<CMDIFrameWndEx*>(AfxGetMainWnd());
        if (!documentFrame || !mainFrame)
            return;

        const CObList& groups = mainFrame->GetMDITabGroups();
        for (POSITION group = groups.GetHeadPosition(); group != nullptr;)
        {
            auto* tabs = DYNAMIC_DOWNCAST(CMFCTabCtrl, groups.GetNext(group));
            if (!tabs)
                continue;
            int previewIndex = -1;
            int documentIndex = -1;
            for (int i = 0; i < tabs->GetTabsNum(); ++i)
            {
                const CWnd* tab = tabs->GetTabWnd(i);
                if (tab == &previewFrame)
                    previewIndex = i;
                else if (tab == documentFrame)
                    documentIndex = i;
            }
            // A preview dragged to another tab group stays where it was put.
            if (previewIndex < 0 || documentIndex < 0)
                continue;
            const std::optional<int> destination = MarkdownPreview::PreviewTabDestination(previewIndex, documentIndex);
            if (!destination)
                return;
            const int step = *destination > previewIndex ? 1 : -1;
            for (int i = previewIndex; i != *destination; i += step)
                tabs->SwapTabs(i, i + step);
            tabs->RecalcLayout();
            tabs->SetActiveTab(*destination);
            return;
        }
    }
}

void ShowMarkdownPreview (COEDocument& document)
{
    MarkdownPreviewWnd* preview = MarkdownPreviewWnd::Find(document);
    const std::wstring title = L"Preview - " + std::wstring(document.GetTitle());
    if (!preview)
    {
        MarkdownPreviewChild* child = MarkdownPreviewChild::Open(title);
        if (!child)
            return;
        preview = &child->Preview();
    }
    preview->Display(document);
    if (auto* child = dynamic_cast<MarkdownPreviewChild*>(preview->GetParent()))
    {
        child->SetTabTitle(title);
        PlaceAfterDocument(*child, document);
        child->MDIActivate();
    }
}

void RefreshMarkdownPreview (COEDocument& document)
{
    MarkdownPreviewWnd* preview = MarkdownPreviewWnd::Find(document);
    if (preview && preview->GetDocument() == &document)
        preview->Display(document);
}

void ForgetMarkdownPreview (const COEDocument& document)
{
    for (MarkdownPreviewWnd* preview : MarkdownPreviewWnd::All())
        if (preview->GetDocument() == &document)
            preview->Forget();
}

BEGIN_MESSAGE_MAP(MarkdownPreviewChild, CMDIChildWndEx)
    ON_WM_CREATE()
    ON_WM_SETFOCUS()
END_MESSAGE_MAP()

MarkdownPreviewChild* MarkdownPreviewChild::Open (const std::wstring& title)
{
    auto* mainFrame = dynamic_cast<CMDIFrameWnd*>(AfxGetMainWnd());
    if (!mainFrame)
        return nullptr;
    auto* child = new MarkdownPreviewChild;
    LPCTSTR className = AfxRegisterWndClass(CS_DBLCLKS, ::LoadCursor(nullptr, IDC_ARROW), nullptr,
                                            AfxGetApp()->LoadIcon(IDR_MAINFRAME));
    // Not deleted on failure: a frame destroyed while being created has already deleted itself in PostNcDestroy.
    if (!child->Create(className, title.c_str(), WS_CHILD | WS_VISIBLE | WS_OVERLAPPEDWINDOW, CFrameWnd::rectDefault,
                       mainFrame))
    {
        AfxMessageBox(L"The Markdown preview tab could not be created.", MB_OK | MB_ICONERROR);
        return nullptr;
    }
    return child;
}

void MarkdownPreviewChild::SetTabTitle (const std::wstring& title)
{
    SetTitle(title.c_str());
    SetWindowText(title.c_str());
}

int MarkdownPreviewChild::OnCreate (LPCREATESTRUCT lpCreateStruct)
{
    if (CMDIChildWndEx::OnCreate(lpCreateStruct) == -1)
        return -1;
    // AFX_IDW_PANE_FIRST: the frame lays the window out over its whole client area, as it does for a view.
    return m_preview.Create(this, AFX_IDW_PANE_FIRST) ? 0 : -1;
}

void MarkdownPreviewChild::OnSetFocus (CWnd* pOldWnd)
{
    CMDIChildWndEx::OnSetFocus(pOldWnd);
    if (m_preview.GetSafeHwnd())
        m_preview.SetFocus();
}

std::vector<MarkdownPreviewWnd*>& MarkdownPreviewWnd::All ()
{
    static std::vector<MarkdownPreviewWnd*> previews;
    return previews;
}

MarkdownPreviewWnd* MarkdownPreviewWnd::Find (const COEDocument& document)
{
    const CString path = document.GetPathName();
    for (MarkdownPreviewWnd* preview : All())
        if (preview->m_document == &document
            || (!path.IsEmpty() && _wcsicmp(path.GetString(), preview->m_path.c_str()) == 0))
            return preview;
    return nullptr;
}

BEGIN_MESSAGE_MAP(MarkdownPreviewWnd, CWnd)
    ON_WM_CREATE()
    ON_WM_SIZE()
    ON_WM_SETFOCUS()
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_DESTROY()
    ON_WM_TIMER()
    ON_BN_CLICKED(IDC_REFRESH, OnRefresh)
    ON_BN_CLICKED(IDC_RERUN, OnRerun)
    ON_BN_CLICKED(IDC_STOP, OnStop)
END_MESSAGE_MAP()

MarkdownPreviewWnd::MarkdownPreviewWnd () = default;

MarkdownPreviewWnd::~MarkdownPreviewWnd () = default;

BOOL MarkdownPreviewWnd::Create (CWnd* frame, UINT id)
{
    LPCTSTR className = AfxRegisterWndClass(CS_VREDRAW | CS_HREDRAW, ::LoadCursor(nullptr, IDC_ARROW));
    return CWnd::Create(className, L"Markdown Preview", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, CRect(0, 0, 0, 0),
                        frame, id);
}

// The callbacks of WebView2 arrive later, on this thread: the window may have been destroyed meanwhile.
MarkdownPreviewWnd* MarkdownPreviewWnd::FromWindow (HWND hwnd)
{
    return dynamic_cast<MarkdownPreviewWnd*>(CWnd::FromHandlePermanent(hwnd));
}

int MarkdownPreviewWnd::OnCreate (LPCREATESTRUCT lpCreateStruct)
{
    if (CWnd::OnCreate(lpCreateStruct) == -1)
        return -1;
    // "Refresh data" runs the report again on the database, "Stop" cancels that run; "Redraw" renders the text of
    // the editor again.
    if (!m_stop.Create(L"Stop", WS_CHILD | WS_VISIBLE | WS_DISABLED | BS_PUSHBUTTON, CRect(0, 0, 0, 0), this, IDC_STOP)
        || !m_rerun.Create(L"Refresh data", WS_CHILD | WS_VISIBLE | WS_DISABLED | BS_PUSHBUTTON, CRect(0, 0, 0, 0),
                           this, IDC_RERUN)
        || !m_refresh.Create(L"Redraw", WS_CHILD | WS_VISIBLE | WS_DISABLED | BS_PUSHBUTTON, CRect(0, 0, 0, 0), this,
                             IDC_REFRESH))
        return -1;
    m_stop.SetFont(&GetGlobalData()->fontRegular);
    m_rerun.SetFont(&GetGlobalData()->fontRegular);
    m_refresh.SetFont(&GetGlobalData()->fontRegular);
    All().push_back(this);
    return 0;
}

void MarkdownPreviewWnd::Display (COEDocument& document)
{
    // A report run again is a new document of the same file: the reader keeps their place in it too.
    const std::wstring path(document.GetPathName());
    const bool sameDocument = m_document == &document || (!path.empty() && _wcsicmp(path.c_str(), m_path.c_str()) == 0);
    m_document = &document;
    m_path = path;
    m_title = std::wstring(document.GetTitle());
    const std::string title = Text::str(m_title);
    m_theme = Markdown::ThemeForBackground(
        document.GetSettings().GetVisualAttributesSet().FindByName("Text").m_Background);

    std::string page = Markdown::RenderMarkdownPage(title, m_theme, Text::str(document.GetStorage().GetTextW()));
    if (page.size() > maxPageLength)
        page = Markdown::RenderMarkdownPage(
            title, m_theme, "The document is too large for the preview: it is shown as text in the editor.\n");
    m_html = Text::wstr(page);
    UpdateHeader();

    if (!m_webViewStarted)
    {
        m_webViewStarted = true;
        StartWebView();
    }
    else if (sameDocument)
        ReloadAtSameScroll();
    else
    {
        m_scrollY = 0;
        m_restoreAttempts = 0;
        NavigateToPage();
    }
}

// The page is loaded again from the text, which brings it back to its top: the reader keeps their place.
// Reading the position is a plain expression, which ExecuteScript runs even with JavaScript off in the page.
void MarkdownPreviewWnd::ReloadAtSameScroll ()
{
    if (!m_webView)
        return;
    const HWND hwnd = m_hWnd;
    const HRESULT result = m_webView->ExecuteScript(L"window.scrollY",
        Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
            [hwnd](HRESULT completion, LPCWSTR json) -> HRESULT
            {
                MarkdownPreviewWnd* preview = FromWindow(hwnd);
                if (!preview)
                    return S_OK;
                // A restore still under way means the page has not reached the place read before: keep that one.
                if (preview->m_restoreAttempts == 0)
                    preview->m_scrollY = SUCCEEDED(completion) && json ? _wtoi(json) : 0;
                preview->NavigateToPage();
                return S_OK;
            }).Get());
    if (FAILED(result))
    {
        if (m_restoreAttempts == 0)
            m_scrollY = 0;
        NavigateToPage();
    }
}

namespace
{
    const UINT_PTR restoreScrollTimer = 1;
    const UINT_PTR rerunWatchTimer = 2;
    const UINT rerunWatchPeriod = 250;
    const int rerunWaitTicks = 40;
    const UINT restoreScrollPeriod = 100;
    const int restoreScrollAttempts = 50;
}

// One scrollTo when the load completes is not enough: a report run again reopens its editor tab, which hides
// the preview while the page loads, and Mermaid draws its diagrams after the load, so the page is still too
// short for the place. The place is asked again until the page reports it, for a few seconds at most.
void MarkdownPreviewWnd::RestoreScroll ()
{
    if (!m_webView || m_scrollY <= 0)
    {
        m_restoreAttempts = 0;
        return;
    }
    m_restoreAttempts = restoreScrollAttempts;
    SetTimer(restoreScrollTimer, restoreScrollPeriod, nullptr);
    TryRestoreScroll();
}

void MarkdownPreviewWnd::TryRestoreScroll ()
{
    if (!m_webView || m_restoreAttempts <= 0)
        return;
    --m_restoreAttempts;
    const HWND hwnd = m_hWnd;
    const int target = m_scrollY;
    const std::wstring script = L"window.scrollTo(0, " + std::to_wstring(target) + L"); window.scrollY";
    m_webView->ExecuteScript(script.c_str(),
        Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
            [hwnd, target](HRESULT completion, LPCWSTR json) -> HRESULT
            {
                MarkdownPreviewWnd* preview = FromWindow(hwnd);
                // The page scrolls by whole device pixels: a place within one pixel is the place asked.
                if (preview && SUCCEEDED(completion) && json && std::abs(_wtoi(json) - target) <= 1)
                    preview->m_restoreAttempts = 0;
                return S_OK;
            }).Get());
}

void MarkdownPreviewWnd::WatchRerun ()
{
    m_rerunStarted = false;
    m_rerunWaitTicks = 0;
    m_stop.EnableWindow(TRUE);
    SetTimer(rerunWatchTimer, rerunWatchPeriod, nullptr);
}

void MarkdownPreviewWnd::EndRerunWatch ()
{
    KillTimer(rerunWatchTimer);
    m_stop.EnableWindow(FALSE);
}

void MarkdownPreviewWnd::OnTimer (UINT_PTR nIDEvent)
{
    if (nIDEvent == rerunWatchTimer)
    {
        // The run is over once the execution it started has ended, whether it wrote the report, failed or was
        // cancelled; a run that never started (no connection) gives up after a few seconds.
        const bool running = theApp.GetActivePrimeExecution();
        m_rerunStarted = m_rerunStarted || running;
        if ((m_rerunStarted && !running) || (!m_rerunStarted && ++m_rerunWaitTicks > rerunWaitTicks))
            EndRerunWatch();
        return;
    }
    if (nIDEvent != restoreScrollTimer)
    {
        CWnd::OnTimer(nIDEvent);
        return;
    }
    if (m_restoreAttempts <= 0)
        KillTimer(restoreScrollTimer);
    else
        TryRestoreScroll();
}

void MarkdownPreviewWnd::OnRefresh ()
{
    if (m_document)
        Display(*m_document);
}

// The report is read again in the background; once written, it replaces this page through ShowMarkdownPreview.
void MarkdownPreviewWnd::OnRerun ()
{
    if (m_path.empty())
        return;
    HealthCheck::RerunReport(std::filesystem::path(m_path));
    WatchRerun();
}

// The same command as Session > Cancel: it stops the statement running and the reads after it.
void MarkdownPreviewWnd::OnStop ()
{
    theApp.DoCancel(false);
}

void MarkdownPreviewWnd::UpdateHeader ()
{
    m_refresh.EnableWindow(m_document != nullptr);
    m_rerun.EnableWindow(!m_path.empty() && HealthCheck::CanRerunReport(std::filesystem::path(m_path)));
    CRect header;
    GetClientRect(header);
    header.bottom = HeaderHeight();
    InvalidateRect(header, FALSE);
}

int MarkdownPreviewWnd::HeaderHeight () const
{
    LOGFONT font {};
    GetGlobalData()->fontRegular.GetLogFont(&font);
    const int textHeight = font.lfHeight < 0 ? -font.lfHeight : font.lfHeight;
    return textHeight * 2 + 8;
}

void MarkdownPreviewWnd::Layout ()
{
    CRect client;
    GetClientRect(client);
    const int header = HeaderHeight();

    CClientDC dc(this);
    CFont* oldFont = dc.SelectObject(&GetGlobalData()->fontRegular);
    const int redrawWidth = dc.GetTextExtent(L"Redraw").cx + header;
    const int rerunWidth = dc.GetTextExtent(L"Refresh data").cx + header;
    const int stopWidth = dc.GetTextExtent(L"Stop").cx + header;
    dc.SelectObject(oldFont);
    if (m_refresh.GetSafeHwnd() && m_rerun.GetSafeHwnd() && m_stop.GetSafeHwnd())
    {
        const int redrawLeft = client.right - redrawWidth - 3;
        const int rerunLeft = redrawLeft - rerunWidth - 3;
        m_refresh.SetWindowPos(nullptr, redrawLeft, 3, redrawWidth, header - 6, SWP_NOZORDER | SWP_NOACTIVATE);
        m_rerun.SetWindowPos(nullptr, rerunLeft, 3, rerunWidth, header - 6, SWP_NOZORDER | SWP_NOACTIVATE);
        m_stop.SetWindowPos(nullptr, rerunLeft - stopWidth - 3, 3, stopWidth, header - 6,
                            SWP_NOZORDER | SWP_NOACTIVATE);
    }

    if (!m_controller)
        return;
    client.top = header < client.bottom ? header : client.bottom;
    m_controller->put_Bounds(client);
}

void MarkdownPreviewWnd::StartWebView ()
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
                MarkdownPreviewWnd* preview = FromWindow(hwnd);
                return preview ? preview->OnEnvironmentCreated(completion, environment) : S_OK;
            }).Get());
    if (FAILED(result))
        ShowFailure(L"The Microsoft Edge WebView2 Runtime could not be started (" + HexResult(result) + L").");
}

HRESULT MarkdownPreviewWnd::OnEnvironmentCreated (HRESULT result, ICoreWebView2Environment* environment)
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
                MarkdownPreviewWnd* preview = FromWindow(hwnd);
                return preview ? preview->OnControllerCreated(completion, controller) : S_OK;
            }).Get());
}

HRESULT MarkdownPreviewWnd::OnControllerCreated (HRESULT result, ICoreWebView2Controller* controller)
{
    if (FAILED(result) || !controller)
    {
        ShowFailure(L"The WebView2 view could not be created (" + HexResult(result) + L").");
        return S_OK;
    }
    m_controller = controller;
    m_controller->get_CoreWebView2(&m_webView);
    ConfigureWebView();
    Layout();
    NavigateToPage();
    return S_OK;
}

void MarkdownPreviewWnd::ConfigureWebView ()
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
            MarkdownPreviewWnd* preview = FromWindow(hwnd);
            if (preview && preview->m_pendingNavigations > 0)
            {
                --preview->m_pendingNavigations;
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
            MarkdownPreviewWnd* preview = FromWindow(hwnd);
            if (preview && SUCCEEDED(args->get_IsSuccess(&success)) && success)
            {
                preview->DrawDiagrams();
                preview->RestoreScroll();
            }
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

void MarkdownPreviewWnd::NavigateToPage ()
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

bool MarkdownPreviewWnd::HasDiagrams () const
{
    return m_html.find(L"language-mermaid") != std::wstring::npos && !DiagramScript().empty();
}

// Run only on a page that holds a diagram, so that the others do not pay for loading Mermaid.
void MarkdownPreviewWnd::DrawDiagrams ()
{
    if (!m_webView || !HasDiagrams())
        return;
    m_webView->ExecuteScript(DiagramScript().c_str(), nullptr);
}

void MarkdownPreviewWnd::ShowFailure (const std::wstring& reason)
{
    m_failure = reason + L"\n\nThe Markdown preview needs the Microsoft Edge WebView2 Runtime, part of Windows 11 "
                         L"and of up-to-date Windows 10. The document stays open as text in the editor.";
    Invalidate();
}

void MarkdownPreviewWnd::OnSize (UINT nType, int cx, int cy)
{
    CWnd::OnSize(nType, cx, cy);
    Layout();
}

void MarkdownPreviewWnd::OnSetFocus (CWnd* pOldWnd)
{
    CWnd::OnSetFocus(pOldWnd);
    if (m_controller)
        m_controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
}

// Everything is painted in OnPaint; erasing first would make the header flicker as the tab is resized.
BOOL MarkdownPreviewWnd::OnEraseBkgnd (CDC*)
{
    return TRUE;
}

void MarkdownPreviewWnd::OnPaint ()
{
    CPaintDC dc(this);
    CRect client;
    GetClientRect(client);
    const int headerHeight = HeaderHeight();

    CRect header(client.left, client.top, client.right, client.top + headerHeight);
    dc.FillSolidRect(header, GetGlobalData()->clrBarFace);
    CRect body(client.left, header.bottom, client.right, client.bottom);
    dc.FillSolidRect(body, ::GetSysColor(COLOR_WINDOW));

    CFont* oldFont = dc.SelectObject(&GetGlobalData()->fontRegular);
    dc.SetBkMode(TRANSPARENT);
    dc.SetTextColor(GetGlobalData()->clrBarText);
    CRect title(header);
    title.left += 6;
    if (m_rerun.GetSafeHwnd())
    {
        CRect button;
        m_rerun.GetWindowRect(button);
        ScreenToClient(button);
        title.right = button.left - 6;
    }
    std::wstring text = m_title;
    if (m_title.empty())
        text = L"No document: use View > Markdown Preview in an editor.";
    else if (!m_document)
        text += L" (closed)";
    dc.DrawText(text.c_str(), static_cast<int>(text.size()), title,
                DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

    if (!m_failure.empty())
    {
        body.DeflateRect(16, 16);
        dc.SetTextColor(::GetSysColor(COLOR_WINDOWTEXT));
        dc.DrawText(m_failure.c_str(), static_cast<int>(m_failure.size()), body, DT_WORDBREAK | DT_NOPREFIX);
    }
    dc.SelectObject(oldFont);
}

void MarkdownPreviewWnd::OnDestroy ()
{
    KillTimer(restoreScrollTimer);
    KillTimer(rerunWatchTimer);
    if (m_controller)
        m_controller->Close();
    m_webView.Reset();
    m_controller.Reset();
    std::vector<MarkdownPreviewWnd*>& previews = All();
    previews.erase(std::remove(previews.begin(), previews.end(), this), previews.end());
    CWnd::OnDestroy();
}
