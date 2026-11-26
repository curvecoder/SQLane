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

#include <cassert>
#include <climits>

namespace OpenEditor {

// A stamp taken from a Sequence: the storage stamps every edit and every new line, the undo stack every
// group, so that a reader can tell whether anything changed since it took its copy. A default one holds
// NONE_VAL, which no sequence reaches before wrapping around: it matches no stamp, and reads as "never
// taken".
class SequenceId {
public:
    static constexpr unsigned int NONE_VAL = UINT_MAX;
    // A sequence still at START_VAL has stamped nothing: the documents tell an untouched new one by it.
    static constexpr unsigned int START_VAL = 1000U;

    SequenceId() = default;

    [[nodiscard]] bool operator==(const SequenceId& other) const { return m_id == other.m_id; }
    [[nodiscard]] bool operator!=(const SequenceId& other) const { return m_id != other.m_id; }
    // The number of stamps between two of them. Unsigned: an earlier one minus a later one wraps around.
    [[nodiscard]] unsigned int operator-(const SequenceId& other) const { return m_id - other.m_id; }
    [[nodiscard]] unsigned int ToUInt() const { return m_id; }

protected:
    explicit SequenceId(unsigned int start) : m_id(start) {}

    unsigned int GetNextVal()
    {
        assert(m_id >= START_VAL);
        return ++m_id;
    }

    void Restart() { m_id = START_VAL; }

private:
    unsigned int m_id = NONE_VAL;
};

// The source of the stamps. Neither copied nor moved: two of them would hand out the same stamps.
class Sequence : public SequenceId {
public:
    Sequence() : SequenceId(START_VAL) {}
    ~Sequence() = default;
    Sequence(const Sequence&) = delete;
    Sequence& operator=(const Sequence&) = delete;
    Sequence(Sequence&&) = delete;
    Sequence& operator=(Sequence&&) = delete;

    void Reset() { Restart(); }
    using SequenceId::GetNextVal;

    Sequence& operator++()
    {
        GetNextVal();
        return *this;
    }
};

} // namespace OpenEditor
