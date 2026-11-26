/*
    Copyright (C) 2002 Aleksey Kochetov

    This program is free software; you can redistribute it and/or
 * modify
    it under the terms of the GNU General Public License as published by
    the Free Software
 * Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program
 * is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied
 * warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public
 * License for more details.

    You should have received a copy of the GNU General Public License
    along
 * with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330,
 * Boston, MA  02111-1307  USA
*/

#pragma once

#include "OpenEditor/DelimitersMap.h"
#include "OpenEditor/MultilineQuotesScanner.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace OpenEditor {

// What the search reads and edits: the editor's storage, or a test's text.
class SearchTarget : public LineSource {
public:
    // Open from its creation to its destruction.
    class Scope {
    public:
        virtual ~Scope() = default;

    protected:
        Scope() = default;
        Scope(const Scope&) = default;
        Scope(Scope&&) = default;
        Scope& operator=(const Scope&) = default;
        Scope& operator=(Scope&&) = default;
    };

    // Word boundaries for the whole-words option.
    [[nodiscard]] virtual const DelimitersMap& Delimiters() const = 0;
    // One edit, undone on its own outside a GroupEdits scope.
    virtual void ReplaceInLine(int line, int from, int to, std::wstring_view text) = 0;
    virtual void BookmarkLine(int line) = 0;
    // The edits made while the scope is open are undone together.
    [[nodiscard]] virtual std::unique_ptr<Scope> GroupEdits() = 0;
    // The views are told nothing while the scope is open, and are redrawn whole when it closes. When
    // `undoable`, undoing the edits made meanwhile redraws them whole again.
    [[nodiscard]] virtual std::unique_ptr<Scope> SuspendNotifications(bool undoable) = 0;
};

enum class ESearchBatch : std::uint8_t { Count, Mark, Replace };

// One search step: where it starts, and where the match was found.
struct FindCtx {
    // in-out: the text searched first, then the one the match was found in.
    SearchTarget* m_storage = nullptr;
    // in-out: the selection the search starts from, then the match.
    int m_line = 0;
    int m_start = 0;
    int m_end = 0;
    // in: whether the search goes on from the other end of the text.
    bool m_thruEof = true;
    // in: whether a selection that is itself a match is stepped over.
    bool m_skipFirstNull = true;
    // out: the search went past the end (or the start) of a text.
    bool m_eofPassed = false;
    // in: the replacement.
    std::wstring m_text;
    // in: toward the start of the text (Find Previous). The searcher is shared by every text and keeps no
    // direction: a modeless dialog lets another view search between two steps of this one
    // (md/editor_search_modeless_conversion_plan.md, steps 1 and 2.5).
    bool m_backward = false;
};

struct SearchOptions {
    bool wholeWords = false;
    bool matchCase = false;
    bool regExpr = false;
    // Find goes on in the other attached texts.
    bool searchAll = false;
};

struct BatchResult {
    int count = 0;
    // The last replacement made in the text the batch started from, when there is one.
    bool replaced = false;
    int line = 0;
    int start = 0;
    int end = 0;
    // The line of each replacement made in the text the batch started from, never one of another text:
    // the caller reveals them, and `line` alone would leave earlier edits behind a fold that never opened
    // (md/CodeFolding.md D8).
    std::vector<int> changedLines;
};

// The compiled expression, defined with the searcher.
class SearchPattern;

// Find, replace, count and mark, in plain text or with a POSIX regular expression (extended syntax), over
// one text or every attached one.
class Searcher {
public:
    Searcher();
    ~Searcher();
    Searcher(const Searcher&) = delete;
    Searcher(Searcher&&) = delete;
    Searcher& operator=(const Searcher&) = delete;
    Searcher& operator=(Searcher&&) = delete;

    // The texts "search all" walks, in the order they were attached. Attaching twice is attaching once.
    void Attach(SearchTarget* target);
    void Detach(SearchTarget* target);

    [[nodiscard]] bool IsTextEmpty() const;
    [[nodiscard]] const std::wstring& GetText() const;
    void SetText(std::wstring text);
    void SetOptions(const SearchOptions& options);
    // The "n of m" counter marks a per-text count when "search all" is on (md/editor_search_modeless_
    // conversion_plan.md, step 3.2).
    [[nodiscard]] bool IsSearchAll() const;

    // An invalid expression throws Common::AppException on the first search after SetText or SetOptions.
    bool Find(FindCtx& ctx) const;
    // Replaces the selection when it is a match. A replacement holding a line break throws
    // Common::AppException.
    bool Replace(FindCtx& ctx) const;
    // Every match from the top of `target`, and of the other texts with "search all". A replacement batch
    // is undone in one step per text.
    BatchResult DoBatch(SearchTarget& target, const std::wstring& replacement, ESearchBatch mode) const;

private:
    [[nodiscard]] const SearchPattern& Pattern() const;
    [[nodiscard]] std::vector<SearchTarget*> SearchOrder(const FindCtx& ctx) const;
    void ApplyToMatch(FindCtx& ctx, ESearchBatch mode, const SearchTarget& first, BatchResult& result) const;

    std::wstring m_text;
    SearchOptions m_options;
    // Compiled on the first search, kept until the text or the options change, even when compiling
    // failed (see SearchPattern).
    mutable std::unique_ptr<SearchPattern> m_pattern;
    std::vector<SearchTarget*> m_targets;
};

} // namespace OpenEditor
