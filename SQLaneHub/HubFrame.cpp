#include "stdafx.h"
#include "HubFrame.h"

#include "resource.h"
#include "VersionInfo.rh"

#include "ConnectData/LaunchEnvironment.h"

#include <shellapi.h>
#include <shlobj.h>
#include <uxtheme.h>

#include <algorithm>
#include <cwchar>
#include <iterator>
#include <utility>

using namespace ConnectProfiles;

namespace
{
    // Not AFX_IDW_STATUS_BAR: the frame would write the prompts of the menu items over the folder.
    constexpr UINT kStatusBarId = AFX_IDW_CONTROLBAR_FIRST + 0x20;
    constexpr UINT kTreeId = 1;
    constexpr UINT kTabsId = 2;
    constexpr UINT_PTR kWatchTimer = 1;
    constexpr UINT kWatchPeriod = 250;
    constexpr int kTreeWidth = 280;
    constexpr int kGap = 4;
    constexpr UINT kIndicators[] = { ID_INDICATOR_FOLDER, ID_INDICATOR_CLIENT, ID_INDICATOR_OPEN };

    std::wstring ModuleFolder()
    {
        wchar_t path[MAX_PATH] = {};
        ::GetModuleFileNameW(nullptr, path, MAX_PATH);
        std::wstring folder = path;
        return folder.substr(0, folder.find_last_of(L'\\'));
    }

    std::wstring RoamingFolder()
    {
        wchar_t* path = nullptr;
        std::wstring folder;
        if (SUCCEEDED(::SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &path)))
            folder = path;
        ::CoTaskMemFree(path);
        return folder;
    }

    COLORREF ToColorRef(const FolderColor& color)
    {
        return RGB(color.red, color.green, color.blue);
    }

    HICON StockIcon(SHSTOCKICONID id)
    {
        SHSTOCKICONINFO info = {};
        info.cbSize = sizeof info;
        return SUCCEEDED(::SHGetStockIconInfo(id, SHGSI_ICON | SHGSI_SMALLICON, &info)) ? info.hIcon : nullptr;
    }

    // The folder icon with a square of `color` in its lower left corner, as a 32-bit bitmap with alpha:
    // the square is written pixel by pixel, GDI would leave its alpha at zero.
    HBITMAP ColoredFolder(HICON folder, int size, COLORREF color)
    {
        BITMAPINFO format = {};
        format.bmiHeader.biSize = sizeof format.bmiHeader;
        format.bmiHeader.biWidth = size;
        format.bmiHeader.biHeight = -size;
        format.bmiHeader.biPlanes = 1;
        format.bmiHeader.biBitCount = 32;
        format.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        HBITMAP bitmap = ::CreateDIBSection(nullptr, &format, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!bitmap)
            return nullptr;
        HDC dc = ::CreateCompatibleDC(nullptr);
        HGDIOBJ previous = ::SelectObject(dc, bitmap);
        ::DrawIconEx(dc, 0, 0, folder, size, size, 0, nullptr, DI_NORMAL);
        ::GdiFlush();
        auto* pixels = static_cast<DWORD*>(bits);
        const int square = size * 7 / 16;
        const DWORD pixel = 0xFF000000 | (GetRValue(color) << 16) | (GetGValue(color) << 8) | GetBValue(color);
        for (int row = size - square; row < size; ++row)
            for (int column = 0; column < square; ++column)
                pixels[row * size + column] = pixel;
        ::SelectObject(dc, previous);
        ::DeleteDC(dc);
        return bitmap;
    }
}

BEGIN_MESSAGE_MAP(CHubFrame, CFrameWnd)
    ON_WM_CREATE()
    ON_WM_SETFOCUS()
    ON_WM_MOVE()
    ON_WM_TIMER()
    ON_WM_CLOSE()
    ON_COMMAND(ID_HUB_REFRESH, &CHubFrame::OnRefresh)
    ON_COMMAND(ID_HUB_CLOSE_TAB, &CHubFrame::OnCloseTab)
    ON_UPDATE_COMMAND_UI(ID_HUB_CLOSE_TAB, &CHubFrame::OnUpdateCloseTab)
    ON_COMMAND(ID_APP_ABOUT, &CHubFrame::OnAbout)
    ON_COMMAND(ID_APP_EXIT, &CHubFrame::OnExit)
    ON_NOTIFY(NM_DBLCLK, kTreeId, &CHubFrame::OnTreeOpen)
    ON_NOTIFY(NM_RETURN, kTreeId, &CHubFrame::OnTreeOpen)
    ON_NOTIFY(TVN_SELCHANGED, kTreeId, &CHubFrame::OnTreeSelChanged)
    ON_NOTIFY(TCN_SELCHANGE, kTabsId, &CHubFrame::OnTabSelChange)
    ON_MESSAGE(WM_HUB_CLOSE_TAB, &CHubFrame::OnCloseTabAt)
