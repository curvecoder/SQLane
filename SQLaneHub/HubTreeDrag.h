// The drag of an item of the Hub's tree with the mouse: the image of the item follows the mouse, the
// folder the item would go into is highlighted, and the tree scrolls while the mouse is near its top or
// bottom edge.

#pragma once

#include <memory>

class CHubTree;

// Where a dragged item was released.
struct HubTreeDrop {
    HTREEITEM item = nullptr;   // the item dragged; null when no drag was going on
    HTREEITEM folder = nullptr; // the folder item it goes into; null for the root
    bool overTree = false;      // false when released outside the tree, which cancels the drag
};

class HubTreeDrag
{
public:
    bool IsActive() const { return m_item != nullptr; }

    void Begin(CHubTree& tree, HTREEITEM item, CPoint point);
    void Move(CHubTree& tree, CPoint point);
    // Called by the scroll timer of the tree while the drag goes on.
    void ScrollNearEdge(CHubTree& tree);
    // Ends the drag, without releasing the mouse capture, which is the tree's.
    HubTreeDrop End(CHubTree& tree);

    static constexpr UINT_PTR ScrollTimer = 0x4855;

private:
    HTREEITEM FolderAt(CHubTree& tree, CPoint point) const;
    void Highlight(CHubTree& tree, HTREEITEM folder);

    std::unique_ptr<CImageList> m_image;
    HTREEITEM m_item = nullptr;
    HTREEITEM m_folder = nullptr;
    bool m_overTree = false;
};
