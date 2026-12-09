#include "stdafx.h"

#include "HubFrame.h"
#include "resource.h"

// Version 6 of the common controls: the themed tree and tabs of Windows, as SQLane uses them.
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace
{
    constexpr int kInitialWidth = 1280;
    constexpr int kInitialHeight = 800;
}

class CHubApp : public CWinApp
{
public:
    BOOL InitInstance() override;
};

CHubApp theApp;

BOOL CHubApp::InitInstance()
{
    CWinApp::InitInstance();
    INITCOMMONCONTROLSEX controls = { sizeof controls, ICC_TREEVIEW_CLASSES | ICC_TAB_CLASSES | ICC_BAR_CLASSES };
    ::InitCommonControlsEx(&controls);

    auto* frame = new CHubFrame;
    m_pMainWnd = frame;
    // No FWS_ADDTOTITLE: the Hub writes its title itself, with the connection of the current tab.
    if (!frame->LoadFrame(IDR_MAINFRAME, WS_OVERLAPPEDWINDOW))
        return FALSE;
    const UINT dpi = ::GetDpiForWindow(frame->m_hWnd);
    frame->SetWindowPos(nullptr, 0, 0, ::MulDiv(kInitialWidth, static_cast<int>(dpi), USER_DEFAULT_SCREEN_DPI),
                        ::MulDiv(kInitialHeight, static_cast<int>(dpi), USER_DEFAULT_SCREEN_DPI), SWP_NOMOVE | SWP_NOZORDER);
    frame->ShowWindow(m_nCmdShow);
    frame->UpdateWindow();
    return TRUE;
}
