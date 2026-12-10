#include "stdafx.h"
#include "HubFrame.h"

#include "resource.h"
#include "VersionInfo.rh"

#include "ClientEnvironment.h"
#include "FolderColorRef.h"
#include "HubColors.h"

#include <shlobj.h>
#include <uxtheme.h>

#include <algorithm>
#include <cwchar>
#include <iterator>
#include <utility>

using namespace ConnectProfiles;

namespace
{
    constexpr UINT kTreeId = 1;
    constexpr UINT kTabsId = 2;
    constexpr UINT kSearchId = 3;
    constexpr UINT kStatusId = 4;
    constexpr UINT_PTR kWatchTimer = 1;
    constexpr UINT kWatchPeriod = 250;
    // connections.xml is checked every eighth tick, about every two seconds: SQLane rewrites it seldom.
    constexpr unsigned kCatalogWatchTicks = 8;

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

    // Empty when SQLane was never set up; the file itself may not exist yet.
    std::wstring FindCatalogFile()
    {
        const SettingsFolders folders = { RoamingFolder() + L"\\SQLane", ModuleFolder() + L"\\SharedDataU" };
        const std::optional<std::wstring> file = ConnectionsFile(folders,
            [](const std::wstring& path) { return ::GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; });
        return file.value_or(std::wstring());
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
    ON_COMMAND(ID_HUB_OPEN, &CHubFrame::OnOpen)
    ON_UPDATE_COMMAND_UI(ID_HUB_OPEN, &CHubFrame::OnUpdateOpen)
    ON_COMMAND(ID_HUB_NEW_FOLDER, &CHubFrame::OnNewFolder)
    ON_UPDATE_COMMAND_UI(ID_HUB_NEW_FOLDER, &CHubFrame::OnUpdateNewFolder)
    ON_COMMAND(ID_HUB_RENAME, &CHubFrame::OnRename)
    ON_UPDATE_COMMAND_UI(ID_HUB_RENAME, &CHubFrame::OnUpdateFolderCommand)
    ON_COMMAND(ID_HUB_DELETE_FOLDER, &CHubFrame::OnDeleteFolder)
    ON_UPDATE_COMMAND_UI(ID_HUB_DELETE_FOLDER, &CHubFrame::OnUpdateFolderCommand)
    ON_COMMAND(ID_HUB_PROPERTIES, &CHubFrame::OnProperties)
    ON_UPDATE_COMMAND_UI(ID_HUB_PROPERTIES, &CHubFrame::OnUpdateProperties)
    ON_COMMAND(ID_HUB_ORACLE_CLIENTS, &CHubFrame::OnOracleClients)
    ON_WM_CONTEXTMENU()
    ON_NOTIFY(NM_RCLICK, kTreeId, &CHubFrame::OnTreeRightClick)
    ON_NOTIFY(TVN_BEGINLABELEDIT, kTreeId, &CHubFrame::OnTreeBeginLabelEdit)
    ON_NOTIFY(TVN_ENDLABELEDIT, kTreeId, &CHubFrame::OnTreeEndLabelEdit)
    ON_MESSAGE(WM_HUB_TREE_DROP, &CHubFrame::OnTreeDrop)
    ON_MESSAGE(WM_HUB_RENAME_FOLDER, &CHubFrame::OnRenameFolder)
    ON_WM_SETCURSOR()
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONDBLCLK()
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONUP()
    ON_WM_CAPTURECHANGED()
    ON_EN_CHANGE(kSearchId, &CHubFrame::OnSearchChange)
    ON_EN_SETFOCUS(kSearchId, &CHubFrame::OnSearchFocus)
    ON_EN_KILLFOCUS(kSearchId, &CHubFrame::OnSearchFocus)
    ON_WM_ERASEBKGND()
    ON_COMMAND(ID_HUB_FIND, &CHubFrame::OnFind)
    ON_COMMAND(ID_HUB_TOGGLE_TREE, &CHubFrame::OnToggleTree)
    ON_UPDATE_COMMAND_UI(ID_HUB_TOGGLE_TREE, &CHubFrame::OnUpdateToggleTree)
    ON_COMMAND_RANGE(ID_HUB_MOVE_TO_FIRST, ID_HUB_MOVE_TO_LAST, &CHubFrame::OnMoveTo)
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

    const DWORD treeStyle = WS_CHILD | WS_VISIBLE | WS_TABSTOP | TVS_HASBUTTONS | TVS_LINESATROOT | TVS_SHOWSELALWAYS | TVS_FULLROWSELECT | TVS_EDITLABELS;
    // No sunken borders: the panes sit flat on the white of the frame, parted by rules it draws.
    if (!m_search.Create(WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, CRect(), this, kSearchId)
        || !m_tree.Create(treeStyle, CRect(), this, kTreeId)
        || !m_tabs.Create(WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | TCS_FOCUSNEVER, CRect(), this, kTabsId)
        || !m_status.Create(this, kStatusId, m_font))
        return -1;
    ::SetWindowTheme(m_tree.m_hWnd, L"Explorer", nullptr);
    SetUpLayout();
    m_tree.SetFont(&m_font);
    m_tabs.SetFont(&m_font);
    // Room on each side of a label for the folder square on the left and the close cross on the right.
    m_tabs.SetPadding(CSize(Scaled(24), Scaled(7)));
    m_tree.CreateImages();
    // The menu bar takes the window colour, white, instead of the grey of the system menu colour, as the
    // tree and the toolbars of SQLane do; the popup menus keep the system look.
    MENUINFO menuInfo = { sizeof menuInfo };
    menuInfo.fMask = MIM_BACKGROUND;
    menuInfo.hbrBack = ::GetSysColorBrush(COLOR_WINDOW);
    if (CMenu* menu = GetMenu())
    {
        ::SetMenuInfo(menu->GetSafeHmenu(), &menuInfo);
        DrawMenuBar();
    }
    Reload(TreeSelection(), ReloadCause::User);
    SetTimer(kWatchTimer, kWatchPeriod, nullptr);
    return 0;
}

void CHubFrame::Reload(const TreeSelection& selection, ReloadCause cause)
{
    if (!m_searching)
        m_collapsed = m_tree.CollapsedFolders();
    const std::wstring file = FindCatalogFile();
    // Taken before the file is read: a change made while it is read is seen at the next watch.
    const std::optional<ULONGLONG> time = LastWriteTime(file);
    // SQLane writes connections.xml with its first saved connection: until then the tree is just empty.
    HubCatalogReading reading;
    if (time)
        reading = ReadConnectionsXml(file, cause == ReloadCause::User ? kUserLockTimeout : 0);
    if (!reading.error.empty())
    {
        // The tree keeps what was last read, and the file is read again at the next watch: a SQLane
        // writing it or a program holding it for a moment is not worth a message the user did not ask for.
        m_catalogFile = file;
        m_catalogUnread = true;
        if (cause == ReloadCause::User)
            Ask(reading.error, MB_OK | MB_ICONERROR);
        return;
    }
    m_catalogFile = file;
    m_catalogTime = time;
    m_catalogUnread = false;
    m_catalog = std::move(reading.catalog);
    FillTree();
    Reselect(selection);
    UpdateTabColors();
    UpdateStatus();
}

void CHubFrame::WatchCatalog()
{
    if (++m_watchTicks < kCatalogWatchTicks)
        return;
    m_watchTicks = 0;
    // Filling the tree again would end the drag, the label edit or the mouse action under way.
    if (m_tree.IsBusy() || ::GetCapture())
        return;
    const std::wstring file = FindCatalogFile();
    if (!m_catalogUnread && file == m_catalogFile && LastWriteTime(file) == m_catalogTime)
        return;
    Reload(CurrentSelection(), ReloadCause::Watch);
}

CHubFrame::TreeSelection CHubFrame::CurrentSelection() const
{
    HTREEITEM item = m_tree.GetSelectedItem();
    if (const std::optional<std::size_t> index = m_tree.ConnectionOf(item))
        return { KeyOf(m_catalog, *index), std::nullopt };
    if (m_tree.IsFolder(item))
        return { std::nullopt, m_tree.FolderOf(item) };
    return TreeSelection();
}

void CHubFrame::Reselect(const TreeSelection& selection)
{
    HTREEITEM item = nullptr;
    if (selection.connection)
    {
        if (const std::optional<std::size_t> index = FindConnection(m_catalog, *selection.connection))
            item = m_tree.ConnectionItem(*index);
    }
    if (selection.folder)
        item = m_tree.FolderItem(*selection.folder);
    if (!item)
        return;
    m_tree.SelectItem(item);
    m_tree.EnsureVisible(item);
}

std::optional<COLORREF> CHubFrame::TabColorOf(const FolderPath& folder) const
{
    const std::optional<FolderColor> color = InheritedColor(m_catalog.folders, folder);
    return color ? std::optional<COLORREF>(ToColorRef(*color)) : std::nullopt;
}

// A tab whose connection is no longer in the file keeps its colour: its SQLane still runs on it.
void CHubFrame::UpdateTabColors()
{
    for (std::size_t tab = 0; tab < m_hosted.size(); ++tab)
    {
        const std::optional<std::size_t> index = FindConnection(m_catalog, m_hosted[tab]->Key());
        if (index)
            m_tabs.SetTabColor(static_cast<int>(tab), TabColorOf(m_catalog.connections[*index].folder));
    }
}
std::optional<std::size_t> CHubFrame::SelectedConnection() const
{
    return m_tree.ConnectionOf(m_tree.GetSelectedItem());
}

std::optional<std::wstring> CHubFrame::EnvironmentFor(const HubConnection& connection)
{
    OracleClient client;
    const std::wstring name = EffectiveClient(connection.client, m_catalog.folders, connection.folder);
    if (!name.empty())
    {
        const OracleClient* found = FindOracleClient(m_catalog.clients, name);
        if (!found)
        {
            const std::wstring message = L"The Oracle client \"" + name + L"\" of " + LabelOf(connection)
                + L" is not declared in connections.xml.";
            Ask(message, MB_OK | MB_ICONERROR);
            return std::nullopt;
        }
        client = *found;
    }
    return ClientEnvironmentBlock(client, connection.nlsLang);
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
    std::unique_ptr<HostedSQLane> hosted = HostedSQLane::Start(SQLaneCommandLine(executable, reference), *environment, connection,
                                                                 KeyOf(m_catalog, index), error);
    if (!hosted)
    {
        Ask(L"Cannot start \"" + executable + L"\".\n" + error, MB_OK | MB_ICONERROR);
        return;
    }
    const int tab = static_cast<int>(m_hosted.size());
    m_tabs.InsertTab(tab, LabelOf(connection).c_str(), TabColorOf(connection.folder));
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
    const CRect area = m_tabs.PageRect();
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
    WatchCatalog();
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

void CHubFrame::OnMove(int x, int y)
{
    CFrameWnd::OnMove(x, y);
    PlaceHosted();
}

void CHubFrame::OnSetFocus(CWnd* /*oldWnd*/)
{
    if (m_treeShown && m_tree.GetSafeHwnd())
        m_tree.SetFocus();
    else if (m_tabs.GetSafeHwnd())
        m_tabs.SetFocus();
}

void CHubFrame::OnRefresh()
{
    Reload(CurrentSelection(), ReloadCause::User);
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
    const ModalScope modal(m_modal);
    return AfxMessageBox(text.c_str(), type);
}

INT_PTR CHubFrame::RunModal(CDialog& dialog)
{
    const ModalScope modal(m_modal);
    const INT_PTR result = dialog.DoModal();
    if (result == -1)
        AfxMessageBox(L"Windows could not show the dialog.", MB_OK | MB_ICONERROR);
    return result;
}

BOOL CHubFrame::PreTranslateMessage(MSG* message)
{
    if (HandleSearchKey(*message))
        return TRUE;
    // While a folder name or a search is typed, Delete, F2 and Ctrl+N belong to its edit box, not to the menu.
    const bool typing = m_tree.GetEditControl() || message->hwnd == m_search.GetSafeHwnd();
    if (message->message >= WM_KEYFIRST && message->message <= WM_KEYLAST && typing)
        return FALSE;
    return CFrameWnd::PreTranslateMessage(message);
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
    HTREEITEM item = m_tree.GetSelectedItem();
    if (const std::optional<std::size_t> index = m_tree.ConnectionOf(item))
    {
        const HubConnection& connection = m_catalog.connections[*index];
        folder = connection.folder.IsRoot() ? L"(no folder)" : connection.folder.ToString();
        const std::wstring name = EffectiveClient(connection.client, m_catalog.folders, connection.folder);
        client = L"Client: " + (name.empty() ? std::wstring(L"Windows environment") : name)
            + (connection.client.empty() && !name.empty() ? L" (folder)" : L"");
    }
    else if (m_tree.IsFolder(item))
    {
        const FolderPath path = m_tree.FolderOf(item);
        const std::wstring defaultClient = InheritedDefaultClient(m_catalog.folders, path);
        folder = path.ToString();
        client = defaultClient.empty() ? std::wstring() : L"Default client: " + defaultClient;
    }
    else if (m_catalogFile.empty())
        folder = L"No connections.xml: start SQLane once to create it.";
    m_status.SetPaneText(CHubStatusBar::Folder, folder);
    m_status.SetPaneText(CHubStatusBar::Client, client);
    m_status.SetPaneText(CHubStatusBar::Open, std::to_wstring(m_hosted.size()) + L" open");
}

void CHubFrame::UpdateTitle()
{
    const int current = m_tabs.GetCurSel();
    std::wstring title = L"SQLane Hub";
    if (current >= 0 && static_cast<std::size_t>(current) < m_hosted.size())
        title += L" - " + LabelOf(m_hosted[static_cast<std::size_t>(current)]->Connection());
    SetWindowText(title.c_str());
}
