// connections.xml as SQLane Hub reads and changes it. The Hub writes only the attributes Folder, Client and
// NlsLang of the connections and the <Folders> and <OracleClients> sections; everything else stays as
// TinyXml keeps it, SQLane owning the users, the targets and the encrypted passwords.

#pragma once

#include "ConnectData/HubCatalogEdits.h"

#include <optional>
#include <string>

struct HubCatalogReading {
    ConnectProfiles::HubCatalog catalog;
    std::wstring error; // empty when the file was read
};

// How long an action of the user waits for a SQLane that is writing the file: as long as SQLane itself
// waits (XmlStreamerBase::LOCK_TIMEOUT). The watch of the file does not wait at all, so that the window
// never freezes: it tries again at its next tick.
inline constexpr DWORD kUserLockTimeout = 1000;

[[nodiscard]] HubCatalogReading ReadConnectionsXml(const std::wstring& path, DWORD lockTimeout);

enum class EditStatus { Applied, Refused, Failed };

struct EditOutcome {
    EditStatus status = EditStatus::Applied;
    std::wstring message; // the refusal of the edit, or why the file could not be read or written
};

// Reads the file anew, applies `edit` to what it holds and writes it back at once, so that a change a
// SQLane made since the Hub last read the file is kept.
[[nodiscard]] EditOutcome ApplyToConnectionsXml(const std::wstring& path, const ConnectProfiles::CatalogEdit& edit);

// The time the file was last written, or nothing when it does not exist.
[[nodiscard]] std::optional<ULONGLONG> LastWriteTime(const std::wstring& path);
