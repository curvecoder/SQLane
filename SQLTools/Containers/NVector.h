/*
    Copyright (C) 2004 Aleksey Kochetov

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
#include <vector>
#include <deque>
#include <stdexcept>
#include <string>

// A bad subscript is reported through _THROW2, a macro the MSVC STL no longer provides and other
// libraries never did, so it is defined here for any build that has not already.
#ifndef _THROW2
#define _THROW2(x, y) do { throw (x(y)); } while (false)
#endif

namespace Containers
{

template<class T>
class nvector : public std::vector<T>
{
public:
    using size_type       = typename std::vector<T>::size_type;
    using value_type      = typename std::vector<T>::value_type;
    using reference       = typename std::vector<T>::reference;
    using const_reference = typename std::vector<T>::const_reference;

    explicit nvector (const char* name) : m_name(name) {}
    nvector (const char* name, size_type count) : std::vector<T>(count), m_name(name) {}
    nvector (const nvector& other) : std::vector<T>(other), m_name(other.m_name) {}
    // Moves are what a container of these relies on to grow; without them every move would copy.
    nvector (nvector&& other) noexcept = default;
    nvector& operator = (nvector&& other) noexcept = default;

    nvector& operator = (const nvector& other)
        {
            std::vector<T>::operator = (other);
            m_name = other.m_name;
            return *this;
        }

    const_reference at (size_type _Pos) const
		{	// subscript nonmutable sequence with checking
		    if (std::vector<T>::size() <= _Pos)
			    _Xran();
		    return std::vector<T>::operator[](_Pos);
		}

    reference at (size_type _Pos)
		{	// subscript mutable sequence with checking
		    if (std::vector<T>::size() <= _Pos)
			    _Xran();
		    return std::vector<T>::operator[](_Pos);
		}

private:
    const char* m_name;

	void _Xran() const
		{	// report an out_of_range error
            _THROW2(std::out_of_range, std::string("invalid vector<T> subscript, class::object = ") + m_name);
		}
};

template<class T>
class ndeque : public std::deque<T>
{
public:
    using size_type = typename std::deque<T>::size_type;
    using value_type = typename std::deque<T>::value_type;
    using reference = typename std::deque<T>::reference;
    using const_reference = typename std::deque<T>::const_reference;

    explicit ndeque (const char* name) : m_name(name) {}
    ndeque (const char* name, size_type count) : std::deque<T>(count), m_name(name) {}
    ndeque (const ndeque& other) : std::deque<T>(other), m_name(other.m_name) {}
    ndeque (ndeque&& other) = default; // std::deque does not promise a noexcept move
    ndeque& operator = (ndeque&& other) = default;

    ndeque& operator = (const ndeque& other)
        {
            std::deque<T>::operator = (other);
            m_name = other.m_name;
            return *this;
        }

    const_reference at (size_type _Pos) const
		{	// subscript nonmutable sequence with checking
		    if (std::deque<T>::size() <= _Pos)
			    _Xran();
		    return std::deque<T>::operator[](_Pos);
		}

    reference at (size_type _Pos)
		{	// subscript mutable sequence with checking
		    if (std::deque<T>::size() <= _Pos)
			    _Xran();
		    return std::deque<T>::operator[](_Pos);
		}

private:
    const char* m_name;

	void _Xran() const
		{	// report an out_of_range error
            _THROW2(std::out_of_range, std::string("invalid deque<T> subscript, class::object = ") + m_name);
		}
};

}; // namespace Containers
