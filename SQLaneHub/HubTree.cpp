#include "stdafx.h"
#include "HubTree.h"

#include "FolderColorRef.h"
#include "resource.h"

#include <shellapi.h>

#include <algorithm>
#include <string>

using namespace ConnectProfiles;

namespace
{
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
        // Out of GDI resources, the folder keeps the plain image rather than a blank one.
        if (!folder)
            return nullptr;
        HBITMAP bitmap = ::CreateDIBSection(nullptr, &format, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!bitmap)
            return nullptr;
        HDC dc = ::CreateCompatibleDC(nullptr);
        if (!dc)
        {
            ::DeleteObject(bitmap);
            return nullptr;
        }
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

BEGIN_MESSAGE_MAP(CHubTree, CTreeCtrl)
    ON_NOTIFY_REFLECT(TVN_BEGINDRAG, &CHubTree::OnBeginDrag)
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONUP()
    ON_WM_KEYDOWN()
    ON_WM_CAPTURECHANGED()
    ON_WM_TIMER()
END_MESSAGE_MAP()

void CHubTree::CreateImages()
{
    const int size = ::GetSystemMetricsForDpi(SM_CXSMICON, ::GetDpiForWindow(m_hWnd));
    m_images.Create(size, size, ILC_COLOR32, 4, 4);
    HICON folder = StockIcon(SIID_FOLDER);
    m_folderImage = m_images.Add(folder);
    ::DestroyIcon(folder);
    HICON sqlane = static_cast<HICON>(::LoadImageW(AfxGetResourceHandle(), MAKEINTRESOURCEW(IDR_MAINFRAME), IMAGE_ICON, size, size, 0));
    m_connectionImage = m_images.Add(sqlane);
    ::DestroyIcon(sqlane);
    SetImageList(&m_images, TVSIL_NORMAL);
}

int CHubTree::FolderImage(const FolderSettings* settings)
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
    if (folder)
        ::DestroyIcon(folder);
    if (!bitmap)
        return m_folderImage;
    const int added = ::ImageList_Add(m_images.m_hImageList, bitmap, nullptr);
    ::DeleteObject(bitmap);
    const int image = added < 0 ? m_folderImage : added;
    m_colorImages.emplace(color, image);
    return image;
}

void CHubTree::Fill(const HubCatalog& catalog, const std::vector<FolderPath>& collapsed)
{
    SetRedraw(FALSE);
    // DeleteAllItems notifies the selection change, and the parent then asks about an item whose index
    // may not be in `catalog`: no item names a connection until the tree is filled anew.
    m_connectionCount = 0;
    DeleteAllItems();
    m_connectionCount = catalog.connections.size();
    const FolderNode root = BuildHubTree(catalog.folders, catalog.connections);
    struct Pending { const FolderNode* node; HTREEITEM item; };
    // A list of the folders still to fill rather than a recursion; each parent gets its subfolders, then
    // its connections, in the order of the tree.
    std::vector<Pending> pending = { { &root, TVI_ROOT } };
    std::vector<Pending> folders;
    const UINT mask = TVIF_TEXT | TVIF_IMAGE | TVIF_SELECTEDIMAGE | TVIF_PARAM;
    while (!pending.empty())
    {
        const Pending current = pending.back();
        pending.pop_back();
        for (const FolderNode& folder : current.node->folders)
        {
            const auto settings = std::find_if(catalog.folders.begin(), catalog.folders.end(),
                [&folder](const FolderSettings& declared) { return declared.path == folder.path; });
            const int image = FolderImage(settings == catalog.folders.end() ? nullptr : &*settings);
            HTREEITEM item = InsertItem(mask, folder.path.Names().back().c_str(), image, image, 0, 0, 0, current.item, TVI_LAST);
            folders.push_back({ &folder, item });
            pending.push_back({ &folder, item });
        }
        for (const std::size_t index : current.node->connections)
            InsertItem(mask, LabelOf(catalog.connections[index]).c_str(), m_connectionImage, m_connectionImage,
                       0, 0, static_cast<LPARAM>(index + 1), current.item, TVI_LAST);
    }
    for (const Pending& folder : folders)
        if (std::find(collapsed.begin(), collapsed.end(), folder.node->path) == collapsed.end())
            Expand(folder.item, TVE_EXPAND);
    SetRedraw(TRUE);
    Invalidate();
}

std::optional<std::size_t> CHubTree::ConnectionOf(HTREEITEM item) const
{
    const DWORD_PTR data = item ? GetItemData(item) : 0;
    if (data == 0 || data > m_connectionCount)
        return std::nullopt;
    return static_cast<std::size_t>(data - 1);
}

