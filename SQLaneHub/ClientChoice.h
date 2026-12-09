// The drop-down list of the Oracle clients in the properties dialogs: a first entry for no client, then
// the clients in the order of connections.xml.

#pragma once

#include "ConnectData/ConnectionFolders.h"

#include <string>
#include <vector>

// Lists `clients` after `noClient` and selects `selected`, added at the end when it is not declared, so
// that the dialog shows the client the file names.
void FillClientChoice(CComboBox& list, const wchar_t* noClient, const std::vector<ConnectProfiles::OracleClient>& clients,
                      const std::wstring& selected);
// The name of the client chosen; empty for the first entry.
[[nodiscard]] std::wstring ChosenClient(const CComboBox& list);
