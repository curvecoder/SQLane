#include "stdafx.h"
#include "HubFrame.h"

#include "resource.h"
#include "VersionInfo.rh"

#include "ClientEnvironment.h"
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
    constexpr UINT kSearchId = 3;
    constexpr UINT kStatusId = 4;
    constexpr UINT kSessionsId = 5;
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

// Registered when the Hub starts; ON_REGISTERED_MESSAGE reads them through their address, hence not const.
static UINT s_taskbarCreatedMessage = ::RegisterWindowMessageW(L"TaskbarCreated");
static UINT s_showHubMessage = ::RegisterWindowMessageW(kHubShowMessage);

BEGIN_MESSAGE_MAP(CHubFrame, CFrameWnd)
    ON_WM_CREATE()
    ON_WM_SETFOCUS()
    ON_WM_TIMER()
    ON_WM_CLOSE()
    ON_WM_DESTROY()
    ON_WM_HOTKEY()
    ON_MESSAGE(WM_HUB_TRAY, &CHubFrame::OnTrayNotify)
    ON_REGISTERED_MESSAGE(s_taskbarCreatedMessage, &CHubFrame::OnTaskbarCreated)
    ON_REGISTERED_MESSAGE(s_showHubMessage, &CHubFrame::OnShowHub)
    ON_COMMAND(ID_HUB_SHOW, &CHubFrame::OnShowHubCommand)
    ON_COMMAND(ID_HUB_SWITCH, &CHubFrame::OnSwitchSession)
    ON_COMMAND(ID_HUB_REFRESH, &CHubFrame::OnRefresh)
    ON_COMMAND(ID_APP_ABOUT, &CHubFrame::OnAbout)
    ON_COMMAND(ID_APP_EXIT, &CHubFrame::OnExit)
    ON_NOTIFY(NM_DBLCLK, kTreeId, &CHubFrame::OnTreeOpen)
    ON_NOTIFY(NM_RETURN, kTreeId, &CHubFrame::OnTreeOpen)
    ON_NOTIFY(TVN_SELCHANGED, kTreeId, &CHubFrame::OnTreeSelChanged)
    ON_NOTIFY(NM_DBLCLK, kSessionsId, &CHubFrame::OnSessionOpen)
    ON_NOTIFY(NM_RETURN, kSessionsId, &CHubFrame::OnSessionOpen)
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
    ON_EN_CHANGE(kSearchId, &CHubFrame::OnSearchChange)
    ON_EN_SETFOCUS(kSearchId, &CHubFrame::OnSearchFocus)
    ON_EN_KILLFOCUS(kSearchId, &CHubFrame::OnSearchFocus)
    ON_WM_ERASEBKGND()
    ON_COMMAND(ID_HUB_FIND, &CHubFrame::OnFind)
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
        || !m_sessions.Create(this, kSessionsId, m_font)
        || !m_status.Create(this, kStatusId, m_font)
        || !m_treeVerticalBar.Create(m_tree, SB_VERT)
        || !m_treeHorizontalBar.Create(m_tree, SB_HORZ)
        || !m_sessionsBar.Create(m_sessions, SB_VERT))
        return -1;
    ::SetWindowTheme(m_tree.m_hWnd, L"Explorer", nullptr);
    SetUpLayout();
    m_tree.SetFont(&m_font);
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
    StartBackground();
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
    const HubConnection connection = m_catalog.connections[index];
    const ProfileReference reference = ProfileReference::Of(connection.signature);
    const auto open = std::find_if(m_started.begin(), m_started.end(),
        [&reference](const auto& started) { return reference.Matches(started->Connection().signature); });
    if (open != m_started.end())
    {
        const StartedSQLane* existing = open->get();
        const std::wstring question = LabelOf(connection) + L" is already open.\n\nOpen another SQLane on it? No brings the open one to the foreground.";
        if (Ask(question, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
        {
            // Looked up again: the SQLane may have gone while the question was shown.
            const auto still = std::find_if(m_started.begin(), m_started.end(), [existing](const auto& started) { return started.get() == existing; });
            if (still != m_started.end())
                ActivateSQLane((*still)->ProcessId());
            return;
        }
    }
    const std::wstring executable = ModuleFolder() + L"\\SQLane.exe";
    const std::optional<std::wstring> environment = EnvironmentFor(connection);
    if (!environment)
        return;
    std::wstring error;
    std::unique_ptr<StartedSQLane> started = StartedSQLane::Start(SQLaneCommandLine(executable, reference), *environment, connection,
                                                                  KeyOf(m_catalog, index), error);
    if (!started)
    {
        Ask(L"Cannot start \"" + executable + L"\".\n" + error, MB_OK | MB_ICONERROR);
        return;
    }
    m_started.push_back(std::move(started));
    UpdateStatus();
}

// The open sessions, read again at each tick: a SQLane started, closed, connected elsewhere, or started
// without the Hub, shows in the list within a quarter of a second.
void CHubFrame::WatchStarted()
{
    m_started.erase(std::remove_if(m_started.begin(), m_started.end(), [](const auto& started) { return started->HasExited(); }),
                    m_started.end());
    std::vector<StartedSession> started;
    started.reserve(m_started.size());
    for (const auto& sqlane : m_started)
    {
        // The folder as connections.xml has it now: the connection may have been moved since it was opened.
        const std::optional<std::size_t> index = FindConnection(m_catalog, sqlane->Key());
        const FolderPath& folder = index ? m_catalog.connections[*index].folder : sqlane->Connection().folder;
        started.push_back(StartedSession{ sqlane->ProcessId(), LabelOf(sqlane->Connection()), InheritedColor(m_catalog.folders, folder) });
    }
    const std::vector<SessionRow> rows = SessionRows(FindSQLaneWindows(), started);
    m_sessions.Show(rows);
    m_sessionRows = rows;
    if (rows.size() == m_sessionCount)
        return;
    m_sessionCount = rows.size();
    UpdateStatus();
    InvalidateRect(m_sessionsTitle);
}

void CHubFrame::OnSessionOpen(NMHDR* /*header*/, LRESULT* result)
{
    *result = 0;
    if (const std::optional<DWORD> process = m_sessions.SelectedProcess())
        ActivateSQLane(*process);
}

void CHubFrame::OnTimer(UINT_PTR timerId)
{
    if (timerId != kWatchTimer)
    {
        CFrameWnd::OnTimer(timerId);
        return;
    }
    // While one of the Hub's message boxes is open, its own message loop still runs this timer; the tree
    // must stay as the code that opened the box left it.
    if (m_modal)
        return;
    WatchStarted();
    WatchCatalog();
}

void CHubFrame::OnExit()
{
    m_exiting = true;
    PostMessage(WM_CLOSE);
}

void CHubFrame::OnSetFocus(CWnd* /*oldWnd*/)
{
    if (m_tree.GetSafeHwnd())
        m_tree.SetFocus();
}

void CHubFrame::OnRefresh()
{
    Reload(CurrentSelection(), ReloadCause::User);
}

void CHubFrame::OnAbout()
{
    Ask(L"SQLane Hub " _CRT_WIDE(SQLTOOLS_VERSION_STR) L"\n\nStarts SQLane on the saved connections, each in its own window.", MB_OK | MB_ICONINFORMATION);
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
    m_status.SetPaneText(CHubStatusBar::Open, std::to_wstring(m_sessionCount) + L" open");
}

