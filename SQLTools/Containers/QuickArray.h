/*
    Copyright (C) 2002 Aleksey Kochetov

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
#include <cstddef>
#include <iterator>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Containers {

// The number of elements by which a QuickArray grows when it is full, 0 for the default growth.
struct GrowthStep {
    std::size_t items = 0;
};

// An array whose growth its owner chooses: the editor's storage reserves room for the lines of the file it
// loads, then grows by steps of thousands of lines, where the doubling of std::vector would hold up to twice
// the memory of a large file. Without a step, it grows by an eighth of its size, between 4 and 1024 elements.
// Every addition reserves first, so that the vector never grows on its own.
template <class T> class QuickArray {
public:
    using size_type = std::size_t;

    explicit QuickArray(size_type capacity = 0, GrowthStep step = {}) : m_growBy(step.items)
    {
        if (capacity > 0) {
            m_items.reserve((std::max)(capacity, MinStep));
        }
    }

    // The growth step in elements, 0 for the default growth.
    size_type& increment() noexcept { return m_growBy; }

    [[nodiscard]] size_type size() const noexcept { return m_items.size(); }
    [[nodiscard]] size_type capacity() const noexcept { return m_items.capacity(); }

    T& operator[](size_type i) { return m_items.at(i); }
    const T& operator[](size_type i) const { return m_items.at(i); }

    T& at(size_type i)
    {
        if (i >= size()) {
            ThrowOutOfRange();
        }
        return m_items.at(i);
    }

    [[nodiscard]] const T& at(size_type i) const
    {
        if (i >= size()) {
            ThrowOutOfRange();
        }
        return m_items.at(i);
    }

    T& last() { return m_items.back(); }

    // The element is taken by value: it may be one of this array, which growing would move.
    T& append(T elem)
    {
        Grow(1);
        return m_items.emplace_back(std::move(elem));
    }

    T& append()
    {
        Grow(1);
        return m_items.emplace_back();
    }

    T& push_back(T elem) { return append(std::move(elem)); }

    T& insert(T elem, size_type index = 0)
    {
        if (index > size()) {
            ThrowOutOfRange();
        }
        Grow(1);
        return *m_items.insert(Position(index), std::move(elem));
    }

    void insert(const QuickArray& array, size_type index = 0)
    {
        if (index > size()) {
            ThrowOutOfRange();
        }
        Grow(array.size());
        m_items.insert(Position(index), array.m_items.begin(), array.m_items.end());
    }

    // Grows to `items` elements, the new ones built by default; a smaller count does nothing.
    void expand(size_type items)
    {
        if (items > size()) {
            Grow(items - size());
            m_items.resize(items);
        }
    }

    // Erases up to `count` elements, fewer at the end of the array.
    void erase(size_type index, size_type count = 1)
    {
        if (index >= size()) {
            ThrowOutOfRange();
        }
        m_items.erase(Position(index), Position(index + (std::min)(count, size() - index)));
    }

    // Shrinks to `items` elements and keeps the capacity; a larger count does nothing.
    void reduce(size_type items = 0)
    {
        if (items < size()) {
            m_items.erase(Position(items), m_items.end());
        }
    }

    void clear() noexcept { m_items.clear(); }

    // Room for `items` elements, rounded up by the growth step.
    void reserve(size_type items)
    {
        if (items > size()) {
            Grow(items - size());
        }
    }

private:
    static constexpr size_type MinStep = 4;
    static constexpr size_type MaxStep = 1024;

    void Grow(size_type extra)
    {
        const size_type needed = size() + extra;
        if (needed <= capacity()) {
            return;
        }
        const size_type step = m_growBy != 0 ? m_growBy : std::clamp(size() / 8, MinStep, MaxStep);
        m_items.reserve((std::max)(capacity() + step, needed));
    }

    typename std::vector<T>::iterator Position(size_type index)
    {
        return std::next(m_items.begin(), static_cast<typename std::vector<T>::difference_type>(index));
    }

    [[noreturn]] static void ThrowOutOfRange() { throw std::out_of_range("invalid QuickArray<T> subscript"); }

    std::vector<T> m_items;
    size_type m_growBy;
};

} // namespace Containers
