// The probe mode of SQLane Hub, "SQLaneHub /probe <OCI folder> <target>...", started by the Test button
// with the environment of an Oracle client: it loads that client's OCI.DLL, asks the listener of each
// target for a server process and writes the report (WriteProbeReport) on its standard output, in UTF-8,
// for the Hub that reads it through a pipe. It opens no window.

#pragma once

#include "ConnectData/HubProbe.h"

// The full path of a module, however long: a fixed MAX_PATH buffer would cut a longer path without notice.
std::wstring ModulePath(HMODULE module);

void RunOciProbe(const ConnectProfiles::ProbeRequest& request);
