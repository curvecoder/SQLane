#include "stdafx.h"
#include "ConnectionsXmlReader.h"

#include "tinyxml/tinyxml.h"

#include <cstdio>
#include <optional>
#include <string_view>

using namespace ConnectProfiles;

namespace
{
    // SQLane writes the attributes in the ANSI code page (Text::str), so they are read back with it.
    std::wstring FromAnsi(const char* text)
    {
        const int length = ::MultiByteToWideChar(CP_ACP, 0, text, -1, nullptr, 0);
        if (length <= 1)
            return std::wstring();
        std::wstring result(static_cast<size_t>(length), L'\0');
        ::MultiByteToWideChar(CP_ACP, 0, text, -1, result.data(), length);
        result.resize(static_cast<size_t>(length) - 1);
        return result;
    }

    AttributeReader AttributesOf(const TiXmlElement* element)
    {
        return [element](std::string_view name) -> std::optional<std::wstring> {
            if (const char* value = element->Attribute(std::string(name).c_str()))
                return FromAnsi(value);
            return std::nullopt;
        };
    }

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

    // TinyXml takes a char path; a FILE opened by its wide name lets the Hub read a profile folder whose
    // name is outside the ANSI code page.
    bool LoadDocument(TiXmlDocument& document, const std::wstring& path)
    {
        FILE* file = nullptr;
        if (_wfopen_s(&file, path.c_str(), L"rb") != 0 || !file)
            return false;
        const bool loaded = document.LoadFile(file);
        fclose(file);
        return loaded;
    }
}

HubCatalogReading ReadConnectionsXml(const std::wstring& path)
{
    HubCatalogReading reading;
    TiXmlDocument document;
    if (!LoadDocument(document, path))
    {
        reading.error = L"Cannot read \"" + path + L"\".";
        return reading;
    }
    const TiXmlElement* root = document.FirstChildElement("SQLTools");
    const TiXmlElement* settings = root ? root->FirstChildElement("Settings") : nullptr;
    if (!settings)
    {
        reading.error = L"\"" + path + L"\" does not contain connection information.";
        return reading;
    }
    reading.content.connections = ReadSection<HubConnection>(settings, "Connections", "Connection", ReadHubConnection);
    reading.content.folders = ReadSection<FolderSettings>(settings, "Folders", "Folder", ReadFolder);
    reading.content.clients = ReadSection<OracleClient>(settings, "OracleClients", "Client", ReadOracleClient);
    return reading;
}
