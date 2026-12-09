// Reads what SQLane Hub shows of connections.xml: the connections, the <Folders> and the <OracleClients>.
// The Hub only reads the file; SQLane stays the one that writes it.

#pragma once

#include "ConnectData/ConnectionFolders.h"
#include "ConnectData/HubCatalog.h"

#include <string>
#include <vector>

struct HubCatalogContent {
    std::vector<ConnectProfiles::HubConnection> connections;
    std::vector<ConnectProfiles::FolderSettings> folders;
    std::vector<ConnectProfiles::OracleClient> clients;
};

struct HubCatalogReading {
    HubCatalogContent content;
    std::wstring error; // empty when the file was read
};

[[nodiscard]] HubCatalogReading ReadConnectionsXml(const std::wstring& path);
