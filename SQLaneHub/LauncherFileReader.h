// sqlt-launcher.xml as the Import button of the Oracle Clients window reads it.

#pragma once

#include "ConnectData/LauncherImport.h"

#include <string>

struct LauncherFileReading {
    ConnectProfiles::LauncherFile file;
    std::wstring error; // empty when the file was read
};

[[nodiscard]] LauncherFileReading ReadLauncherFile(const std::wstring& path);
