#include "stdafx.h"
#include "LauncherFileReader.h"

#include "CodePageText.h"

#include "tinyxml/tinyxml.h"

#include <cstdio>
#include <optional>
#include <string_view>

using namespace ConnectProfiles;

namespace
{
    // sqlt-launcher declared "us-ascii" yet wrote its paths in the ANSI code page of the machine; a file
    // that declares UTF-8 was written by something else, and is read as such.
    UINT CodePageOf(const TiXmlDocument& document)
    {
        const TiXmlDeclaration* declaration = document.FirstChild() ? document.FirstChild()->ToDeclaration() : nullptr;
        return declaration && IsUtf8Encoding(declaration->Encoding()) ? CP_UTF8 : CP_ACP;
    }

    AttributeReader AttributesOf(const TiXmlElement* element, UINT codePage)
    {
        return [element, codePage](std::string_view name) -> std::optional<std::wstring> {
            if (const char* value = element->Attribute(std::string(name).c_str()))
                return DecodedText(value, codePage);
            return std::nullopt;
        };
    }

    std::wstring ReadFailure(const std::wstring& path, const TiXmlDocument& document)
    {
        // The message of TinyXml is ASCII, whatever the file holds.
        return L"Cannot read \"" + path + L"\".\n" + DecodedText(document.ErrorDesc(), CP_ACP) + L" (row "
               + std::to_wstring(document.ErrorRow()) + L")";
    }
}

LauncherFileReading ReadLauncherFile(const std::wstring& path)
{
    LauncherFileReading reading;
    // TinyXml takes a char path; a FILE opened by its wide name reads a folder outside the ANSI code page.
    FILE* stream = nullptr;
    if (_wfopen_s(&stream, path.c_str(), L"rb") != 0 || !stream)
    {
        reading.error = L"Cannot read \"" + path + L"\".";
        return reading;
    }
    TiXmlDocument document;
    const bool parsed = document.LoadFile(stream);
    fclose(stream);
    if (!parsed)
    {
        reading.error = ReadFailure(path, document);
        return reading;
    }
    const TiXmlElement* programs = document.FirstChildElement("programs");
    if (!programs)
    {
        reading.error = L"\"" + path + L"\" is not a sqlt-launcher configuration: it has no <programs> element.";
        return reading;
    }
    const UINT codePage = CodePageOf(document);
    for (const TiXmlElement* element = programs->FirstChildElement("program"); element; element = element->NextSiblingElement("program"))
        if (std::optional<OracleClient> program = ReadLauncherProgram(AttributesOf(element, codePage)))
            reading.file.programs.push_back(std::move(*program));
    return reading;
}