END_MESSAGE_MAP()

int CHubFrame::Scaled(int value) const
{
    return ::MulDiv(value, static_cast<int>(::GetDpiForWindow(m_hWnd)), USER_DEFAULT_SCREEN_DPI);
}

int CHubFrame::OnCreate(LPCREATESTRUCT createStruct)
{
    if (CFrameWnd::OnCreate(createStruct) == -1)
        return -1;
    NONCLIENTMETRICSW metrics = {};
    metrics.cbSize = sizeof metrics;
    ::SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof metrics, &metrics, 0, ::GetDpiForWindow(m_hWnd));
    m_font.CreateFontIndirect(&metrics.lfMessageFont);

    const DWORD treeStyle = WS_CHILD | WS_VISIBLE | WS_TABSTOP | TVS_HASBUTTONS | TVS_LINESATROOT | TVS_SHOWSELALWAYS | TVS_FULLROWSELECT;
    if (!m_tree.CreateEx(WS_EX_CLIENTEDGE, treeStyle, CRect(), this, kTreeId)
        || !m_tabs.Create(WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | TCS_OWNERDRAWFIXED | TCS_FOCUSNEVER, CRect(), this, kTabsId)
        || !m_status.Create(this, WS_CHILD | WS_VISIBLE | CBRS_BOTTOM, kStatusBarId)
        || !m_status.SetIndicators(kIndicators, static_cast<int>(std::size(kIndicators))))
        return -1;
    ::SetWindowTheme(m_tree.m_hWnd, L"Explorer", nullptr);
    m_tree.SetFont(&m_font);
    m_tabs.SetFont(&m_font);
    m_tabs.SetPadding(CSize(Scaled(14), Scaled(5)));
    m_status.SetFont(&m_font);
    m_status.SetPaneInfo(0, ID_INDICATOR_FOLDER, SBPS_STRETCH, 0);
    m_status.SetPaneInfo(1, ID_INDICATOR_CLIENT, SBPS_NORMAL, Scaled(240));
    m_status.SetPaneInfo(2, ID_INDICATOR_OPEN, SBPS_NORMAL, Scaled(80));
    CreateImages();
    LoadCatalog();
    SetTimer(kWatchTimer, kWatchPeriod, nullptr);
    return 0;
}

void CHubFrame::CreateImages()
{
    const int size = ::GetSystemMetricsForDpi(SM_CXSMICON, ::GetDpiForWindow(m_hWnd));
    m_images.Create(size, size, ILC_COLOR32, 4, 4);
    HICON folder = StockIcon(SIID_FOLDER);
    m_folderImage = m_images.Add(folder);
    ::DestroyIcon(folder);
    HICON sqlane = static_cast<HICON>(::LoadImageW(AfxGetResourceHandle(), MAKEINTRESOURCEW(IDR_MAINFRAME), IMAGE_ICON, size, size, 0));
    m_connectionImage = m_images.Add(sqlane);
    ::DestroyIcon(sqlane);
    m_tree.SetImageList(&m_images, TVSIL_NORMAL);
}

int CHubFrame::FolderImage(const FolderSettings* settings)
{
    if (!settings || !settings->color)
        return m_folderImage;
    const COLORREF color = ToColorRef(*settings->color);
    if (const auto known = m_colorImages.find(color); known != m_colorImages.end())
        return known->second;
    int width = 0;
    int height = 0;
    ::ImageList_GetIconSize(m_images.m_hImageList, &width, &height);
    HICON folder = StockIcon(SIID_FOLDER);
    HBITMAP bitmap = ColoredFolder(folder, width, color);
    ::DestroyIcon(folder);
    const int image = bitmap ? ::ImageList_Add(m_images.m_hImageList, bitmap, nullptr) : m_folderImage;
    if (bitmap)
        ::DeleteObject(bitmap);
    m_colorImages.emplace(color, image);
    return image;
}

