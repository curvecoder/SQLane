// A SQLane started by the Hub on a connection. It runs in its own ordinary window, as if started alone:
// the Hub only keeps its process, to know the connections open and to bring one back to the foreground.

#pragma once

#include "ConnectData/HubCatalog.h"
#include "ConnectData/HubCatalogEdits.h"

#include <memory>
#include <string>
#include <vector>

// The main windows of the SQLanes running, started by the Hub or not, with their titles.
std::vector<ConnectProfiles::SessionWindow> FindSQLaneWindows();

// Brings the main window of the SQLane of `processId` to the foreground, restored if minimized; does nothing
// while that SQLane shows no main window.
void ActivateSQLane(DWORD processId);

class StartedSQLane
{
public:
    // Starts `commandLine` with the environment block `environment`; nothing, with `error` set, when
    // Windows refuses.
    static std::unique_ptr<StartedSQLane> Start(const std::wstring& commandLine, const std::wstring& environment,
                                                const ConnectProfiles::HubConnection& connection,
                                                const ConnectProfiles::ConnectionKey& key, std::wstring& error);

    StartedSQLane(HANDLE process, DWORD processId, ConnectProfiles::HubConnection connection, ConnectProfiles::ConnectionKey key);
    ~StartedSQLane();
    StartedSQLane(const StartedSQLane&) = delete;
    StartedSQLane& operator=(const StartedSQLane&) = delete;

    DWORD ProcessId() const { return m_processId; }
    const ConnectProfiles::HubConnection& Connection() const { return m_connection; }
    // The connection in connections.xml when it was started, to find it again in the file read anew.
    const ConnectProfiles::ConnectionKey& Key() const { return m_key; }
    bool HasExited() const;

private:
    HANDLE m_process;
    DWORD m_processId;
    ConnectProfiles::HubConnection m_connection;
    ConnectProfiles::ConnectionKey m_key;
};
