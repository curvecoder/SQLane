// The open sessions under the tree of the Hub: one row per SQLane running, labelled by its connection, with
// the folder of that connection marked by its colour. Double-click or Enter brings a SQLane forward (the
// frame does it, on NM_DBLCLK and NM_RETURN).

#pragma once

#include "Controls/FolderTreeImages.h"

#include "ConnectData/HubCatalog.h"

#include <optional>
#include <vector>

class CHubSessionList : public CListCtrl
{
public:
    BOOL Create(CWnd* parent, UINT id, CFont& font);
    // Shows `rows`, the selection kept on the same SQLane; nothing is redrawn while they stay the same.
    void Show(const std::vector<ConnectProfiles::SessionRow>& rows);
    // Forgets the rows shown, the window being created anew.
    void Reset() { m_rows.clear(); }
    std::optional<DWORD> SelectedProcess() const;
    // Selects the row `row`, shown, when there is one.
    void Select(int row);
    // The height that shows `rows` rows, at the DPI of the list.
    int HeightFor(int rows) const;
    void FitColumn();

private:
    FolderTreeImages m_images;
    int m_sqlaneImage = 0;
    std::vector<ConnectProfiles::SessionRow> m_rows;
};
