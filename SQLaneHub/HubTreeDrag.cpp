#include "stdafx.h"
#include "HubTreeDrag.h"

#include "HubTree.h"

namespace
{
    constexpr UINT kScrollPeriod = 80;

    // CImageList::DragEnter and DragMove take coordinates relative to the window, not to its client area,
    // and the tree has a client edge.
    CPoint WindowPoint(const CWnd& window, CPoint clientPoint)
    {
        CRect windowRect;
        window.GetWindowRect(windowRect);
        window.ClientToScreen(&clientPoint);
        return CPoint(clientPoint.x - windowRect.left, clientPoint.y - windowRect.top);
    }
}

void HubTreeDrag::Begin(CHubTree& tree, HTREEITEM item, CPoint point)
{
    m_item = item;
    m_folder = nullptr;
    m_overTree = true;
    // Without an image (CreateDragImage refused), the highlighted folder still shows where the item goes.
    m_image.reset(tree.CreateDragImage(item));
    if (m_image)
    {
        // Beside the pointer rather than under it, where it would hide the folder aimed at.
        m_image->BeginDrag(0, CPoint(-16, -4));
        CImageList::DragEnter(&tree, WindowPoint(tree, point));
    }
    tree.SetCapture();
    tree.SetTimer(ScrollTimer, kScrollPeriod, nullptr);
    Move(tree, point);
}

void HubTreeDrag::Move(CHubTree& tree, CPoint point)
{
    if (!IsActive())
        return;
    CRect client;
    tree.GetClientRect(client);
    m_overTree = client.PtInRect(point) != FALSE;
    if (m_image)
        CImageList::DragMove(WindowPoint(tree, point));
    Highlight(tree, m_overTree ? FolderAt(tree, point) : nullptr);
}

HTREEITEM HubTreeDrag::FolderAt(CHubTree& tree, CPoint point) const
{
    HTREEITEM hit = tree.HitTest(point);
    if (!hit)
        return nullptr;
    return tree.IsFolder(hit) ? hit : tree.GetParentItem(hit);
}

void HubTreeDrag::Highlight(CHubTree& tree, HTREEITEM folder)
{
    if (folder == m_folder)
        return;
    m_folder = folder;
    // The drag image is drawn over the tree: left shown while the tree repaints, it would leave a trail.
    if (m_image)
        CImageList::DragShowNolock(FALSE);
    tree.SelectDropTarget(folder);
    tree.UpdateWindow();
    if (m_image)
        CImageList::DragShowNolock(TRUE);
}

void HubTreeDrag::ScrollNearEdge(CHubTree& tree)
{
    if (!IsActive())
        return;
    CPoint point;
    ::GetCursorPos(&point);
    tree.ScreenToClient(&point);
    CRect client;
    tree.GetClientRect(client);
    const int margin = tree.GetItemHeight();
    if (point.x < client.left || point.x >= client.right)
        return;
    const bool up = point.y < client.top + margin;
    if (!up && point.y < client.bottom - margin)
        return;
    if (m_image)
        CImageList::DragShowNolock(FALSE);
    tree.SendMessage(WM_VSCROLL, MAKEWPARAM(up ? SB_LINEUP : SB_LINEDOWN, 0), 0);
    tree.UpdateWindow();
    if (m_image)
        CImageList::DragShowNolock(TRUE);
    Move(tree, point);
}

HubTreeDrop HubTreeDrag::End(CHubTree& tree)
{
    const HubTreeDrop drop = { m_item, m_folder, m_overTree };
    if (!IsActive())
        return drop;
    tree.KillTimer(ScrollTimer);
    if (m_image)
    {
        CImageList::DragLeave(&tree);
        CImageList::EndDrag();
        m_image.reset();
    }
    tree.SelectDropTarget(nullptr);
    m_item = nullptr;
    m_folder = nullptr;
    m_overTree = false;
    return drop;
}
