#include "stdafx.h"
#include "ConnectionsXmlFile.h"

#include "SystemErrorText.h"

#include "tinyxml/tinyxml.h"

#include <algorithm>
#include <cstdio>
#include <string_view>
#include <utility>
#include <vector>

using namespace ConnectProfiles;

namespace
{
    // SQLane reads and writes the attributes in UTF-8 (Text::wstr, Text::str): a folder name outside
    // ASCII written in another encoding would make SQLane refuse the whole file.
    std::wstring FromUtf8(const char* text)
    {
        const int length = ::MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
        if (length <= 1)
            return std::wstring();
        std::wstring result(static_cast<size_t>(length), L'\0');
        ::MultiByteToWideChar(CP_UTF8, 0, text, -1, result.data(), length);
        result.resize(static_cast<size_t>(length) - 1);
        return result;
    }

    std::string ToUtf8(const std::wstring& text)
    {
        if (text.empty())
            return std::string();
        const int size = static_cast<int>(text.size());
        const int length = ::WideCharToMultiByte(CP_UTF8, 0, text.c_str(), size, nullptr, 0, nullptr, nullptr);
        std::string result(static_cast<size_t>(length), '\0');
        ::WideCharToMultiByte(CP_UTF8, 0, text.c_str(), size, result.data(), length, nullptr, nullptr);
        return result;
    }

    AttributeReader AttributesOf(const TiXmlElement* element)
    {
        return [element](std::string_view name) -> std::optional<std::wstring> {
            if (const char* value = element->Attribute(std::string(name).c_str()))
                return FromUtf8(value);
            return std::nullopt;
        };
    }

    // SQLane holds this mutex, named after the file, while it reads or writes connections.xml: the Hub
    // never reads half a file SQLane is writing, and SQLane never writes between the Hub's read and write.
    class ConnectionsFileLock
    {
    public:
        explicit ConnectionsFileLock(DWORD timeout) : m_mutex(::CreateMutexW(nullptr, FALSE, L"SQLane.connections.xml"))
        {
            // An abandoned mutex leaves a file that SQLane finished writing or never started to, which can be
            // read.
            const DWORD wait = m_mutex ? ::WaitForSingleObject(m_mutex, timeout) : WAIT_FAILED;
            m_held = wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED;
        }
        ~ConnectionsFileLock()
        {
            if (m_held)
                ::ReleaseMutex(m_mutex);
            if (m_mutex)
                ::CloseHandle(m_mutex);
        }
        ConnectionsFileLock(const ConnectionsFileLock&) = delete;
        ConnectionsFileLock& operator=(const ConnectionsFileLock&) = delete;

        bool IsHeld() const { return m_held; }

    private:
        HANDLE m_mutex;
        bool m_held = false;
    };

    std::wstring LockRefusal(const std::wstring& path)
    {
        return L"Cannot get exclusive access to \"" + path + L"\": a SQLane is using it. Try again.";
    }

    // The document and, for each connection of the catalog, the element it was read from.
    struct CatalogDocument {
        TiXmlDocument document;
        TiXmlElement* settings = nullptr;
        std::vector<TiXmlElement*> connectionElements;
        HubCatalog catalog;
    };

    template <class Item, class ReadItem>
    std::vector<Item> ReadSection(const TiXmlElement* settings, const char* listName, const char* itemName, ReadItem readItem)
    {
        std::vector<Item> items;
        const TiXmlElement* list = settings->FirstChildElement(listName);
        if (!list)
            return items;
        for (const TiXmlElement* element = list->FirstChildElement(itemName); element; element = element->NextSiblingElement(itemName))
            if (std::optional<Item> item = readItem(AttributesOf(element)))
                items.push_back(std::move(*item));
        return items;
    }

    void ReadConnections(CatalogDocument& loaded)
    {
        TiXmlElement* list = loaded.settings->FirstChildElement("Connections");
        if (!list)
            return;
        for (TiXmlElement* element = list->FirstChildElement("Connection"); element; element = element->NextSiblingElement("Connection"))
        {
            std::optional<HubConnection> connection = ReadHubConnection(AttributesOf(element));
            if (!connection)
                continue;
            loaded.connectionElements.push_back(element);
            loaded.catalog.connections.push_back(std::move(*connection));
        }
    }

    // TinyXml takes a char path; a FILE opened by its wide name lets the Hub read a profile folder whose
    // name is outside the ANSI code page.
    std::wstring Load(const std::wstring& path, CatalogDocument& loaded)
    {
        FILE* file = nullptr;
        if (_wfopen_s(&file, path.c_str(), L"rb") != 0 || !file)
            return L"Cannot read \"" + path + L"\".";
        const bool parsed = loaded.document.LoadFile(file);
        fclose(file);
        if (!parsed)
            return L"Cannot read \"" + path + L"\".\n" + FromUtf8(loaded.document.ErrorDesc());
        TiXmlElement* root = loaded.document.FirstChildElement("SQLTools");
        loaded.settings = root ? root->FirstChildElement("Settings") : nullptr;
        if (!loaded.settings)
            return L"\"" + path + L"\" does not contain connection information.";
        ReadConnections(loaded);
        loaded.catalog.folders = ReadSection<FolderSettings>(loaded.settings, "Folders", "Folder", ReadFolder);
        loaded.catalog.clients = ReadSection<OracleClient>(loaded.settings, "OracleClients", "Client", ReadOracleClient);
        return std::wstring();
    }

