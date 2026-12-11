// The window of SQLane Hub: a search box over the tree of the saved connections, and the open sessions under
// it. Each connection opened starts a SQLane in its own window. HubFrame.cpp starts the SQLanes and follows connections.xml;
// HubFrameEditing.cpp holds the commands that change the file; HubFrameLayout.cpp places the panes and
// runs the search.

#pragma once

#include "ConnectionsXmlFile.h"
#include "HubScrollBar.h"
#include "HubSessionList.h"
#include "HubStatusBar.h"
#include "HubSwitcher.h"
#include "HubTree.h"
#include "StartedSQLane.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// Posted by the frame to itself once the tree has closed the edit box of a folder name.
constexpr UINT WM_HUB_RENAME_FOLDER = WM_APP + 3;
// Sent by the icon of the Hub in the notification area.
constexpr UINT WM_HUB_TRAY = WM_APP + 4;
// The property that marks the frame of a running Hub, and the registered message a second Hub posts to it so
// that it shows itself, rather than run beside it.
constexpr const wchar_t* kHubFrameProperty = L"SQLaneHub.Frame";
constexpr const wchar_t* kHubShowMessage = L"SQLaneHub.Show";

class CHubFrame : public CFrameWnd
{
public:
    CHubFrame() = default;
    BOOL PreTranslateMessage(MSG* message) override;

protected:
    void RecalcLayout(BOOL notify = TRUE) override;

    afx_msg int OnCreate(LPCREATESTRUCT createStruct);
    afx_msg void OnSetFocus(CWnd* oldWnd);
    afx_msg void OnTimer(UINT_PTR timerId);
    afx_msg void OnRefresh();
    afx_msg void OnAbout();
    afx_msg void OnExit();
    afx_msg void OnClose();
    afx_msg void OnDestroy();
    afx_msg void OnHotKey(UINT id, UINT modifiers, UINT key);
    afx_msg LRESULT OnTrayNotify(WPARAM, LPARAM event);
    afx_msg LRESULT OnTaskbarCreated(WPARAM, LPARAM);
    afx_msg LRESULT OnShowHub(WPARAM, LPARAM);
    afx_msg void OnShowHubCommand();
    afx_msg void OnSwitchSession();
    afx_msg void OnTreeOpen(NMHDR* header, LRESULT* result);
    afx_msg void OnTreeSelChanged(NMHDR* header, LRESULT* result);
    afx_msg void OnSessionOpen(NMHDR* header, LRESULT* result);

    afx_msg void OnOpen();
    afx_msg void OnUpdateOpen(CCmdUI* cmdUI);
    afx_msg void OnNewFolder();
    afx_msg void OnUpdateNewFolder(CCmdUI* cmdUI);
    afx_msg void OnRename();
    afx_msg void OnDeleteFolder();
    afx_msg void OnUpdateFolderCommand(CCmdUI* cmdUI);
    afx_msg void OnProperties();
    afx_msg void OnUpdateProperties(CCmdUI* cmdUI);
    afx_msg void OnOracleClients();
    afx_msg void OnContextMenu(CWnd* window, CPoint point);
    afx_msg void OnTreeRightClick(NMHDR* header, LRESULT* result);
    afx_msg void OnTreeBeginLabelEdit(NMHDR* header, LRESULT* result);
    afx_msg void OnTreeEndLabelEdit(NMHDR* header, LRESULT* result);
    afx_msg LRESULT OnTreeDrop(WPARAM item, LPARAM folder);
    afx_msg LRESULT OnRenameFolder(WPARAM, LPARAM);
    afx_msg void OnSearchChange();
    afx_msg void OnFind();
    afx_msg void OnSearchFocus();
    afx_msg void OnMoveTo(UINT id);
    afx_msg BOOL OnEraseBkgnd(CDC* dc);
    DECLARE_MESSAGE_MAP()

private:
    // Set for the time a message box, a dialog or a menu of the Hub is open: their own message loops still
    // run the timer, which must then leave the tree as it is.
    class ModalScope
    {
    public:
        explicit ModalScope(bool& modal) : m_modal(modal), m_previous(modal) { m_modal = true; }
        ~ModalScope() { m_modal = m_previous; }
        ModalScope(const ModalScope&) = delete;
        ModalScope& operator=(const ModalScope&) = delete;

