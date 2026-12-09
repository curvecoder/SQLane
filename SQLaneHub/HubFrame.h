// The window of SQLane Hub: the tree of the saved connections on the left, a tab per SQLane on the right.

#pragma once

#include "ConnectionsXmlReader.h"
#include "HostedSQLane.h"
#include "HubTabStrip.h"

#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class CHubFrame : public CFrameWnd
{
public:
    CHubFrame() = default;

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
    DECLARE_MESSAGE_MAP()

private:
    int Scaled(int value) const;
    int Ask(const std::wstring& text, UINT type);
    void CreateImages();
    int FolderImage(const ConnectProfiles::FolderSettings* settings);
    void LoadCatalog();
    void FillTree();
    std::optional<std::size_t> SelectedConnection() const;
    void OpenConnection(std::size_t index);
    std::optional<std::wstring> EnvironmentFor(const ConnectProfiles::HubConnection& connection);
    void ShowTab(std::optional<std::size_t> index);
    void PlaceHosted();
    void WatchHosted();
    void UpdateStatus();
    void UpdateTitle();

    CTreeCtrl m_tree;
    CHubTabStrip m_tabs;
    CStatusBar m_status;
    CFont m_font;
    CImageList m_images;
    std::map<COLORREF, int> m_colorImages;
    int m_folderImage = 0;
    int m_connectionImage = 0;

    std::wstring m_catalogFile;
    HubCatalogContent m_catalog;
    std::vector<std::unique_ptr<HostedSQLane>> m_hosted;
    bool m_closing = false;
    bool m_modal = false;
};
