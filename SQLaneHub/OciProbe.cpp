#include "stdafx.h"
#include "OciProbe.h"

#include "CodePageText.h"
#include "SystemErrorText.h"

#include <oci.h>

#include <chrono>
#include <string>
#include <string_view>

using namespace ConnectProfiles;

namespace
{
    // Character sets whose messages are UTF-8 (AL32UTF8 and UTF8); the others are read in the ANSI code
    // page of Windows, which an NLS_LANG set for Windows matches.
    constexpr ub2 kAl32Utf8 = 873;
    constexpr ub2 kUtf8 = 871;

    // The functions of OCI.DLL that the probe calls, found by name: the Hub is not linked with oci.lib, so
    // that it starts on a computer without any Oracle client.
    struct OciFunctions
    {
        decltype(&::OCIClientVersion) clientVersion = nullptr;
        decltype(&::OCIEnvCreate) envCreate = nullptr;
        decltype(&::OCIHandleAlloc) handleAlloc = nullptr;
        decltype(&::OCIHandleFree) handleFree = nullptr;
        decltype(&::OCIAttrGet) attrGet = nullptr;
        decltype(&::OCIErrorGet) errorGet = nullptr;
        decltype(&::OCIServerAttach) serverAttach = nullptr;
        decltype(&::OCIServerDetach) serverDetach = nullptr;
    };

    // The handles shared by the targets; freeing the environment frees the error handle with it.
    struct OciHandles
    {
        OCIEnv* environment = nullptr;
        OCIError* error = nullptr;
        UINT codePage = CP_ACP;
    };

    // FormatMessage ends its text with a line break; the report puts each item on one line.
    std::wstring Trimmed(std::wstring text)
    {
        const size_t last = text.find_last_not_of(L" \t\r\n");
        text.erase(last == std::wstring::npos ? 0 : last + 1);
        return text;
    }

    // Unbuffered: each item reaches the Hub as soon as it is written, so that a probe the Hub stops after
    // its time limit still gives the targets it finished. A write that fails means the Hub no longer
    // reads: there is no one left to tell.
    void Write(const ProbeReport& items)
    {
        const std::string bytes = EncodedText(WriteProbeReport(items), CP_UTF8);
        DWORD written = 0;
        ::WriteFile(::GetStdHandle(STD_OUTPUT_HANDLE), bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr);
    }

    HMODULE LoadOci(const std::wstring& folder, std::wstring& error)
    {
        if (folder.empty())
        {
            const HMODULE module = ::LoadLibraryW(L"oci.dll");
            if (!module)
                error = L"OCI.DLL could not be found by Windows: " + Trimmed(SystemErrorText(::GetLastError()));
            return module;
        }
        const bool separated = folder.back() == L'\\' || folder.back() == L'/';
        const std::wstring file = folder + (separated ? L"oci.dll" : L"\\oci.dll");
        // The libraries OCI.DLL needs are searched for in its own folder first, as when SQLane finds it on
        // the PATH its client puts first.
        const HMODULE module = ::LoadLibraryExW(file.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!module)
            error = L"OCI.DLL could not be loaded from " + folder + L": " + Trimmed(SystemErrorText(::GetLastError()));
        return module;
    }

    template <typename Function>
    void Resolve(HMODULE module, const char* name, Function& function, std::wstring& missing)
    {
        function = reinterpret_cast<Function>(::GetProcAddress(module, name));
        if (!function && missing.empty())
            missing = DecodedText(name, CP_ACP);
    }

    // The name of the first function OCI.DLL lacks, empty when it has them all.
    std::wstring ResolveAll(HMODULE module, OciFunctions& oci)
    {
        std::wstring missing;
        Resolve(module, "OCIClientVersion", oci.clientVersion, missing);
        Resolve(module, "OCIEnvCreate", oci.envCreate, missing);
        Resolve(module, "OCIHandleAlloc", oci.handleAlloc, missing);
        Resolve(module, "OCIHandleFree", oci.handleFree, missing);
        Resolve(module, "OCIAttrGet", oci.attrGet, missing);
        Resolve(module, "OCIErrorGet", oci.errorGet, missing);
        Resolve(module, "OCIServerAttach", oci.serverAttach, missing);
        Resolve(module, "OCIServerDetach", oci.serverDetach, missing);
        return missing;
    }

    std::wstring ClientVersion(const OciFunctions& oci)
    {
        sword major = 0, minor = 0, update = 0, patch = 0, port = 0;
        oci.clientVersion(&major, &minor, &update, &patch, &port);
        return std::to_wstring(major) + L'.' + std::to_wstring(minor) + L'.' + std::to_wstring(update) + L'.'
            + std::to_wstring(patch) + L'.' + std::to_wstring(port);
    }