void CHubFrame::LoadCatalog()
{
    const SettingsFolders folders = { RoamingFolder() + L"\\SQLane", ModuleFolder() + L"\\SharedDataU" };
    const std::optional<std::wstring> file = ConnectionsFile(folders,
        [](const std::wstring& path) { return ::GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; });
    m_catalog = HubCatalogContent();
    m_catalogFile = file.value_or(std::wstring());
    // SQLane writes connections.xml with its first saved connection: until then the tree is just empty.
    if (file && ::GetFileAttributesW(file->c_str()) != INVALID_FILE_ATTRIBUTES)
    {
        HubCatalogReading reading = ReadConnectionsXml(*file);
        if (!reading.error.empty())
            Ask(reading.error, MB_OK | MB_ICONERROR);
        m_catalog = std::move(reading.content);
    }
    FillTree();
    UpdateStatus();
}

void CHubFrame::FillTree()
{
    m_tree.SetRedraw(FALSE);
    m_tree.DeleteAllItems();
    const FolderNode root = BuildHubTree(m_catalog.folders, m_catalog.connections);
    struct Pending { const FolderNode* node; HTREEITEM item; };
    // A list of the folders still to fill rather than a recursion; each parent gets its subfolders, then
    // its connections, in the order of the tree.
    std::vector<Pending> pending = { { &root, TVI_ROOT } };
    std::vector<HTREEITEM> folders;
    const UINT mask = TVIF_TEXT | TVIF_IMAGE | TVIF_SELECTEDIMAGE | TVIF_PARAM;
    while (!pending.empty())
    {
        const Pending current = pending.back();
        pending.pop_back();
        for (const FolderNode& folder : current.node->folders)
        {
            const auto settings = std::find_if(m_catalog.folders.begin(), m_catalog.folders.end(),
                [&folder](const FolderSettings& declared) { return declared.path == folder.path; });
            const int image = FolderImage(settings == m_catalog.folders.end() ? nullptr : &*settings);
            HTREEITEM item = m_tree.InsertItem(mask, folder.path.Names().back().c_str(), image, image, 0, 0, 0, current.item, TVI_LAST);
            folders.push_back(item);
            pending.push_back({ &folder, item });
        }
        for (const std::size_t index : current.node->connections)
            m_tree.InsertItem(mask, LabelOf(m_catalog.connections[index]).c_str(), m_connectionImage, m_connectionImage,
                              0, 0, static_cast<LPARAM>(index + 1), current.item, TVI_LAST);
    }
    for (HTREEITEM folder : folders)
        m_tree.Expand(folder, TVE_EXPAND);
    m_tree.SetRedraw(TRUE);
    m_tree.Invalidate();
}

std::optional<std::size_t> CHubFrame::SelectedConnection() const
{
    HTREEITEM item = m_tree.GetSelectedItem();
    const DWORD_PTR data = item ? m_tree.GetItemData(item) : 0;
    if (data == 0 || data > m_catalog.connections.size())
        return std::nullopt;
    return static_cast<std::size_t>(data - 1);
}

std::optional<std::wstring> CHubFrame::EnvironmentFor(const HubConnection& connection)
{
    OracleClient client;
    if (!connection.client.empty())
    {
        const OracleClient* found = FindOracleClient(m_catalog.clients, connection.client);
        if (!found)
        {
            const std::wstring message = L"The Oracle client \"" + connection.client + L"\" of " + LabelOf(connection)
                + L" is not declared in connections.xml.";
            Ask(message, MB_OK | MB_ICONERROR);
            return std::nullopt;
        }
        client = *found;
    }
    wchar_t* strings = ::GetEnvironmentStringsW();
    if (!strings)
        return LaunchEnvironment::ToBlock(LaunchEnvironment::ForClient({}, client, connection.nlsLang));
    const wchar_t* end = strings;
    while (*end)
        end += wcslen(end) + 1;
    std::vector<LaunchEnvironment::Variable> inherited = LaunchEnvironment::ParseBlock(std::wstring_view(strings, static_cast<std::size_t>(end - strings)));
    ::FreeEnvironmentStringsW(strings);
    return LaunchEnvironment::ToBlock(LaunchEnvironment::ForClient(std::move(inherited), client, connection.nlsLang));
}