    bool SamePlacement(const HubConnection& left, const HubConnection& right)
    {
        return left.folder == right.folder && left.client == right.client && left.nlsLang == right.nlsLang;
    }

    // Written as SQLane keeps them: an empty value is no attribute at all.
    void WritePlacement(TiXmlElement* element, const HubConnection& connection)
    {
        for (const std::string_view name : HubPlacementAttributes)
            element->RemoveAttribute(std::string(name).c_str());
        const std::wstring values[] = { connection.folder.ToString(), connection.client, connection.nlsLang };
        for (std::size_t attribute = 0; attribute < HubPlacementAttributes.size(); ++attribute)
            if (!values[attribute].empty())
                element->SetAttribute(std::string(HubPlacementAttributes[attribute]).c_str(), ToUtf8(values[attribute]).c_str());
    }

    // As ConnectDataXmlStreamer writes it: an empty list removes the section.
    template <class Item, class WriteItem>
    void ReplaceSection(TiXmlElement* settings, const char* listName, const char* itemName, const std::vector<Item>& items, WriteItem writeItem)
    {
        if (TiXmlElement* list = settings->FirstChildElement(listName))
            settings->RemoveChild(list);
        if (items.empty())
            return;
        auto* list = new TiXmlElement(listName);
        settings->LinkEndChild(list);
        for (const Item& item : items)
        {
            auto* element = new TiXmlElement(itemName);
            for (const auto& [name, value] : writeItem(item))
                element->SetAttribute(name.c_str(), ToUtf8(value).c_str());
            list->LinkEndChild(element);
        }
    }

    // Only what the edit changed is written, so that a file the edit leaves alone keeps its bytes; true
    // when something was.
    bool WriteChanges(CatalogDocument& loaded, const HubCatalog& edited)
    {
        bool changed = false;
        const std::size_t count = (std::min)(loaded.connectionElements.size(), edited.connections.size());
        for (std::size_t index = 0; index < count; ++index)
        {
            if (SamePlacement(loaded.catalog.connections[index], edited.connections[index]))
                continue;
            WritePlacement(loaded.connectionElements[index], edited.connections[index]);
            changed = true;
        }
        if (loaded.catalog.folders != edited.folders)
        {
            ReplaceSection(loaded.settings, "Folders", "Folder", edited.folders, WriteFolder);
            changed = true;
        }
        if (loaded.catalog.clients != edited.clients)
        {
            ReplaceSection(loaded.settings, "OracleClients", "Client", edited.clients, WriteOracleClient);
            changed = true;
        }
        return changed;
    }

    // The next change overwrites a temporary file left behind; the user has already been told that the
    // change failed, so a failed removal changes nothing for them.
    void DiscardTemporary(const std::wstring& temporary)
    {
        ::DeleteFileW(temporary.c_str());
    }

    // Written beside the file, then moved over it: a reader never sees half a file, and a failed write
    // leaves the file as it was.
    std::wstring SaveReplacing(const TiXmlDocument& document, const std::wstring& path)
    {
        const std::wstring temporary = path + L".hub-tmp";
        FILE* file = nullptr;
        // Text mode, as SQLane writes the file (XmlDocumentFile::SaveFile): its lines end with CR LF.
        if (_wfopen_s(&file, temporary.c_str(), L"w") != 0 || !file)
            return L"Cannot write \"" + temporary + L"\".";
        const bool written = document.SaveFile(file);
        const bool closed = fclose(file) == 0;
        if (!written || !closed)
        {
            DiscardTemporary(temporary);
            return L"Cannot write \"" + temporary + L"\".";
        }
        if (!::MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        {
            const DWORD error = ::GetLastError();
            DiscardTemporary(temporary);
            return L"Cannot replace \"" + path + L"\".\n" + SystemErrorText(error);
        }
        return std::wstring();
    }
}

HubCatalogReading ReadConnectionsXml(const std::wstring& path, DWORD lockTimeout)
{
    HubCatalogReading reading;
    const ConnectionsFileLock lock(lockTimeout);
    if (!lock.IsHeld())
    {
        reading.error = LockRefusal(path);
        return reading;
    }
    CatalogDocument loaded;
    reading.error = Load(path, loaded);
    if (reading.error.empty())
        reading.catalog = std::move(loaded.catalog);
    return reading;
}

EditOutcome ApplyToConnectionsXml(const std::wstring& path, const CatalogEdit& edit)
{
    const ConnectionsFileLock lock(kUserLockTimeout);
    if (!lock.IsHeld())
        return { EditStatus::Failed, LockRefusal(path) };
    CatalogDocument loaded;
    if (std::wstring error = Load(path, loaded); !error.empty())
        return { EditStatus::Failed, std::move(error) };
    HubCatalog edited = loaded.catalog;
    if (EditRefusal refusal = edit(edited))
        return { EditStatus::Refused, std::move(*refusal) };
    if (!WriteChanges(loaded, edited))
        return {};
    if (std::wstring error = SaveReplacing(loaded.document, path); !error.empty())
        return { EditStatus::Failed, std::move(error) };
    return {};
}

std::optional<ULONGLONG> LastWriteTime(const std::wstring& path)
{
    WIN32_FILE_ATTRIBUTE_DATA data = {};
    if (!::GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data))
        return std::nullopt;
    ULARGE_INTEGER time = {};
    time.LowPart = data.ftLastWriteTime.dwLowDateTime;
    time.HighPart = data.ftLastWriteTime.dwHighDateTime;
    return time.QuadPart;
}
