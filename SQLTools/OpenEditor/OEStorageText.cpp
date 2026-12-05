/*
    Copyright (C) 2002-2016 Aleksey Kochetov

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
*/

// The text of the storage read from a file (line ends, refresh in place) and written back, its lines decoded
// from and encoded to the code page.

// The legacy headers included by OEStorage.h expect the precompiled header first.
#include "stdafx.h"

#include "OpenEditor/OESettings.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/StorageString.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>

namespace OpenEditor {

namespace {

std::string_view LineEndOf(EFileFormat format)
{
    switch (format) {
    case EFileFormat::Unix:
        return "\n";
    case EFileFormat::Mac:
        return "\n\r";
    default:
        return "\r\n";
    }
}

// The characters that end a line as SetText reads them; the second is '\0' for a one-character line end.
struct LineEndChars {
    char first = '\0';
    char second = '\0';
};

LineEndChars CharsOf(std::string_view ends)
{
    return LineEndChars{ends[0], ends.size() > 1 ? ends[1] : '\0'};
}

std::wstring Widened(std::string_view ascii)
{
    return {ascii.begin(), ascii.end()};
}

int LengthOf(std::size_t size)
{
    return static_cast<int>(size);
}

} // namespace

void Storage::SetText(std::string_view text, TextLoad load)
{
    // A refresh that is not an external change rereads the same file: a locked storage takes it too.
    if (!load.onError && (!load.refresh || load.external)) {
        throwIfLocked();
    }

    ++m_actionSeq;

    const std::size_t lineCountBefore = m_lines.size();
    const std::size_t incrementBefore = m_lines.increment();

    if (!load.refresh) {
        Clear(load.onError);
        // 06.01.2002: the lines are preallocated from the size of the file.
        m_lines.reserve(text.size() / 80);
        m_lines.increment() = text.size() / 160;
    }

    detectFormat(text);
    const std::size_t reusable = m_lines.size();
    const std::size_t lineCount = readLines(text, load, reusable);

    // A refreshed text of fewer lines drops the last ones, unless an empty text replaces one empty line.
    const bool keepsTheEmptyLine = text.empty() && reusable == 1 && m_lines[0].length() == 0;
    if (load.refresh && lineCount < reusable && !keepsTheEmptyLine) {
        m_lines.reduce(lineCount);
    }

    const std::size_t lineCountAfter = m_lines.size();
    if (lineCountAfter != lineCountBefore) {
        Notify_ChangedLinesQuantity((std::max)(0, LengthOf((std::min)(lineCountAfter, lineCountBefore)) - 1),
                                    LengthOf(lineCountAfter) - LengthOf(lineCountBefore));
    }

    // invalidate all views
    if (load.external) {
        Notify_ChangedLines(0, LengthOf(lineCountAfter) - 1);
    }

    // reset undo and scaner
    if (load.external || lineCountAfter != lineCountBefore) {
        partialClear();
    }

    m_lines.increment() = incrementBefore;
}

// The line ends of the text are those of its first line end: "\n\r" Mac, "\n" Unix, "\r\n" Dos. A first line
// end that is a lone '\r' reads as Dos, and the format of the storage stays.
void Storage::detectFormat(std::string_view text)
{
    m_loadedFormat = EFileFormat::Dos;

    const std::size_t end = text.find_first_of("\r\n");
    if (end == std::string_view::npos) {
        return;
    }
    const bool hasNext = end + 1 < text.size();
    if (text[end] == '\n') {
        m_loadedFormat = hasNext && text[end + 1] == '\r' ? EFileFormat::Mac : EFileFormat::Unix;
        m_fileFormat = m_loadedFormat;
    } else if (hasNext && text[end + 1] == '\n') {
        m_fileFormat = EFileFormat::Dos;
    }
}

// 20.11.2003: either character of the line end ends a line (a lone '\n' in a Dos file), and the second
// character right after one of them belongs to that line end. Unix has a single character: a zero byte of
// the text is not a line end (10.05.2021).
std::size_t Storage::readLines(std::string_view text, TextLoad load, std::size_t reusable)
{
    const bool truncate = GetSettings().GetTruncateSpaces();
    const LineEndChars endChars = CharsOf(LineEndOf(m_loadedFormat));

    std::size_t index = 0;
    std::size_t start = 0;
    for (std::size_t pos = 0; pos < text.size(); ++pos) {
        if (text[pos] != endChars.first && (endChars.second == '\0' || text[pos] != endChars.second)) {
            continue;
        }
        storeLoadedLine(LoadedLine{text.substr(start, pos - start), index++}, load, reusable, truncate);
        if (endChars.second != '\0' && pos + 1 < text.size() && text[pos + 1] == endChars.second) {
            ++pos;
        }
        start = pos + 1;
    }

    // A text that ends with a line end ends with an empty line, as the editor shows it and saves it back.
    if (start < text.size() || index > 0) {
        storeLoadedLine(LoadedLine{text.substr(start), index++}, load, reusable, truncate);
    }
    return index;
}

void Storage::storeLoadedLine(const LoadedLine& loaded, TextLoad load, std::size_t reusable, bool truncate)
{
    StorageStringA line;
    if (load.useBuffer) {
        line.assign_static(loaded.text.data(), loaded.text.size());
    } else {
        line.assign(loaded.text.data(), loaded.text.size());
    }
    if (truncate) {
        line.truncate();
    }

    if (load.refresh && loaded.index < reusable) {
        m_lines[loaded.index].assign(line);
        return;
    }
    giveNewId(line.tag);
    m_lines.push_back(line);
}

EFileFormat Storage::effectiveFormat() const
{
    if (m_fileFormat == EFileFormat::Default) {
        return m_loadedFormat == EFileFormat::Default ? EFileFormat::Dos : m_loadedFormat;
    }
    return m_fileFormat == EFileFormat::Unix || m_fileFormat == EFileFormat::Mac ? m_fileFormat
                                                                                 : EFileFormat::Dos;
}

std::string_view Storage::lineEnd() const
{
    return LineEndOf(effectiveFormat());
}

const wchar_t* Storage::GetFileFormatName() const
{
    switch (effectiveFormat()) {
    case EFileFormat::Unix:
        return L" Unix ";
    case EFileFormat::Mac:
        return L" Mac ";
    default:
        return L" Dos ";
    }
}

std::size_t Storage::GetTextLengthA() const
{
    if (m_lines.size() == 0) {
        return 0;
    }
    std::size_t length = (m_lines.size() - 1) * lineEnd().size();
    for (std::size_t line = 0; line < m_lines.size(); ++line) {
        length += m_lines[line].length();
    }
    return length;
}

std::string Storage::GetTextA() const
{
    std::string text;
    text.reserve(GetTextLengthA());
    for (std::size_t line = 0; line < m_lines.size(); ++line) {
        if (line != 0) {
            text.append(lineEnd());
        }
        const StorageStringA& bytes = m_lines[line];
        text.append(bytes.data(), bytes.length());
    }
    return text;
}

std::wstring Storage::GetTextW() const
{
    const std::wstring wideEnds = Widened(lineEnd());
    std::wstring text;
    for (int line = 0; line < GetLineCount(); ++line) {
        if (line != 0) {
            text.append(wideEnds);
        }
        text.append(wideLine(line));
    }
    return text;
}

int Storage::GetLineLengthW(int line) const
{
    const StorageStringA& bytes = lineAt(line);
    if (bytes.length() == 0) {
        return 0;
    }
    return ::MultiByteToWideChar(static_cast<UINT>(m_codepage), 0, bytes.data(), LengthOf(bytes.length()),
                                 nullptr, 0);
}

wchar_t Storage::GetCharW(int line, int pos) const
{
    return wideLine(line).at(static_cast<std::size_t>(pos));
}

std::string_view Storage::GetLineA(int line) const
{
    const StorageStringA& bytes = lineAt(line);
    return {bytes.data(), bytes.length()};
}

void Storage::GetLineW(int line, OEStringW& str) const
{
    GetLineW(line, str, m_codepage);
}

// Decoded into the buffer of `str`, which the views reuse line after line: no other copy of the line is made.
void Storage::GetLineW(int line, OEStringW& str, int codepage) const
{
    const StorageStringA& bytes = lineAt(line);
    const int length = LengthOf(bytes.length());
    wchar_t* buffer = str.reserve(bytes.length() + 1);
    const int decoded =
        ::MultiByteToWideChar(static_cast<UINT>(codepage), 0, bytes.data(), length, buffer, length);
    str.set_length(static_cast<std::size_t>((std::max)(decoded, 0)));
}

std::wstring Storage::wideLine(int line) const
{
    const StorageStringA& bytes = lineAt(line);
    if (bytes.length() == 0) {
        return {};
    }
    std::wstring text(bytes.length(), L'\0');
    const int decoded = ::MultiByteToWideChar(static_cast<UINT>(m_codepage), 0, bytes.data(),
                                              LengthOf(bytes.length()), text.data(), LengthOf(text.size()));
    text.resize(static_cast<std::size_t>((std::max)(decoded, 0)));
    return text;
}

std::string Storage::encode(std::wstring_view text) const
{
    return encode(text, m_codepage);
}

// Four bytes per UTF-16 unit is room enough for every code page. A conversion fails only for a code page that
// Windows does not know: the line is not replaced by an empty one, the edit is refused.
std::string Storage::encode(std::wstring_view text, int codepage)
{
    if (text.empty()) {
        return {};
    }
    std::string bytes(text.size() * 4, '\0');
    const int length =
        ::WideCharToMultiByte(static_cast<UINT>(codepage), 0, text.data(), static_cast<int>(text.size()),
                              bytes.data(), LengthOf(bytes.size()), nullptr, nullptr);
    if (length <= 0) {
        throw std::runtime_error("The text cannot be encoded in the code page " + std::to_string(codepage) +
                                 ".");
    }
    bytes.resize(static_cast<std::size_t>(length));
    return bytes;
}

void Storage::storeLine(int line, std::wstring_view text)
{
    const std::string bytes = encode(text);
    lineAt(line).assign(bytes.data(), bytes.size());
}

} // namespace OpenEditor
