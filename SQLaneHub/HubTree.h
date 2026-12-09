// The tree of the Hub: the folders of connections.xml, then their connections. A folder item holds no data
// and is named by the labels that lead to it; a connection item holds the index of its connection in the
// catalog shown, plus one. An item dragged and released over the tree sends WM_HUB_TREE_DROP to the parent.

#pragma once

#include "HubTreeDrag.h"

#include "Controls/FolderTreeImages.h"

#include "ConnectData/HubCatalogEdits.h"

#include <cstddef>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

// wParam: the item dragged; lParam: the folder item it was released on, or null for the root.
constexpr UINT WM_HUB_TREE_DROP = WM_APP + 2;

class CHubTree : public CTreeCtrl
{
public:
    void CreateImages();
    // Shows the connections of `catalog` that `search` finds (all of them when it is blank), every folder
    // expanded but those of `collapsed`.
    void Fill(const ConnectProfiles::HubCatalog& catalog, const std::vector<ConnectProfiles::FolderPath>& collapsed,
              std::wstring_view search);

    std::optional<std::size_t> ConnectionOf(HTREEITEM item) const;
    bool IsFolder(HTREEITEM item) const;
    // The folder of a folder item, the folder holding a connection item, the root for no item.
    ConnectProfiles::FolderPath FolderOf(HTREEITEM item) const;
    HTREEITEM ConnectionItem(std::size_t index) const;
    HTREEITEM FolderItem(const ConnectProfiles::FolderPath& folder) const;
    // The first connection shown from the top, its folders being expanded; null when none is.
    HTREEITEM FirstVisibleConnection() const;
    std::vector<ConnectProfiles::FolderPath> CollapsedFolders() const;

    // While the user drags an item or edits a label, the tree must not be filled again.
    bool IsBusy() const;

protected:
    afx_msg void OnBeginDrag(NMHDR* header, LRESULT* result);
    afx_msg void OnMouseMove(UINT flags, CPoint point);
    afx_msg void OnLButtonUp(UINT flags, CPoint point);
    afx_msg void OnKeyDown(UINT key, UINT repeat, UINT flags);
    afx_msg void OnCaptureChanged(CWnd* window);
    afx_msg void OnTimer(UINT_PTR timerId);
    DECLARE_MESSAGE_MAP()

private:
    int FolderImage(const ConnectProfiles::FolderSettings* settings);
    HTREEITEM FindItem(const std::function<bool(HTREEITEM)>& matches) const;
    void CancelDrag();

    FolderTreeImages m_images;
    int m_connectionImage = 0;
    std::size_t m_connectionCount = 0;
    HubTreeDrag m_drag;
};
