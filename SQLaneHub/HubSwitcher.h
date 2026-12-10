// The session switcher: a small window in the middle of the screen, opened by the global shortcut of the Hub
// (Ctrl+Alt+S), that lists the SQLanes running as Alt+Tab lists the windows. Typing filters the list, Up and
// Down move in it, Enter or a double click brings the SQLane chosen forward, Escape or a click elsewhere
// closes it. The shortcut pressed again while it is open moves to the next row.

#pragma once

#include "HubSessionList.h"

#include "ConnectData/HubCatalog.h"

#include <vector>

class CHubSwitcher : public CWnd
{
public:
    // Opens the switcher over the screen of the foreground window, on `rows`, the first row that is not
    // `currentProcess`, the SQLane in front, selected; moves to the next row when it is open already.
    void Open(CWnd* owner, CFont& font, const std::vector<ConnectProfiles::SessionRow>& rows, DWORD currentProcess);
    BOOL PreTranslateMessage(MSG* message) override;

protected:
    void PostNcDestroy() override;
    afx_msg void OnActivate(UINT state, CWnd* other, BOOL minimized);
    afx_msg BOOL OnEraseBkgnd(CDC* dc);
    afx_msg void OnFilterChange();
    afx_msg void OnListOpen(NMHDR* header, LRESULT* result);
    DECLARE_MESSAGE_MAP()

private:
    int Scaled(int value) const;
    void ShowRows();
    void MoveSelection(int step);
    void Choose();

    CEdit m_filter;
    CHubSessionList m_list;
    std::vector<ConnectProfiles::SessionRow> m_rows;
    bool m_choosing = false;
};
