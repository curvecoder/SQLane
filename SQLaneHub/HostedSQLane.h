// A SQLane started by the Hub on a connection and shown in one of its tabs. The SQLane keeps its own
// top-level window (its menus, dialogs and keyboard work as usual); the Hub removes its caption, becomes
// its owner, so that it stays above the Hub and is minimized with it, and lays it over the tab area.

#pragma once

#include "ConnectData/HubCatalog.h"
#include "ConnectData/HubCatalogEdits.h"

#include <memory>
#include <string>

class HostedSQLane
{
public:
    // Starts `commandLine` with the environment block `environment`; nothing, with `error` set, when
    // Windows refuses.
    static std::unique_ptr<HostedSQLane> Start(const std::wstring& commandLine, const std::wstring& environment,
                                               const ConnectProfiles::HubConnection& connection,
                                               const ConnectProfiles::ConnectionKey& key, std::wstring& error);

    HostedSQLane(HANDLE process, DWORD processId, ConnectProfiles::HubConnection connection, ConnectProfiles::ConnectionKey key);
    ~HostedSQLane();
    HostedSQLane(const HostedSQLane&) = delete;
    HostedSQLane& operator=(const HostedSQLane&) = delete;

    const ConnectProfiles::HubConnection& Connection() const { return m_connection; }
    // The connection in connections.xml read anew, to follow the changes made to its folder.
    const ConnectProfiles::ConnectionKey& Key() const { return m_key; }
    bool IsShown() const { return m_window != nullptr; }
    bool HasExited() const;

    // Looks for the main window of the SQLane, once it is visible, and takes it over; true when it did
    // so on this call.
    bool TryAdopt(HWND host);
    void Place(const CRect& screenArea, bool visible) const;
    void Activate() const;

    // Asks the SQLane to close, as its own close button would: it may ask to save its scripts first.
    void RequestClose();
    // Whether the SQLane answered a close request by staying open: a prompt it showed was dismissed
    // and it still runs a moment later.
    bool RefusedToClose();
    void ForgetCloseRequest();

private:
    HANDLE m_process;
    DWORD m_processId;
    HWND m_window = nullptr;
    ConnectProfiles::HubConnection m_connection;
    ConnectProfiles::ConnectionKey m_key;
    bool m_closeRequested = false;
    ConnectProfiles::CloseRefusalWatch m_refusal;
};
