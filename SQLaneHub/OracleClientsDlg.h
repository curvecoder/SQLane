// The list of the Oracle clients of connections.xml. The dialog edits a copy of the catalog, so that a
// refused change (a name taken, a client still in use) shows at once, and records each change; OK hands
// the changes to the frame, which replays them on connections.xml read anew.

#pragma once

#include "ConnectData/HubCatalogEdits.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

// A client added (originalName empty), changed, or removed.
struct OracleClientChange {
    bool remove = false;
    std::wstring originalName;
    ConnectProfiles::OracleClient client;
};

[[nodiscard]] ConnectProfiles::EditRefusal ReplayClientChanges(ConnectProfiles::HubCatalog& catalog,
                                                                const std::vector<OracleClientChange>& changes);

class COracleClientsDlg : public CDialog
{
public:
    // True when the changes were written; otherwise the frame has told the user why.
    using Apply = std::function<bool(const std::vector<OracleClientChange>& changes)>;

    COracleClientsDlg(CWnd* parent, ConnectProfiles::HubCatalog catalog, Apply apply);

protected:
    void DoDataExchange(CDataExchange* exchange) override;
    BOOL OnInitDialog() override;
    void OnOK() override;
    afx_msg void OnItemChanged(NMHDR* header, LRESULT* result);
    afx_msg void OnFieldChange(UINT id);
    afx_msg void OnAdd();
    afx_msg void OnRemove();
    afx_msg void OnTest();
    afx_msg void OnImport();
    afx_msg void OnBrowseBin();
    afx_msg void OnBrowseTnsAdmin();
    DECLARE_MESSAGE_MAP()

private:
    std::optional<int> SelectedRow() const;
    void ShowRow(int row);
    void SelectRow(int row);
    void ShowFields();
    ConnectProfiles::OracleClient FieldValues() const;
    void Record(OracleClientChange change);
    void ShowRefusal(const ConnectProfiles::EditRefusal& refusal);
    void Browse(int field);
    std::wstring FreeName() const;
    void AppendImported(const std::vector<ConnectProfiles::OracleClient>& added);

    CListCtrl m_list;
    ConnectProfiles::HubCatalog m_working;
    std::vector<OracleClientChange> m_changes;
    Apply m_apply;
    // Set while the dialog itself writes the fields, whose change notifications are then not the user's.
    bool m_filling = false;
};
