// The window of SQLane Hub: a search box over the tree of the saved connections on the left, a splitter, a
// tab per SQLane on the right. HubFrame.cpp hosts the SQLanes and follows connections.xml;
// HubFrameEditing.cpp holds the commands that change the file; HubFrameLayout.cpp places the panes and
// runs the splitter and the search.

#pragma once

#include "ConnectionsXmlFile.h"
#include "HostedSQLane.h"
#include "HubStatusBar.h"
#include "HubTabStrip.h"
#include "HubTree.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// Posted by the frame to itself once the tree has closed the edit box of a folder name.
constexpr UINT WM_HUB_RENAME_FOLDER = WM_APP + 3;

class CHubFrame : public CFrameWnd
{
public:
    CHubFrame() = default;
    BOOL PreTranslateMessage(MSG* message) override;

protected:
    void RecalcLayout(BOOL notify = TRUE) override;

    afx_msg int OnCreate(LPCREATESTRUCT createStruct);
    afx_msg void OnSetFocus(CWnd* oldWnd);
    afx_msg void OnMove(int x, int y);
    afx_msg void OnTimer(UINT_PTR timerId);
    afx_msg void OnClose();
    afx_msg void OnRefresh();
    afx_msg void OnCloseTab();
    afx_msg void OnUpdateCloseTab(CCmdUI* cmdUI);
    afx_msg void OnAbout();
    afx_msg void OnExit();
    afx_msg void OnTreeOpen(NMHDR* header, LRESULT* result);
    afx_msg void OnTreeSelChanged(NMHDR* header, LRESULT* result);
    afx_msg void OnTabSelChange(NMHDR* header, LRESULT* result);
    afx_msg LRESULT OnCloseTabAt(WPARAM index, LPARAM);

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
    afx_msg BOOL OnSetCursor(CWnd* window, UINT hitTest, UINT message);
    afx_msg void OnLButtonDown(UINT flags, CPoint point);
    afx_msg void OnLButtonDblClk(UINT flags, CPoint point);
    afx_msg void OnMouseMove(UINT flags, CPoint point);
    afx_msg void OnLButtonUp(UINT flags, CPoint point);
    afx_msg void OnCaptureChanged(CWnd* window);
    afx_msg void OnSearchChange();
    afx_msg void OnFind();
    afx_msg void OnSearchFocus();
    afx_msg void OnToggleTree();
    afx_msg void OnUpdateToggleTree(CCmdUI* cmdUI);
    afx_msg void OnMoveTo(UINT id);
    afx_msg BOOL OnEraseBkgnd(CDC* dc);
    DECLARE_MESSAGE_MAP()

private:
    // Set for the time a message box, a dialog or a menu of the Hub is open: their own message loops still
    // run the timer, which must then leave the tabs and the tree as they are.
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
    std::optional<COLORREF> TabColorOf(const ConnectProfiles::FolderPath& folder) const;
    void UpdateTabColors();
    void ShowTab(std::optional<std::size_t> index);
    void PlaceHosted();
    void WatchHosted();
    void UpdateStatus();
    void UpdateTitle();

    void SetUpLayout();
    CRect PaneArea() const;
    std::wstring SearchText() const;
    void FillTree();
    void ClearSearch();
    bool HandleSearchKey(const MSG& message);
    void MoveSplitter(int x);
    void ShowTree(bool shown);
    void AppendMoveTo(CMenu& popup);

    bool ApplyEdit(const ConnectProfiles::CatalogEdit& edit);
    void ShowTreeMenu(CPoint screenPoint);
    void ShowFolderProperties(const ConnectProfiles::FolderPath& folder);
    void ShowConnectionProperties(std::size_t index);
    void MoveConnectionTo(std::size_t index, const ConnectProfiles::FolderPath& target);
    void MoveFolderTo(const ConnectProfiles::FolderPath& folder, const ConnectProfiles::FolderPath& target);

    CEdit m_search;
    CHubTree m_tree;
    CHubTabStrip m_tabs;
    CHubStatusBar m_status;
    CFont m_font;
    CFont m_iconFont;
    int m_searchHeight = 0;
    CRect m_searchBox;         // the rounded box drawn around the search box and its magnifier
    int m_treeWidth = 0;       // at 96 dpi, as stored in the registry
    CRect m_splitter;          // the gap between the tree and the tabs, in client coordinates
    int m_dragOffset = 0;      // where the splitter was grabbed, from its left edge
    bool m_dragging = false;
    bool m_searching = false;  // the search box holds more than blanks
    bool m_treeShown = true;   // View > Connections Pane: hidden, the tabs take the whole width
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
    std::vector<std::unique_ptr<HostedSQLane>> m_hosted;
    bool m_closing = false;
    bool m_modal = false;
};
