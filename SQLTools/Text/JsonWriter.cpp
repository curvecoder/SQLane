/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2004 Aleksey Kochetov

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

#include "JsonWriter.h"

#include <cstddef>
#include <ios>
#include <ostream>
#include <streambuf>
#include <string>
#include <string_view>

namespace Text {

namespace {

// Buffer this long before touching the stream: the nine existing streamers do one `m_stream <<`
// per cell, which at the plan's ~14 M-cell ceiling is ~14 M virtual calls on the hot path.
constexpr std::size_t kFlushAt = std::size_t{8} * 1024U;

constexpr unsigned kReplacement = 0xFFFDU;
constexpr std::string_view kReplacementUtf8 = "\xEF\xBF\xBD";
constexpr std::string_view kHexDigits = "0123456789abcdef";

unsigned ByteAt(std::string_view text, std::size_t pos)
{
    return static_cast<unsigned char>(text.at(pos));
}

bool IsContinuation(unsigned byte)
{
    return (byte & 0xC0U) == 0x80U;
}

void AppendHex4(std::string& out, unsigned value)
{
    out += "\\u";
    out += kHexDigits.at((value >> 12U) & 0xFU);
    out += kHexDigits.at((value >> 8U) & 0xFU);
    out += kHexDigits.at((value >> 4U) & 0xFU);
    out += kHexDigits.at(value & 0xFU);
}

// --- UTF-8 decoding ------------------------------------------------------------------------------

// A decoded code point and the bytes it consumed; length is always at least 1 so the caller advances.
struct DecodedCodePoint {
    unsigned value;
    std::size_t length;
};

// The sequence length a multi-byte lead announces and the payload bits it carries; length 0 when the
// byte cannot open a sequence: 0x80-0xBF is a stray continuation, 0xC0/0xC1 only start an overlong
// form, 0xF5-0xFF never appear.
struct LeadByte {
    std::size_t length;
    unsigned bits;
};

LeadByte ClassifyLead(unsigned lead)
{
    if (lead >= 0xC2U && lead <= 0xDFU) {
        return {2, (lead & 0x1FU) << 6U};
    }
    if (lead >= 0xE0U && lead <= 0xEFU) {
        return {3, (lead & 0x0FU) << 12U};
    }
    if (lead >= 0xF0U && lead <= 0xF4U) {
        return {4, (lead & 0x07U) << 18U};
    }
    return {0, 0};
}

// Table 3-7 of the Unicode standard: four leads restrict the range of their second byte. Without this
// test the decoder would accept overlongs (E0, F0), encoded surrogates (ED) and code points above
// U+10FFFF (F4) as valid.
bool HasWellFormedSecondByte(std::string_view sequence)
{
    const unsigned second = ByteAt(sequence, 1);
    switch (ByteAt(sequence, 0)) {
    case 0xE0U:
        return second >= 0xA0U;
    case 0xEDU:
        return second <= 0x9FU;
    case 0xF0U:
        return second >= 0x90U;
    case 0xF4U:
        return second <= 0x8FU;
    default:
        return true;
    }
}

DecodedCodePoint DecodeUtf8(std::string_view text, std::size_t pos)
{
    const unsigned lead = ByteAt(text, pos);
    if (lead < 0x80U) {
        return {lead, 1};
    }

    const LeadByte announced = ClassifyLead(lead);
    if (announced.length == 0) {
        // Consume one byte so a following valid sequence still decodes.
        return {kReplacement, 1};
    }

    unsigned value = announced.bits;
    std::size_t count = 1;
    while (count < announced.length && pos + count < text.size() &&
           IsContinuation(ByteAt(text, pos + count))) {
        const auto shift = static_cast<unsigned>(6 * (announced.length - 1 - count));
        value |= (ByteAt(text, pos + count) & 0x3FU) << shift;
        ++count;
    }

    // Unicode "maximal subpart" recovery: one truncated sequence yields one U+FFFD, never one per
    // surviving byte. A cut is the normal case - LOBs truncate at StringLimit.
    if (count < announced.length || !HasWellFormedSecondByte(text.substr(pos, count))) {
        return {kReplacement, count};
    }
    return {value, count};
}

// --- Escaping ------------------------------------------------------------------------------------

void AppendEscapedAscii(char c, std::string& out)
{
    switch (c) {
    case '\"':
        out += "\\\"";
        break;
    case '\\':
        out += "\\\\";
        break;
    case '\b':
        out += "\\b";
        break;
    case '\f':
        out += "\\f";
        break;
    case '\n':
        out += "\\n";
        break;
    case '\r':
        out += "\\r";
        break;
    case '\t':
        out += "\\t";
        break;
    default:
        // A raw control character is invalid JSON, so everything below U+0020 that has no short form
        // goes out as \u00XX. U+007F is legal raw and is left alone.
        if (static_cast<unsigned char>(c) < 0x20U) {
            AppendHex4(out, static_cast<unsigned char>(c));
        } else {
            out += c;
        }
    }
}

// `source` is the UTF-8 sequence that decoded to `codePoint`, copied when it can go out verbatim.
void AppendEscapedNonAscii(unsigned codePoint, std::string_view source, std::string& out)
{
    if (codePoint == kReplacement) {
        // A genuine U+FFFD and a substituted one are indistinguishable; both emit the canonical three
        // bytes, since copying the input would put invalid UTF-8 into the output.
        out += kReplacementUtf8;
        return;
    }
    if (codePoint == 0x2028U || codePoint == 0x2029U) {
        // Legal JSON, but both are line terminators to JavaScript and break a consumer that inlines
        // the string into source.
        AppendHex4(out, codePoint);
        return;
    }
    if (codePoint <= 0xFFFFU) {
        out += source;
        return;
    }

    // Above the BMP: a matched surrogate pair. Raw four-byte UTF-8 is equally legal and smaller, but
    // section 2.2 locks the pair form, and an unpaired surrogate would be invalid JSON.
    const unsigned offset = codePoint - 0x10000U;
    AppendHex4(out, 0xD800U + (offset >> 10U));
    AppendHex4(out, 0xDC00U + (offset & 0x3FFU));
}

// --- RFC 8259 number grammar ---------------------------------------------------------------------
// number = [minus] int [frac] [exp]; each Scan* function consumes one production at `pos` and answers
// whether it is well formed. An optional production that is absent is well formed.

bool IsDigit(char c)
{
    return c >= '0' && c <= '9';
}

bool IsAt(std::string_view text, std::size_t pos, char c)
{
    return pos < text.size() && text.at(pos) == c;
}

// 1*DIGIT: false when no digit is there.
bool ScanDigits(std::string_view text, std::size_t& pos)
{
    const std::size_t start = pos;
    while (pos < text.size() && IsDigit(text.at(pos))) {
        ++pos;
    }
    return pos != start;
}

// int = zero / (digit1-9 *DIGIT): "01" is not a JSON number, nor a leading '+' or a bare '.'.
bool ScanInt(std::string_view text, std::size_t& pos)
{
    if (IsAt(text, pos, '0')) {
        ++pos;
        return true;
    }
    return ScanDigits(text, pos);
}

// frac = decimal-point 1*DIGIT
bool ScanFraction(std::string_view text, std::size_t& pos)
{
    if (!IsAt(text, pos, '.')) {
        return true;
    }
    ++pos;
    return ScanDigits(text, pos);
}

// exp = e [minus / plus] 1*DIGIT
bool ScanExponent(std::string_view text, std::size_t& pos)
{
    if (!IsAt(text, pos, 'e') && !IsAt(text, pos, 'E')) {
        return true;
    }
    ++pos;
    if (IsAt(text, pos, '+') || IsAt(text, pos, '-')) {
        ++pos;
    }
    return ScanDigits(text, pos);
}

} // namespace

JsonWriter::JsonWriter(std::ostream& out, int indent) : m_out(out), m_indent(indent)
{
    m_buf.reserve(kFlushAt + 1024U);
}

JsonWriter::~JsonWriter()
{
    try {
        Flush();
    } catch (const std::ios_base::failure&) {
        // Thrown only when the owner set an exception mask on the stream. A destructor cannot pass it
        // on; the stream keeps its badbit, so an owner that checks the stream still sees the failure.
    }
}

void JsonWriter::Put(std::string_view text)
{
    m_buf += text;
    if (m_buf.size() >= kFlushAt) {
        Flush();
    }
}

void JsonWriter::Put(char c)
{
    m_buf += c;
    if (m_buf.size() >= kFlushAt) {
        Flush();
    }
}

void JsonWriter::Flush()
{
    if (m_buf.empty()) {
        return;
    }

    std::streambuf* const target = m_out.rdbuf();
    if (target == nullptr) {
        m_out.setstate(std::ios::badbit);
        m_buf.clear();
        return;
    }

    // sputn on the streambuf, not `m_out <<`: one virtual call for the whole buffer, no sentry. It
    // does not set stream state, so a short write must become badbit or good() means nothing.
    const auto want = static_cast<std::streamsize>(m_buf.size());
    const std::streamsize got = target->sputn(m_buf.data(), want);
    if (got != want) {
        m_out.setstate(std::ios::badbit);
    }

    m_buf.clear();
}

void JsonWriter::WriteIndent()
{
    if (m_indent <= 0) {
        return;
    }

    // Depth is m_stack.size(), not a separate counter, so it cannot drift out of step with the
    // frames it is supposed to describe.
    m_buf.append(static_cast<std::size_t>(m_indent) * m_stack.size(), ' ');
    if (m_buf.size() >= kFlushAt) {
        Flush();
    }
}

void JsonWriter::Separate()
{
    if (m_stack.empty()) {
        return; // a value at the document root needs no separator
    }

    Frame& frame = m_stack.back();
    if (frame.m_afterKey) {
        frame.m_afterKey = false; // the value follows its key on the same line, even when pretty
    } else {
        if (frame.m_needComma) {
            Put(',');
        }
        if (m_indent >= 0) {
            Put('\n');
            WriteIndent();
        } else if (!frame.m_isObject) {
            Put('\n'); // compact: one array element per line, objects stay inline
        }
    }
    frame.m_needComma = true;
}

void JsonWriter::BeginObject()
{
    Separate(); // separates this object within its parent, before the push
    Put('{');
    m_stack.emplace_back(true);
}

void JsonWriter::BeginArray()
{
    Separate();
    Put('[');
    m_stack.emplace_back(false);
}

void JsonWriter::EndContainer(char close)
{
    if (m_stack.empty()) {
        return; // unbalanced call: drop it rather than corrupt the stream
    }

    const Frame frame = m_stack.back();
    m_stack.pop_back();

    // A non-empty container closes on its own line: indented to the parent depth now that this frame
    // is popped, bare when compact and an array. An empty one stays on one line as {} or [].
    if (frame.m_needComma && (m_indent >= 0 || !frame.m_isObject)) {
        Put('\n');
        WriteIndent();
    }
    Put(close);
}

void JsonWriter::EndObject()
{
    EndContainer('}');
}

void JsonWriter::EndArray()
{
    EndContainer(']');
}

void JsonWriter::WriteQuoted(const std::string& utf8)
{
    Put('\"');
    m_scratch.clear(); // reused across cells: no allocation per value
    Escape(utf8, m_scratch);
    Put(m_scratch);
    Put('\"');
}

void JsonWriter::Key(const std::string& utf8)
{
    Separate();
    WriteQuoted(utf8);
    Put(':');
    if (m_indent >= 0) {
        Put(' ');
    }

    // Only an object can have members. A Key() inside an array is caller misuse; leaving afterKey
    // clear there means the following value is still comma-separated instead of being glued on.
    if (!m_stack.empty() && m_stack.back().m_isObject) {
        m_stack.back().m_afterKey = true;
    }
}

void JsonWriter::String(const std::string& utf8)
{
    Separate();
    WriteQuoted(utf8);
}

void JsonWriter::Null()
{
    Separate();
    Put("null");
}

void JsonWriter::RawNumber(const std::string& canonical)
{
    Separate();

    // Verbatim when legal, quoted otherwise. A safety net, not the route for a non-finite real:
    // JD11 has the streamer emit "NaN" / "Infinity" / "-Infinity" itself.
    if (IsJsonNumber(canonical)) {
        Put(canonical);
    } else {
        WriteQuoted(canonical);
    }
}

void JsonWriter::Escape(const std::string& utf8, std::string& out)
{
    const std::string_view text = utf8;
    for (std::size_t pos = 0; pos < text.size();) {
        const DecodedCodePoint decoded = DecodeUtf8(text, pos);
        if (decoded.value < 0x80U) {
            AppendEscapedAscii(static_cast<char>(decoded.value), out);
        } else {
            AppendEscapedNonAscii(decoded.value, text.substr(pos, decoded.length), out);
        }
        pos += decoded.length;
    }
}

bool JsonWriter::IsJsonNumber(const std::string& s)
{
    const std::string_view text = s;
    std::size_t pos = 0;
    if (IsAt(text, pos, '-')) {
        ++pos;
    }
    return ScanInt(text, pos) && ScanFraction(text, pos) && ScanExponent(text, pos) && pos == text.size();
}

} // namespace Text