    private:
        bool& m_modal;
        bool m_previous;
    };

    // What is selected in the tree, found again once the tree is filled anew.
    struct TreeSelection {
        std::optional<ConnectProfiles::ConnectionKey> connection;
        std::optional<ConnectProfiles::FolderPath> folder;
    };

    // A folder renamed in the tree, applied once the tree has closed its edit box.
    struct PendingRename {
        ConnectProfiles::FolderPath folder;
        std::wstring name;
    };

    int Scaled(int value) const;
    int Ask(const std::wstring& text, UINT type);
    INT_PTR RunModal(CDialog& dialog);
    enum class ReloadCause { User, Watch };
    void Reload(const TreeSelection& selection, ReloadCause cause);
    void WatchCatalog();
    TreeSelection CurrentSelection() const;
    void Reselect(const TreeSelection& selection);
    std::optional<std::size_t> SelectedConnection() const;
    void OpenConnection(std::size_t index);
    std::optional<std::wstring> EnvironmentFor(const ConnectProfiles::HubConnection& connection);
    void WatchStarted();
    void StartBackground();
    void AddTrayIcon();
    void ShowHub();
    void UpdateStatus();

    void SetUpLayout();
    CRect PaneArea() const;
    std::wstring SearchText() const;
    void FillTree();
    void ClearSearch();
    bool HandleSearchKey(const MSG& message);
    void AppendMoveTo(CMenu& popup);

    bool ApplyEdit(const ConnectProfiles::CatalogEdit& edit);
    void ShowTreeMenu(CPoint screenPoint);
    void ShowFolderProperties(const ConnectProfiles::FolderPath& folder);
    void ShowConnectionProperties(std::size_t index);
    void MoveConnectionTo(std::size_t index, const ConnectProfiles::FolderPath& target);
    void MoveFolderTo(const ConnectProfiles::FolderPath& folder, const ConnectProfiles::FolderPath& target);

    CEdit m_search;
    CHubTree m_tree;
    CHubSessionList m_sessions;
    CHubStatusBar m_status;
    // Created after the panes they cover, so that they lie above them.
    CHubScrollBar m_treeVerticalBar;
    CHubScrollBar m_treeHorizontalBar;
    CHubScrollBar m_sessionsBar;
    CFont m_font;
    CFont m_iconFont;
    int m_searchHeight = 0;
    CRect m_searchBox;         // the rounded box drawn around the search box and its magnifier
    CRect m_sessionsTitle;     // where "Open sessions" is written, above their list
    std::size_t m_sessionCount = 0;
    std::vector<ConnectProfiles::SessionRow> m_sessionRows;
    CHubSwitcher m_switcher;
    bool m_hotKey = false;      // the global shortcut is registered: another program may hold it
    bool m_exiting = false;     // File > Exit: closing the window ends the Hub instead of hiding it
    bool m_toldHidden = false;  // the balloon of the first hiding was shown
    bool m_searching = false;  // the search box holds more than blanks
    // What the Move To submenu last opened acts on, and the folder of each of its commands.
    TreeSelection m_moveSource;
    std::vector<ConnectProfiles::FolderPath> m_moveTargets;
    // The folders the user collapsed, kept while a search shows every folder it keeps expanded.
    std::vector<ConnectProfiles::FolderPath> m_collapsed;

    std::wstring m_catalogFile;
    std::optional<ULONGLONG> m_catalogTime; // when the file was last written, as last read
    bool m_catalogUnread = false;           // the last reading failed: the watch reads the file again
    unsigned m_watchTicks = 0;
    ConnectProfiles::HubCatalog m_catalog;
    std::optional<PendingRename> m_pendingRename;
    std::vector<std::unique_ptr<StartedSQLane>> m_started;
    bool m_modal = false;
};
