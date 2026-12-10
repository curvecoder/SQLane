// The commands of SQLane Hub that change connections.xml: the folders created, renamed, moved and deleted
// in the tree, the properties of a folder or of a connection, the list of the Oracle clients.

#include "stdafx.h"
#include "HubFrame.h"

#include "ConnectionPropertiesDlg.h"
#include "FolderPropertiesDlg.h"
#include "OracleClientsDlg.h"
#include "resource.h"

#include <algorithm>
#include <functional>
#include <utility>

using namespace ConnectProfiles;

namespace
{
    constexpr wchar_t kNewFolderName[] = L"New Folder";

    // "New Folder", else "New Folder (2)", "New Folder (3)"...: the first free in `parent`.
    std::wstring FreeFolderName(const HubCatalog& catalog, const FolderPath& parent)
    {
        std::wstring name = kNewFolderName;
        for (int number = 2;; ++number)
        {
            const std::optional<FolderPath> child = parent.Child(name);
            if (!child || !FolderExists(catalog, *child))
                return name;
            name = std::wstring(kNewFolderName) + L" (" + std::to_wstring(number) + L")";
        }
    }

    // The edit of a connection named by its key: its index in the catalog shown may not be its index in
    // the file read anew, SQLane having added or removed connections meanwhile.
    CatalogEdit OnConnection(const ConnectionKey& key, std::function<EditRefusal(HubCatalog&, std::size_t)> edit)
    {
        return [key, edit = std::move(edit)](HubCatalog& catalog) -> EditRefusal {
            const std::optional<std::size_t> index = FindConnection(catalog, key);
            if (!index)
                return std::wstring(L"The connection is no longer in connections.xml.");
            return edit(catalog, *index);
        };
    }
}

bool CHubFrame::ApplyEdit(const CatalogEdit& edit)
{
    if (!m_catalogTime)
    {
        Ask(L"SQLane has not saved any connection yet: there is no connections.xml to change.", MB_OK | MB_ICONEXCLAMATION);
        return false;
    }
    const EditOutcome outcome = ApplyToConnectionsXml(m_catalogFile, edit);
    if (outcome.status != EditStatus::Applied)
    {
        Ask(outcome.message, MB_OK | (outcome.status == EditStatus::Refused ? MB_ICONEXCLAMATION : MB_ICONERROR));
        return false;
    }
    Reload(CurrentSelection(), ReloadCause::User);
    return true;
}

void CHubFrame::OnOpen()
{
    if (const std::optional<std::size_t> connection = SelectedConnection())
        OpenConnection(*connection);
}

void CHubFrame::OnUpdateOpen(CCmdUI* cmdUI)
{
    cmdUI->Enable(SelectedConnection().has_value());
}

void CHubFrame::OnNewFolder()
{
    // An empty folder matches no search: the tree must show every folder for its name to be typed.
    ClearSearch();
    const FolderPath parent = m_tree.FolderOf(m_tree.GetSelectedItem());
    std::optional<FolderPath> created;
    const bool applied = ApplyEdit([&parent, &created](HubCatalog& catalog) {
        const std::wstring name = FreeFolderName(catalog, parent);
        created = parent.Child(name);
        return CreateFolder(catalog, parent, name);
    });
    if (!applied || !created)
        return;
    Reselect({ std::nullopt, created });
    HTREEITEM item = m_tree.FolderItem(*created);
    if (!item)
        return;
    m_tree.SetFocus();
    m_tree.EditLabel(item);
}

void CHubFrame::OnUpdateNewFolder(CCmdUI* cmdUI)
{
    cmdUI->Enable(m_catalogTime.has_value());
}

void CHubFrame::OnRename()
{
    HTREEITEM item = m_tree.GetSelectedItem();
    if (!m_tree.IsFolder(item))
        return;
    m_tree.SetFocus();
    m_tree.EditLabel(item);
}