void CHubFrame::OpenConnection(std::size_t index)
{
    // Opening a connection while the Hub waits for its SQLanes to close means the user changed their mind.
    if (m_closing)
    {
        m_closing = false;
        for (const auto& hosted : m_hosted)
            hosted->ForgetCloseRequest();
    }
    const HubConnection connection = m_catalog.connections[index];
    const ProfileReference reference = ProfileReference::Of(connection.signature);
    const auto open = std::find_if(m_hosted.begin(), m_hosted.end(),
        [&reference](const auto& hosted) { return reference.Matches(hosted->Connection().signature); });
    if (open != m_hosted.end())
    {
        const HostedSQLane* existing = open->get();
        const std::wstring question = LabelOf(connection) + L" is already open.\n\nOpen another SQLane on it?";
        if (Ask(question, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
        {
            // Looked up again: the SQLane may have gone while the question was shown.
            const auto still = std::find_if(m_hosted.begin(), m_hosted.end(), [existing](const auto& hosted) { return hosted.get() == existing; });
            if (still != m_hosted.end())
                ShowTab(static_cast<std::size_t>(still - m_hosted.begin()));
            return;
        }
    }
    const std::wstring executable = ModuleFolder() + L"\\SQLane.exe";
    const std::optional<std::wstring> environment = EnvironmentFor(connection);
    if (!environment)
        return;
    std::wstring error;
    std::unique_ptr<HostedSQLane> hosted = HostedSQLane::Start(SQLaneCommandLine(executable, reference), *environment, connection, error);
    if (!hosted)
    {
        Ask(L"Cannot start \"" + executable + L"\".\n" + error, MB_OK | MB_ICONERROR);
        return;
    }
    const std::optional<FolderColor> color = InheritedColor(m_catalog.folders, connection.folder);
    const int tab = static_cast<int>(m_hosted.size());
    m_tabs.InsertTab(tab, LabelOf(connection).c_str(), color ? std::optional<COLORREF>(ToColorRef(*color)) : std::nullopt);
    m_hosted.push_back(std::move(hosted));
    ShowTab(static_cast<std::size_t>(tab));
}

void CHubFrame::ShowTab(std::optional<std::size_t> index)
{
    if (index)
        m_tabs.SetCurSel(static_cast<int>(*index));
    PlaceHosted();
    UpdateTitle();
    UpdateStatus();
    if (index)
        m_hosted[*index]->Activate();
}

void CHubFrame::PlaceHosted()
{
    if (!m_tabs.GetSafeHwnd() || m_hosted.empty())
        return;
    CRect area;
    m_tabs.GetWindowRect(area);
    m_tabs.AdjustRect(FALSE, area);
    const int current = m_tabs.GetCurSel();
    for (std::size_t tab = 0; tab < m_hosted.size(); ++tab)
        m_hosted[tab]->Place(area, static_cast<int>(tab) == current && !IsIconic());
}

void CHubFrame::WatchHosted()
{
    const int current = m_tabs.GetCurSel();
    bool changed = false;
    for (std::size_t tab = 0; tab < m_hosted.size(); ++tab)
    {
        if (!m_hosted[tab]->TryAdopt(m_hWnd))
            continue;
        changed = true;
        if (static_cast<int>(tab) == current)
            m_hosted[tab]->Activate();
    }
    bool shownExited = false;
    for (std::size_t tab = m_hosted.size(); tab-- > 0;)
    {
        if (!m_hosted[tab]->HasExited())
            continue;
        const std::optional<int> selected = m_tabs.GetCurSel() >= 0 ? std::optional<int>(m_tabs.GetCurSel()) : std::nullopt;
        shownExited = shownExited || selected == std::optional<int>(static_cast<int>(tab));
        const TabClosing closing = { m_hosted.size(), tab, selected ? std::optional<std::size_t>(static_cast<std::size_t>(*selected)) : std::nullopt };
        m_tabs.DeleteItem(static_cast<int>(tab));
        m_hosted.erase(m_hosted.begin() + static_cast<std::ptrdiff_t>(tab));
        if (const std::optional<std::size_t> next = TabAfterClose(closing))
            m_tabs.SetCurSel(static_cast<int>(*next));
        changed = true;
    }
    if (!changed)
        return;
    ShowTab(std::nullopt);
    // The SQLane shown had the focus: the one now shown takes it, unless the user went to another program.
    const int shown = m_tabs.GetCurSel();
    HWND foreground = ::GetForegroundWindow();
    if (shownExited && shown >= 0 && (!foreground || foreground == m_hWnd))
        m_hosted[static_cast<std::size_t>(shown)]->Activate();
}

void CHubFrame::OnTimer(UINT_PTR timerId)
{
    if (timerId != kWatchTimer)
    {
        CFrameWnd::OnTimer(timerId);
        return;
    }
    // While one of the Hub's message boxes is open, its own message loop still runs this timer; the tabs
    // and the frame must stay as the code that opened the box left them.
    if (m_modal)
        return;
    WatchHosted();
    if (!m_closing)
        return;
    if (m_hosted.empty())
    {
        DestroyWindow();
        return;
    }
    // A SQLane whose user cancelled its prompt keeps the Hub open with it.
    const bool refused = std::any_of(m_hosted.begin(), m_hosted.end(), [](const auto& hosted) { return hosted->RefusedToClose(); });
    if (!refused)
        return;
    m_closing = false;
    for (const auto& hosted : m_hosted)
        hosted->ForgetCloseRequest();
}

void CHubFrame::OnClose()
{
    if (m_hosted.empty())
    {
        CFrameWnd::OnClose();
        return;
    }
    // The Hub goes once every SQLane has gone; each may first ask to save its scripts.
    m_closing = true;
    for (const auto& hosted : m_hosted)
        hosted->RequestClose();
}

void CHubFrame::OnExit()
{
    PostMessage(WM_CLOSE);
}

void CHubFrame::RecalcLayout(BOOL notify)
{
    CFrameWnd::RecalcLayout(notify);
    if (!m_tree.GetSafeHwnd())
        return;
    CRect area;
    RepositionBars(AFX_IDW_CONTROLBAR_FIRST, AFX_IDW_CONTROLBAR_LAST, 0, reposQuery, area);
    const int treeWidth = Scaled(kTreeWidth);
    const int gap = Scaled(kGap);
    m_tree.MoveWindow(area.left, area.top, treeWidth, area.Height());
    m_tabs.MoveWindow(area.left + treeWidth + gap, area.top, (std::max)(0, area.Width() - treeWidth - gap), area.Height());
    PlaceHosted();
}

void CHubFrame::OnMove(int x, int y)
{
    CFrameWnd::OnMove(x, y);
    PlaceHosted();
}

void CHubFrame::OnSetFocus(CWnd* /*oldWnd*/)
{
    if (m_tree.GetSafeHwnd())
        m_tree.SetFocus();
}

void CHubFrame::OnRefresh()
{
    LoadCatalog();
}

void CHubFrame::OnCloseTab()
{
    const int current = m_tabs.GetCurSel();
    if (current >= 0)
        m_hosted[static_cast<std::size_t>(current)]->RequestClose();
}

void CHubFrame::OnUpdateCloseTab(CCmdUI* cmdUI)
{
    cmdUI->Enable(m_tabs.GetCurSel() >= 0);
}

LRESULT CHubFrame::OnCloseTabAt(WPARAM index, LPARAM)
{
    if (index < m_hosted.size())
        m_hosted[index]->RequestClose();
    return 0;
}

void CHubFrame::OnAbout()
{
    Ask(L"SQLane Hub " _CRT_WIDE(SQLTOOLS_VERSION_STR) L"\n\nOpens each saved connection of SQLane in its own tab.", MB_OK | MB_ICONINFORMATION);
}

int CHubFrame::Ask(const std::wstring& text, UINT type)
{
    m_modal = true;
    const int answer = AfxMessageBox(text.c_str(), type);
    m_modal = false;
    return answer;
}

void CHubFrame::OnTreeOpen(NMHDR* /*header*/, LRESULT* result)
{
    const std::optional<std::size_t> connection = SelectedConnection();
    *result = connection ? 1 : 0;
    if (connection)
        OpenConnection(*connection);
}

void CHubFrame::OnTreeSelChanged(NMHDR* /*header*/, LRESULT* result)
{
    *result = 0;
    UpdateStatus();
}

void CHubFrame::OnTabSelChange(NMHDR* /*header*/, LRESULT* result)
{
    *result = 0;
    const int current = m_tabs.GetCurSel();
    ShowTab(current >= 0 ? std::optional<std::size_t>(static_cast<std::size_t>(current)) : std::nullopt);
}

void CHubFrame::UpdateStatus()
{
    if (!m_status.GetSafeHwnd())
        return;
    std::wstring folder;
    std::wstring client;
    if (const std::optional<std::size_t> index = SelectedConnection())
    {
        const HubConnection& connection = m_catalog.connections[*index];
        folder = connection.folder.IsRoot() ? L"(no folder)" : connection.folder.ToString();
        client = L"Client: " + (connection.client.empty() ? std::wstring(L"Windows environment") : connection.client);
    }
    else if (m_catalogFile.empty())
        folder = L"No connections.xml: start SQLane once to create it.";
    m_status.SetPaneText(0, folder.c_str());
    m_status.SetPaneText(1, client.c_str());
    m_status.SetPaneText(2, (std::to_wstring(m_hosted.size()) + L" open").c_str());
}

void CHubFrame::UpdateTitle()
{
    const int current = m_tabs.GetCurSel();
    std::wstring title = L"SQLane Hub";
    if (current >= 0 && static_cast<std::size_t>(current) < m_hosted.size())
        title += L" - " + LabelOf(m_hosted[static_cast<std::size_t>(current)]->Connection());
    SetWindowText(title.c_str());
}
