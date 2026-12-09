#include "stdafx.h"
#include "TinyXml/TinyXml.h"
#include "ConnectData.h"
#include "ConnectDataXmlStreamer.h"
#include "ConnectionElements.h"
#include "ConnectionFolders.h"
#include "Text/MyUtf.h"

    using namespace std;

    static const int MAJOR_VERSION = 2; // indicates incompatibility: 2 protects the secrets with DPAPI or CNG
    // The format of the original SQLTools: read so that its secrets can be migrated.
    static const int LEGACY_MAJOR_VERSION = 1;
    static const int MINOR_VERSION = 2; // any minor changes

    static const char* ROOT_ELEM = "SQLTools";
    static const char* SETTINGS  = "Settings";
    static const char* CONN_LIST = "Connections";
    static const char* CONN_ELEM = "Connection";
    static const char* FOLDER_LIST = "Folders";
    static const char* FOLDER_ELEM = "Folder";
    static const char* CLIENT_LIST = "OracleClients";
    static const char* CLIENT_ELEM = "Client";

namespace
{
    ConnectProfiles::AttributeReader AttributesOf (const TiXmlElement* elem)
    {
        return [elem] (std::string_view name) -> std::optional<std::wstring> {
            if (const char* value = elem->Attribute(std::string(name).c_str()))
                return Text::wstr(value);
            return std::nullopt;
        };
    }

    // The items of the section `listName`, each read by `readItem`, those it refuses skipped.
    template <class Item, class ReadItem>
    std::vector<Item> ReadSection (const TiXmlElement* settingsElem, const char* listName, const char* itemName, ReadItem readItem)
    {
        std::vector<Item> items;
        if (const TiXmlElement* listElem = settingsElem->FirstChildElement(listName))
            for (const TiXmlElement* elem = listElem->FirstChildElement(itemName); elem; elem = elem->NextSiblingElement(itemName))
                if (std::optional<Item> item = readItem(AttributesOf(elem)))
                    items.push_back(std::move(*item));
        return items;
    }

    // Replaces the section `listName` with `items`, each written by `writeItem`; an empty list removes it.
    template <class Item, class WriteItem>
    void WriteSection (TiXmlElement* settingsElem, const char* listName, const char* itemName, const std::vector<Item>& items, WriteItem writeItem)
    {
        if (TiXmlElement* listElem = settingsElem->FirstChildElement(listName))
            settingsElem->RemoveChild(listElem);
        if (items.empty())
            return;
        TiXmlElement* listElem = new TiXmlElement(listName);
        settingsElem->LinkEndChild(listElem);
        for (const Item& item : items)
        {
            TiXmlElement* elem = new TiXmlElement(itemName);
            for (const auto& [name, value] : writeItem(item))
                elem->SetAttribute(name.c_str(), Text::str(value).c_str());
            listElem->LinkEndChild(elem);
        }
    }
}

ConnectDataXmlStreamer::ConnectDataXmlStreamer (const std::wstring& filename, bool backup)
    : XmlStreamerBase(filename, backup), 
    m_overridePassword(false)
{
}

// The original SQLTools refuses version 2, so it cannot overwrite the new secrets with its own format.
int ConnectDataXmlStreamer::validateReadableVersion (const TiXmlElement* settingsElem) const
{
    int majorVersion = 0;
    if (settingsElem->QueryIntAttribute("MajorVersion", &majorVersion) != TIXML_SUCCESS)
        majorVersion = 0;
    if (majorVersion != MAJOR_VERSION && majorVersion != LEGACY_MAJOR_VERSION)
        THROW_APP_EXCEPTION(L"Cannot load \"" + getFilename() + L"\".\nERROR: Unsupported settings version.");
    return majorVersion;
}

void ConnectDataXmlStreamer::read (const TiXmlDocument& doc, void* ctx)
{
    ConnectData* data = reinterpret_cast<ConnectData*>(ctx);

    if (const TiXmlNode* rootElem = doc.FirstChildElement(ROOT_ELEM))
    {
        if (const TiXmlElement* settingsElem = rootElem->FirstChildElement(SETTINGS))
        {
            data->m_legacyFormat = validateReadableVersion(settingsElem) == LEGACY_MAJOR_VERSION;
            readAwareness(settingsElem, *data);

            if (!m_shallowRead)
            {
                if (const TiXmlElement* connListElem = settingsElem->FirstChildElement(CONN_LIST))
                {
                    const TiXmlElement* connElem = connListElem->FirstChildElement(CONN_ELEM);
                    for (; connElem; connElem = connElem->NextSiblingElement(CONN_ELEM))
                    {
                        ConnectEntry entry;
                        readAwareness(connElem, entry);
                        entry.m_status = ConnectEntry::UPTODATE;
                        data->m_entries.push_back(entry);
                    }
                }
                data->m_folders = ReadSection<ConnectProfiles::FolderSettings>(settingsElem, FOLDER_LIST, FOLDER_ELEM, ConnectProfiles::ReadFolder);
                data->m_oracleClients = ReadSection<ConnectProfiles::OracleClient>(settingsElem, CLIENT_LIST, CLIENT_ELEM, ConnectProfiles::ReadOracleClient);
                data->m_hubSectionsModified = false;
            }
        }
        else 
            THROW_APP_EXCEPTION(L"\"" + getFilename() + L"\" does not contain connection information.");
    }
}