void CHubFrame::OnDeleteFolder()
{
    HTREEITEM item = m_tree.GetSelectedItem();
    if (!m_tree.IsFolder(item))
        return;
    const FolderPath folder = m_tree.FolderOf(item);
    const std::wstring question = L"Delete the folder \"" + folder.ToString()
        + L"\"?\n\nIts connections and subfolders move one level up; no connection is deleted.";
    if (Ask(question, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
        return;
    if (ApplyEdit([&folder](HubCatalog& catalog) { return DeleteFolder(catalog, folder); }))
        Reselect({ std::nullopt, folder.Parent() });
}

void CHubFrame::OnUpdateFolderCommand(CCmdUI* cmdUI)
{
    cmdUI->Enable(m_tree.IsFolder(m_tree.GetSelectedItem()));
}

void CHubFrame::OnProperties()
{
    HTREEITEM item = m_tree.GetSelectedItem();
    if (const std::optional<std::size_t> index = m_tree.ConnectionOf(item))
    {
        ShowConnectionProperties(*index);
        return;
    }
    if (m_tree.IsFolder(item))
        ShowFolderProperties(m_tree.FolderOf(item));
}

void CHubFrame::OnUpdateProperties(CCmdUI* cmdUI)
{
    cmdUI->Enable(m_tree.GetSelectedItem() != nullptr);
}

void CHubFrame::ShowFolderProperties(const FolderPath& folder)
{
    FolderLook look;
    const auto declared = std::find_if(m_catalog.folders.begin(), m_catalog.folders.end(),
        [&folder](const FolderSettings& settings) { return settings.path == folder; });
    if (declared != m_catalog.folders.end())
        look = FolderLook{ declared->color, declared->defaultClient };
    const auto apply = [this, &folder](const std::wstring& name, const FolderLook& changed) {
        const std::optional<FolderPath> renamed = folder.Parent().Child(name);
        // One edit, so that a refused look leaves the name as it was too.
        const bool applied = ApplyEdit([&folder, &name, &changed, &renamed](HubCatalog& catalog) -> EditRefusal {
            if (EditRefusal refusal = RenameFolder(catalog, folder, name))
                return refusal;
            if (!renamed)
                return std::wstring(L"A folder name cannot be empty or hold a '/'.");
            return SetFolderLook(catalog, *renamed, changed);
        });
        if (applied)
            Reselect({ std::nullopt, renamed });
        return applied;
    };
    CFolderPropertiesDlg dialog(this, folder.Names().back(), look, InheritedColor(m_catalog.folders, folder.Parent()),
                                m_catalog.clients, apply);
    RunModal(dialog);
}

void CHubFrame::ShowConnectionProperties(std::size_t index)
{
    const ConnectionKey key = KeyOf(m_catalog, index);
    const auto apply = [this, &key](const ConnectionClient& setting, const FolderPath& folder) {
        // One edit, so that a refused move leaves the client as it was too. The client is set first: a
        // connection left without one then takes the default client of its new folder, as when dragged.
        const bool applied = ApplyEdit(OnConnection(key, [&setting, &folder](HubCatalog& catalog, std::size_t found) -> EditRefusal {
            if (EditRefusal refusal = SetConnectionClient(catalog, found, setting))
                return refusal;
            return MoveConnection(catalog, found, folder);
        }));
        if (applied)
            Reselect({ key, std::nullopt });
        return applied;
    };
    CConnectionPropertiesDlg dialog(this, m_catalog.connections[index], ShownFolders(m_catalog), m_catalog.clients, apply);
    RunModal(dialog);
}

void CHubFrame::OnOracleClients()
{
    const auto apply = [this](const std::vector<OracleClientChange>& changes) {
        return ApplyEdit([&changes](HubCatalog& catalog) { return ReplayClientChanges(catalog, changes); });
    };
    COracleClientsDlg dialog(this, m_catalog, apply);
    RunModal(dialog);
}

void CHubFrame::ShowTreeMenu(CPoint screenPoint)
{
    CMenu menu;
    // The menu is a resource of the Hub itself: missing, the Hub was built wrong and shows no menu.
    if (!menu.LoadMenu(IDR_TREE_MENU))
        return;
    CMenu* popup = menu.GetSubMenu(0);
    if (!popup)
        return;
    popup->SetDefaultItem(ID_HUB_OPEN);
    AppendMoveTo(*popup);
    const ModalScope modal(m_modal);
    // The command chosen is posted, so it runs once the menu is closed, outside the modal scope.
    popup->TrackPopupMenu(TPM_LEFTALIGN | TPM_RIGHTBUTTON, screenPoint.x, screenPoint.y, this);
}

// Move To lists every folder, also those a search hides, where dragging cannot reach them. It is put before
// the last separator, above Properties.
void CHubFrame::AppendMoveTo(CMenu& popup)
{
    m_moveTargets.clear();
    HTREEITEM item = m_tree.GetSelectedItem();
    std::vector<MoveTarget> targets;
    if (const std::optional<std::size_t> index = m_tree.ConnectionOf(item))
    {
        m_moveSource = { KeyOf(m_catalog, *index), std::nullopt };
        targets = ConnectionMoveTargets(m_catalog, m_catalog.connections[*index].folder);
    }
    else if (m_tree.IsFolder(item) && !m_tree.FolderOf(item).IsRoot())
    {
        m_moveSource = { std::nullopt, m_tree.FolderOf(item) };
        targets = FolderMoveTargets(m_catalog, m_tree.FolderOf(item));
    }
    if (targets.empty())
        return;
    CMenu folders;
    folders.CreatePopupMenu();
    const std::size_t room = ID_HUB_MOVE_TO_LAST - ID_HUB_MOVE_TO_FIRST + 1;
    for (std::size_t index = 0; index < targets.size() && index < room; ++index)
    {
        const FolderPath& folder = targets[index].folder;
        std::wstring label = folder.IsRoot() ? std::wstring(L"(no folder)") : folder.ToString();
        // A '&' in a folder name would otherwise underline the next letter.
        for (std::size_t at = label.find(L'&'); at != std::wstring::npos; at = label.find(L'&', at + 2))
            label.insert(at, 1, L'&');
        const UINT flags = MF_STRING | (targets[index].current ? MF_CHECKED | MF_GRAYED : 0);
        folders.AppendMenu(flags, ID_HUB_MOVE_TO_FIRST + static_cast<UINT>(index), label.c_str());
        m_moveTargets.push_back(folder);
    }
    const int position = popup.GetMenuItemCount() - 2;
    popup.InsertMenu(position, MF_BYPOSITION | MF_POPUP | MF_STRING, reinterpret_cast<UINT_PTR>(folders.Detach()), L"&Move To");
}

void CHubFrame::OnMoveTo(UINT id)
{
    const std::size_t index = id - ID_HUB_MOVE_TO_FIRST;
    if (index >= m_moveTargets.size())
        return;
    const FolderPath target = m_moveTargets[index];
    if (m_moveSource.connection)
    {
        // Found again by its key: the catalog may have been read anew since the menu opened.
        if (const std::optional<std::size_t> connection = FindConnection(m_catalog, *m_moveSource.connection))
            MoveConnectionTo(*connection, target);
    }
    else if (m_moveSource.folder)
        MoveFolderTo(*m_moveSource.folder, target);
}

void CHubFrame::OnTreeRightClick(NMHDR* /*header*/, LRESULT* result)
{
    // The menu acts on the item under the mouse, or on the root under no item.
    *result = 1;
    CPoint point;
    ::GetCursorPos(&point);
    CPoint client = point;
    m_tree.ScreenToClient(&client);
    m_tree.SelectItem(m_tree.HitTest(client));
    ShowTreeMenu(point);
}

void CHubFrame::OnContextMenu(CWnd* window, CPoint point)
{
    if (window != &m_tree)
    {
        CFrameWnd::OnContextMenu(window, point);
        return;
    }
    // From the keyboard (Shift+F10, the menu key) the point is (-1, -1): the menu opens under the selection.
    if (point.x == -1 && point.y == -1)
    {
        CRect area(0, 0, 0, 0);
        if (HTREEITEM item = m_tree.GetSelectedItem())
            m_tree.GetItemRect(item, area, TRUE);
        point = CPoint(area.left, area.bottom);
        m_tree.ClientToScreen(&point);
    }
    ShowTreeMenu(point);
}

void CHubFrame::OnTreeBeginLabelEdit(NMHDR* header, LRESULT* result)
{
    const auto* info = reinterpret_cast<const NMTVDISPINFO*>(header);
    // A connection is labelled by its user and target, which only SQLane's Connect dialog changes.
    *result = m_tree.IsFolder(info->item.hItem) ? FALSE : TRUE;
}

void CHubFrame::OnTreeEndLabelEdit(NMHDR* header, LRESULT* result)
{
    const auto* info = reinterpret_cast<const NMTVDISPINFO*>(header);
    // The label is left as it was: the tree is filled anew from the file once the change is written.
    *result = FALSE;
    if (!info->item.pszText)
        return;
    m_pendingRename = PendingRename{ m_tree.FolderOf(info->item.hItem), info->item.pszText };
    // Filling the tree within its own notification would delete the item it is still working on.
    PostMessage(WM_HUB_RENAME_FOLDER);
}

LRESULT CHubFrame::OnRenameFolder(WPARAM, LPARAM)
{
    if (!m_pendingRename)
        return 0;
    const PendingRename rename = std::move(*m_pendingRename);
    m_pendingRename.reset();
    const std::optional<FolderPath> renamed = rename.folder.Parent().Child(rename.name);
    if (ApplyEdit([&rename](HubCatalog& catalog) { return RenameFolder(catalog, rename.folder, rename.name); }))
        Reselect({ std::nullopt, renamed });
    return 0;
}

LRESULT CHubFrame::OnTreeDrop(WPARAM item, LPARAM folder)
{
    const auto dragged = reinterpret_cast<HTREEITEM>(item);
    const FolderPath target = m_tree.FolderOf(reinterpret_cast<HTREEITEM>(folder));
    if (const std::optional<std::size_t> index = m_tree.ConnectionOf(dragged))
        MoveConnectionTo(*index, target);
    else if (m_tree.IsFolder(dragged))
        MoveFolderTo(m_tree.FolderOf(dragged), target);
    return 0;
}

void CHubFrame::MoveConnectionTo(std::size_t index, const FolderPath& target)
{
    if (m_catalog.connections[index].folder == target)
        return;
    const ConnectionKey key = KeyOf(m_catalog, index);
    const CatalogEdit edit = OnConnection(key, [&target](HubCatalog& catalog, std::size_t found) {
        return MoveConnection(catalog, found, target);
    });
    if (ApplyEdit(edit))
        Reselect({ key, std::nullopt });
}

void CHubFrame::MoveFolderTo(const FolderPath& folder, const FolderPath& target)
{
    // Dropped on itself or where it already is: the user changed their mind.
    if (target == folder || target == folder.Parent())
        return;
    const std::optional<FolderPath> moved = target.Child(folder.Names().back());
    if (ApplyEdit([&folder, &target](HubCatalog& catalog) { return MoveFolder(catalog, folder, target); }))
        Reselect({ std::nullopt, moved });
}
