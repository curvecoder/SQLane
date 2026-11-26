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

#include "OpenEditor/SequenceId.h"

#include <cstddef>
#include <stdexcept>
#include <vector>

namespace OpenEditor {

// What the language support says about one buffer line, drawn in the gutter: syntax error, nesting, and
// whether the parse reached it at all.
struct LineStatus {
    bool syntaxError = false;
    int beginCounter = 0;
    int endCounter = 0;
    int level = 0;

    // True for a buffer line the language support never PARSED, because the parse
    // stopped short of the end of the buffer on a configured limit
    // (PlSqlFileMaxLines / PlSqlFileMaxTokens). ToDoNotes 107 step 4, answering
    // note 102's gutter question.
    //
    // It exists because the four fields above cannot express it. They are filled by
    // a walk over the syntax tree, and a line past the cut is in no subtree, so it
    // keeps these defaults - level 0, syntaxError false - which is precisely how a
    // CLEAN TOP-LEVEL line reads. The gutter then renders the tail as valid
    // top-level code, and under truncation that is not a transient "parse still
    // running" state but the permanent one: the parse is finished and will never
    // look at those lines. This flag is the difference between "no structure here"
    // and "nothing is known about here".
    //
    // Deliberately NOT accompanied by a level. Extending the last parsed line's
    // level into the tail would assert knowledge the parse does not have and would
    // draw as a real indent guide - a worse lie than the blank. Consumers paint the
    // band instead of the guides.
    bool unparsed = false;

    // True on the FIRST unparsed line only, and only when that line falls inside
    // the window the map was filled for. It marks the cut itself, so the gutter can
    // draw one boundary rule where the parsed text ends rather than banded or
    // unbanded rows everywhere. Not set when the window starts below the cut, or a
    // view scrolled wholly into the tail would stamp its own top row and the
    // marker would appear to travel as the user scrolls.
    bool unparsedBoundary = false;
};

// A run of buffer lines: the ones a view shows, or the whole buffer.
struct LineWindow {
    int firstLine = 0;
    int count = 0;
};

// The statuses of the lines a view shows, indexed by buffer line. The view keeps one and asks the language
// support to fill it; the provider and its stamp let the support skip a refill when neither the window nor
// the text changed since.
class LineStatusMap {
public:
    LineStatusMap() = default;
    ~LineStatusMap() = default;
    LineStatusMap(const LineStatusMap&) = delete;
    LineStatusMap& operator=(const LineStatusMap&) = delete;
    LineStatusMap(LineStatusMap&&) = delete;
    LineStatusMap& operator=(LineStatusMap&&) = delete;

    // Untouched statuses for the lines of the window. The provider and its stamp are kept.
    void Reset(LineWindow window)
    {
        m_baseLine = window.firstLine;
        m_lines.assign(static_cast<std::size_t>(window.count), LineStatus{});
    }

    // Throws std::out_of_range for a line outside the window.
    [[nodiscard]] LineStatus& operator[](int line) { return m_lines[IndexOf(line)]; }
    [[nodiscard]] const LineStatus& operator[](int line) const { return m_lines[IndexOf(line)]; }

    [[nodiscard]] int GetBaseLine() const { return m_baseLine; }
    [[nodiscard]] int GetLineCount() const { return static_cast<int>(m_lines.size()); }

    void SetProviderAction(const void* provider, SequenceId providerAction)
    {
        m_provider = provider;
        m_providerAction = providerAction;
    }

    // A new map matches no provider and no stamp, which no language support passes.
    [[nodiscard]] bool IsSameProviderAction(const void* provider, SequenceId providerAction) const
    {
        return m_provider == provider && m_providerAction == providerAction;
    }

private:
    [[nodiscard]] std::size_t IndexOf(int line) const
    {
        const long long offset = static_cast<long long>(line) - m_baseLine;
        if (offset < 0 || offset >= static_cast<long long>(m_lines.size())) {
            // The message of the container this map used before, which named its owner.
            throw std::out_of_range("invalid vector<T> subscript, class::object = LineStatusMap");
        }
        return static_cast<std::size_t>(offset);
    }

    int m_baseLine = -1;
    std::vector<LineStatus> m_lines;
    const void* m_provider = nullptr;
    SequenceId m_providerAction;
};

} // namespace OpenEditor