    std::wstring ErrorText(const OciFunctions& oci, void* handle, ub4 type, UINT codePage)
    {
        OraText buffer[3072] = {};
        sb4 code = 0;
        if (oci.errorGet(handle, 1, nullptr, &code, buffer, static_cast<ub4>(sizeof buffer), type) != OCI_SUCCESS)
            return L"The Oracle client gave no message.";
        return Trimmed(DecodedText(reinterpret_cast<const char*>(buffer), codePage));
    }

    // Why the environment could not be set up, empty when it was. An NLS_LANG the client does not know
    // fails here, before any target.
    std::wstring CreateHandles(const OciFunctions& oci, OciHandles& handles)
    {
        const sword created = oci.envCreate(&handles.environment, OCI_DEFAULT, nullptr, nullptr, nullptr, nullptr, 0, nullptr);
        if (created != OCI_SUCCESS && created != OCI_SUCCESS_WITH_INFO)
        {
            const std::wstring reason = handles.environment ? L": " + ErrorText(oci, handles.environment, OCI_HTYPE_ENV, CP_ACP)
                                                            : L" (status " + std::to_wstring(created) + L").";
            return L"The Oracle client could not create its environment" + reason;
        }
        if (oci.handleAlloc(handles.environment, reinterpret_cast<void**>(&handles.error), OCI_HTYPE_ERROR, 0, nullptr) != OCI_SUCCESS)
            return L"The Oracle client could not create an error handle.";
        ub2 charset = 0;
        if (oci.attrGet(handles.environment, OCI_HTYPE_ENV, &charset, nullptr, OCI_ATTR_ENV_CHARSET_ID, handles.error) == OCI_SUCCESS
            && (charset == kAl32Utf8 || charset == kUtf8))
            handles.codePage = CP_UTF8;
        return std::wstring();
    }

    // Attaching to a server contacts the listener and starts a server process without opening a session:
    // no user nor password is needed.
    TargetOutcome Attach(const OciFunctions& oci, const OciHandles& handles, const std::wstring& target)
    {
        OCIServer* server = nullptr;
        if (oci.handleAlloc(handles.environment, reinterpret_cast<void**>(&server), OCI_HTYPE_SERVER, 0, nullptr) != OCI_SUCCESS)
            return TargetOutcome{ false, 0, L"The Oracle client could not create a server handle." };
        const std::string address = EncodedText(target, handles.codePage);
        const auto start = std::chrono::steady_clock::now();
        const sword attached = oci.serverAttach(server, handles.error, reinterpret_cast<const OraText*>(address.data()),
                                                static_cast<sb4>(address.size()), OCI_DEFAULT);
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
        TargetOutcome outcome{ attached == OCI_SUCCESS || attached == OCI_SUCCESS_WITH_INFO, static_cast<unsigned>(elapsed.count()), {} };
        if (outcome.reached)
            oci.serverDetach(server, handles.error, OCI_DEFAULT);
        else
            outcome.message = ErrorText(oci, handles.error, OCI_HTYPE_ERROR, handles.codePage);
        oci.handleFree(server, OCI_HTYPE_SERVER);
        return outcome;
    }

    // The client lines of the report; the targets are tried only when loadError stays empty.
    ProbeReport LoadClient(const std::wstring& folder, OciFunctions& oci, OciHandles& handles)
    {
        ProbeReport client;
        const HMODULE module = LoadOci(folder, client.loadError);
        if (!module)
            return client;
        client.ociDll = ModulePath(module);
        const std::wstring missing = ResolveAll(module, oci);
        if (!missing.empty())
        {
            client.loadError = client.ociDll + L" has no function " + missing + L".";
            return client;
        }
        client.version = ClientVersion(oci);
        client.loadError = CreateHandles(oci, handles);
        return client;
    }
}

std::wstring ModulePath(HMODULE module)
{
    std::wstring path(MAX_PATH, L'\0');
    for (;;)
    {
        const DWORD length = ::GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
        if (length < path.size())
            return path.substr(0, length);
        path.resize(path.size() * 2);
    }
}

void RunOciProbe(const ProbeRequest& request)
{
    // A library missing for OCI.DLL must give an error in the report, not a message box nobody sees.
    ::SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    OciFunctions oci;
    OciHandles handles;
    const ProbeReport client = LoadClient(request.ociFolder, oci, handles);
    // The client lines first, then one report per target holding only that target: ReadProbeReport adds
    // the target lines in the order they come, so the Hub reads the concatenation as one report.
    Write(client);
    if (client.loadError.empty())
    {
        for (const std::wstring& target : request.targets)
            Write(ProbeReport{ {}, {}, {}, { Attach(oci, handles, target) } });
    }
    if (handles.environment)
        oci.handleFree(handles.environment, OCI_HTYPE_ENV);
}