bool CHubTree::IsFolder(HTREEITEM item) const
{
    return item && GetItemData(item) == 0;
}

FolderPath CHubTree::FolderOf(HTREEITEM item) const
{
    std::vector<std::wstring> names;
    for (HTREEITEM folder = item && !IsFolder(item) ? GetParentItem(item) : item; folder; folder = GetParentItem(folder))
        names.emplace_back(GetItemText(folder));
    FolderPath path;
    for (auto name = names.rbegin(); name != names.rend(); ++name)
        if (const std::optional<FolderPath> child = path.Child(*name))
            path = *child;
    return path;
}

HTREEITEM CHubTree::FindItem(const std::function<bool(HTREEITEM)>& matches) const
{
    std::vector<HTREEITEM> pending;
    for (HTREEITEM item = GetRootItem(); item; item = GetNextSiblingItem(item))
        pending.push_back(item);
    while (!pending.empty())
    {
        HTREEITEM item = pending.back();
        pending.pop_back();
        if (matches(item))
            return item;
        for (HTREEITEM child = GetChildItem(item); child; child = GetNextSiblingItem(child))
            pending.push_back(child);
    }
    return nullptr;
}

HTREEITEM CHubTree::ConnectionItem(std::size_t index) const
{
    return FindItem([this, index](HTREEITEM item) { return ConnectionOf(item) == index; });
}

HTREEITEM CHubTree::FolderItem(const FolderPath& folder) const
{
    if (folder.IsRoot())
        return nullptr;
    return FindItem([this, &folder](HTREEITEM item) { return IsFolder(item) && FolderOf(item) == folder; });
}

std::vector<FolderPath> CHubTree::CollapsedFolders() const
{
    std::vector<FolderPath> collapsed;
    FindItem([this, &collapsed](HTREEITEM item) {
        if (IsFolder(item) && ItemHasChildren(item) && (GetItemState(item, TVIS_EXPANDED) & TVIS_EXPANDED) == 0)
            collapsed.push_back(FolderOf(item));
        return false;
    });
    return collapsed;
}

bool CHubTree::IsBusy() const
{
    return m_drag.IsActive() || GetEditControl() != nullptr;
}

void CHubTree::OnBeginDrag(NMHDR* header, LRESULT* result)
{
    *result = 0;
    const auto* info = reinterpret_cast<const NMTREEVIEW*>(header);
    m_drag.Begin(*this, info->itemNew.hItem, info->ptDrag);
}

void CHubTree::OnMouseMove(UINT flags, CPoint point)
{
    if (!m_drag.IsActive())
    {
        CTreeCtrl::OnMouseMove(flags, point);
        return;
    }
    m_drag.Move(*this, point);
}

void CHubTree::OnLButtonUp(UINT flags, CPoint point)
{
    if (!m_drag.IsActive())
    {
        CTreeCtrl::OnLButtonUp(flags, point);
        return;
    }
    m_drag.Move(*this, point);
    const HubTreeDrop drop = m_drag.End(*this);
    ::ReleaseCapture();
    // Sent, not posted: the items named must still exist when the parent handles the drop.
    if (drop.overTree)
        GetParent()->SendMessage(WM_HUB_TREE_DROP, reinterpret_cast<WPARAM>(drop.item), reinterpret_cast<LPARAM>(drop.folder));
}

void CHubTree::OnKeyDown(UINT key, UINT repeat, UINT flags)
{
    if (!m_drag.IsActive())
    {
        CTreeCtrl::OnKeyDown(key, repeat, flags);
        return;
    }
    // Moving the selection with the keyboard during a drag would only confuse what is dragged where.
    if (key == VK_ESCAPE)
        CancelDrag();
}

void CHubTree::CancelDrag()
{
    m_drag.End(*this);
    if (GetCapture() == this)
        ::ReleaseCapture();
}

void CHubTree::OnCaptureChanged(CWnd* window)
{
    // Another window took the mouse (a message box, Alt+Tab): the drag cannot end with a drop any more.
    if (m_drag.IsActive())
        m_drag.End(*this);
    CTreeCtrl::OnCaptureChanged(window);
}

void CHubTree::OnTimer(UINT_PTR timerId)
{
    if (timerId != HubTreeDrag::ScrollTimer)
    {
        CTreeCtrl::OnTimer(timerId);
        return;
    }
    m_drag.ScrollNearEdge(*this);
}