void ConnectDataXmlStreamer::write (TiXmlDocument& doc, bool createNew, const void* ctx)
{
    const ConnectData* data = reinterpret_cast<const ConnectData*>(ctx);

    TiXmlElement* rootElem = getNodeSafe(&doc, ROOT_ELEM);
    TiXmlElement* settingsElem = getNodeSafe(rootElem, SETTINGS);
    
    if (!createNew) 
    {
        validateReadableVersion(settingsElem);
        if (!m_overridePassword)
        {
            string probe;
            if (const char* _probe = settingsElem->Attribute("Probe"))
                data->Decrypt(m_masterPassword, _probe, probe); // will throw if invalid password
        }

        int minorVer;
        if (settingsElem->QueryIntAttribute("MinorVersion", &minorVer) == TIXML_SUCCESS)
            if (minorVer == 1)
                settingsElem->RemoveAttribute("ScriptOnLogin");
    }
    writeVersion(settingsElem, MAJOR_VERSION, MINOR_VERSION);

    writeAwareness(*data, settingsElem);

    TiXmlElement* connListElem = getNodeSafe(settingsElem, CONN_LIST);

    vector<TiXmlElement*> elements;
    vector<ConnectEntry> stored;
    for (TiXmlElement* connElem = connListElem->FirstChildElement(CONN_ELEM); connElem; connElem = connElem->NextSiblingElement(CONN_ELEM))
    {
        ConnectEntry entry;
        readAwareness(connElem, entry);
        elements.push_back(connElem);
        stored.push_back(entry);
    }
    const vector<ConnectEntry>& entries = data->m_entries;
    const vector<optional<size_t>> assigned = ConnectProfiles::AssignElements({ entries.size(), elements.size() },
        [&entries, &stored] (size_t profile, size_t element) { return ConnectEntry::IsSignatureEql(entries[profile], stored[element]); });

    // save modified CIs only, usually only one
    for (size_t profile = 0; profile < entries.size(); ++profile)
    {
        const ConnectEntry& entry = entries[profile];
        ASSERT(entry.m_status != ConnectEntry::UNDEFINED);

        if (entry.m_status == ConnectEntry::UPTODATE)
            continue;

        TiXmlElement* connElem = assigned[profile] ? elements[*assigned[profile]] : nullptr;
        if (entry.m_status == ConnectEntry::DELETED)
        {
            if (connElem)
                connListElem->RemoveChild(connElem);
            continue;
        }
        if (!connElem)
        {
            connElem = new TiXmlElement(CONN_ELEM);
            connListElem->LinkEndChild(connElem);
            writeAwareness(entry, connElem);
            entry.m_status = ConnectEntry::UPTODATE;
            continue;
        }
        // Folder, Client and NlsLang belong to SQLane Hub, which may have changed them in the file since
        // this instance read it: they are kept as the file has them.
        const ConnectProfiles::Attributes placement = ConnectProfiles::HubPlacementOf(AttributesOf(connElem));
        writeAwareness(entry, connElem);
        for (const std::string_view name : ConnectProfiles::HubPlacementAttributes)
            connElem->RemoveAttribute(std::string(name).c_str());
        for (const auto& [name, value] : placement)
            connElem->SetAttribute(name.c_str(), Text::str(value).c_str());
        entry.m_status = ConnectEntry::UPTODATE;
    }

    if (data->m_hubSectionsModified)
    {
        WriteSection(settingsElem, FOLDER_LIST, FOLDER_ELEM, data->m_folders, ConnectProfiles::WriteFolder);
        WriteSection(settingsElem, CLIENT_LIST, CLIENT_ELEM, data->m_oracleClients, ConnectProfiles::WriteOracleClient);
        data->m_hubSectionsModified = false;
    }
}
