/*
    Copyright (C) 2002,2011 Aleksey Kochetov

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

#pragma once

#include <algorithm>
#include <climits>
#include <cstddef>
#include <cwctype>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace Common {

// A line of text of the editor. Copies share their characters until one of them changes (copy on write): the
// undo history and the line arrays copy lines far more often than they edit them.
//
// A string can also point to text it does not own (assign_static): a file loaded in place, a parser's buffer.
// Its owner keeps that text alive and unchanged while strings point to it; a string never writes into it, and
// copies it into a buffer of its own before a change.
//
// Line arrays move their elements by copying their bytes (Common::QuickArray): every member is relocatable
// that way, none points into the object itself.
template <typename T = char> class OEString {
public:
    using size_type = std::size_t;

    // The longest text; as a length argument of assign and insert, it means "up to the terminator".
    static constexpr size_type maxlen = INT_MAX - 1;

    OEString() = default;
    OEString(const OEString& other) = default;
    OEString(OEString&& other) noexcept
        : m_owned(std::move(other.m_owned)), m_text(std::exchange(other.m_text, {}))
    {
    }
    explicit OEString(const T* str, size_type len = maxlen) { assign(str, len); }
    ~OEString() = default;

    OEString& operator=(const OEString& other) = default;
    OEString& operator=(OEString&& other) noexcept
    {
        m_owned = std::move(other.m_owned);
        m_text = std::exchange(other.m_text, {});
        return *this;
    }

    [[nodiscard]] T at(size_type pos) const
    {
        if (pos >= length()) {
            ThrowOutOfRange("OEString<T>::at");
        }
        return m_text[pos];
    }

    // Not terminated; null for a string that never had text, or whose text was released.
    [[nodiscard]] const T* data() const noexcept { return m_text.data(); }
    [[nodiscard]] T last() const { return at(length() - 1); }
    [[nodiscard]] size_type size() const noexcept { return m_text.size(); }
    [[nodiscard]] size_type length() const noexcept { return m_text.size(); }
    // 0 for a string without a buffer of its own: empty, or pointing to external text.
    [[nodiscard]] size_type capacity() const noexcept { return m_owned ? m_owned->size() : 0; }

    void cleanup() noexcept
    {
        m_owned.reset();
        m_text = {};
    }

    void assign(const OEString& other) { *this = other; }

    // exact: a buffer of exactly len characters instead of the next multiple of 16.
    void assign(const T* str, size_type len = maxlen, bool exact = false)
    {
        const std::basic_string_view<T> source = Source(str, len);
        if (source.empty()) {
            cleanup();
            return;
        }
        std::shared_ptr<std::vector<T>> previous;
        if (capacity() == 0 || source.size() > capacity() || IsShared()) {
            const size_type wanted = (std::max)(source.size(), capacity());
            // The old text is replaced: nothing of it moves to the new buffer.
            m_text = {};
            previous = Allocate(exact ? wanted : Rounded(wanted));
        }
        std::copy(source.begin(), source.end(), m_owned->begin());
        SetLength(source.size());
    }

    void assign_static(const T* str, size_type len)
    {
        if (len > maxlen) {
            ThrowTooLong();
        }
        m_owned.reset();
        m_text = std::basic_string_view<T>(str, len);
    }

    void append(T ch)
    {
        const size_type oldLength = length();
        const std::shared_ptr<std::vector<T>> previous = PrepareChange(oldLength + 1);
        (*m_owned)[oldLength] = ch;
        SetLength(oldLength + 1);
    }

    void append(const T* str, size_type len)
    {
        if (len > 0) {
            AppendText(std::basic_string_view<T>(str, len));
        }
    }

    void append(const OEString& other)
    {
        if (other.length() > 0) {
            AppendText(other.m_text);
        }
    }

    void insert(size_type pos, const T* str, size_type len = maxlen)
    {
        if (len == 0) {
            return;
        }
        if (pos > length()) {
            ThrowOutOfRange("OEString<T>::insert");
        }
        const std::basic_string_view<T> source = Source(str, len);
        if (source.empty()) {
            return;
        }
        const size_type oldLength = length();
        const std::shared_ptr<std::vector<T>> previous = PrepareChange(oldLength + source.size());
        const auto first = m_owned->begin();
        const auto at = std::next(first, Offset(pos));
        std::copy_backward(at, std::next(first, Offset(oldLength)),
                           std::next(first, Offset(oldLength + source.size())));
        std::copy(source.begin(), source.end(), at);
        SetLength(oldLength + source.size());
    }

    void replace(size_type pos, T ch)
    {
        if (pos >= length()) {
            ThrowOutOfRange("OEString<T>::replace");
        }
        const std::shared_ptr<std::vector<T>> previous = PrepareChange(length());
        (*m_owned)[pos] = ch;
    }

    void erase(size_type from, size_type count = maxlen)
    {
        if (from > length()) {
            ThrowOutOfRange("OEString<T>::erase");
        }
        if (from == length()) {
            return;
        }
        if (count >= length() - from) {
            EraseTail(from);
            return;
        }
        if (!m_owned && from == 0) {
            m_text.remove_prefix(count);
            return;
        }
        const size_type oldLength = length();
        const std::shared_ptr<std::vector<T>> previous = PrepareChange(oldLength);
        const auto first = m_owned->begin();
        std::copy(std::next(first, Offset(from + count)), std::next(first, Offset(oldLength)),
                  std::next(first, Offset(from)));
        SetLength(oldLength - count);
    }

    // Drops the trailing white space; the text itself, owned or external, is not written.
    void truncate()
    {
        while (!m_text.empty() && IsSpace(m_text.back())) {
            m_text.remove_suffix(1);
        }
    }

    // A writable buffer of its own, of at least len characters, that keeps the text; set_length then tells
    // how many characters the caller wrote.
    T* reserve(size_type len)
    {
        if (len < length()) {
            if (!m_owned || IsShared()) {
                Allocate(m_owned ? capacity() : Rounded(length()));
            }
            return m_owned->data();
        }
        if (len == 0) {
            cleanup();
            return nullptr;
        }
        Allocate(Rounded(len));
        return m_owned->data();
    }

    void set_length(size_type len)
    {
        if (len > capacity()) {
            ThrowTooLong();
        }
        if (m_owned) {
            SetLength(len);
        } else {
            m_text = m_text.substr(0, len);
        }
    }

private:
    using Buffer = std::shared_ptr<std::vector<T>>;

    // Buffers grow by 16 characters at a time.
    static constexpr size_type Granularity = 16;

    [[nodiscard]] bool IsShared() const noexcept { return m_owned.use_count() > 1; }

    // Before a change to a text of newLength characters: a buffer of its own, large enough. Returns the
    // buffer it replaced, that the caller keeps until it has read its source, which may be the old text.
    [[nodiscard]] Buffer PrepareChange(size_type newLength)
    {
        if (capacity() == 0 || newLength > capacity() || IsShared()) {
            return Allocate(Rounded((std::max)(newLength, capacity())));
        }
        return {};
    }

    // A new buffer of `capacity` characters, at least the length, holding the text. Returns the previous
    // buffer, for the callers that still read from it.
    Buffer Allocate(size_type capacity)
    {
        if (capacity + 1 > maxlen) {
            ThrowTooLong();
        }
        Buffer buffer = std::make_shared<std::vector<T>>(capacity);
        std::copy(m_text.begin(), m_text.end(), buffer->begin());
        const size_type kept = m_text.size();
        Buffer previous = std::exchange(m_owned, std::move(buffer));
        SetLength(kept);
        return previous;
    }

    void AppendText(std::basic_string_view<T> source)
    {
        const size_type oldLength = length();
        const Buffer previous = PrepareChange(oldLength + source.size());
        std::copy(source.begin(), source.end(), std::next(m_owned->begin(), Offset(oldLength)));
        SetLength(oldLength + source.size());
    }

    void EraseTail(size_type from)
    {
        if (from == 0) {
            cleanup();
        } else if (m_owned) {
            // The kept part moves to a buffer sized for it, which also leaves the copies their text.
            m_text = m_text.substr(0, from);
            Allocate(Rounded(from));
        } else {
            m_text = m_text.substr(0, from);
        }
    }

    // The text of an owned buffer: always its first characters.
    void SetLength(size_type len) { m_text = std::basic_string_view<T>(m_owned->data(), len); }

    [[nodiscard]] static std::basic_string_view<T> Source(const T* str, size_type len)
    {
        if (len != maxlen) {
            return {str, len};
        }
        const std::basic_string_view<T> terminated(str);
        if (terminated.size() > maxlen) {
            ThrowTooLong();
        }
        return terminated;
    }

    [[nodiscard]] static size_type Rounded(size_type len)
    {
        return (len + Granularity - 1) & ~(Granularity - 1);
    }

    [[nodiscard]] static std::ptrdiff_t Offset(size_type pos) { return static_cast<std::ptrdiff_t>(pos); }

    [[nodiscard]] static bool IsSpace(T ch)
    {
        if constexpr (std::is_same_v<T, wchar_t>) {
            return std::iswspace(static_cast<std::wint_t>(ch)) != 0;
        } else {
            // What isspace answers in every locale for ASCII. The bytes of a UTF-8 line above 0x7F were never
            // white space: as a signed char they are negative, and MSVC's isspace returns 0 for them.
            return ch == ' ' || (ch >= '\t' && ch <= '\r');
        }
    }

    [[noreturn]] static void ThrowTooLong() { throw std::runtime_error("OEString: data is too long."); }

    [[noreturn]] static void ThrowOutOfRange(const char* where)
    {
        throw std::out_of_range(std::string(where) + ": invalid subscript.");
    }

    Buffer m_owned;
    std::basic_string_view<T> m_text;
};

using OEStringA = OEString<char>;
using OEStringW = OEString<wchar_t>;

} // namespace Common
