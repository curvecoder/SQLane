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

#include "OpenEditor/Square.h"

#include <cstdint>
#include <string>
#include <vector>

namespace OpenEditor {

enum class EOutlineItemType : std::uint8_t {
    Block,
    Function,
    Procedure,
    Package,
    PackageBody,
    TypeBody,
    Type,                // CREATE TYPE ... AS OBJECT
    TypeMemberFunction,  // FUNCTION member/static/constructor spec inside a type
    TypeMemberProcedure, // PROCEDURE member/static/constructor spec inside a type
    Select,              // top-level SELECT / UNION leg
    FromClause,
    WhereClause,
    Comment, // a run of consecutive comment lines - folding only

    // Folding-only statement kinds (2026-09-23). Every one of these is a node
    // the PL/SQL parser ALREADY builds - they simply returned the base
    // EOutlineItemType::Unknown, fell to `default:` in the outline walk and were recursed
    // through, so they were transparent to BOTH consumers and nothing inside
    // them could fold. They are now emitted to the FOLD sink only, which
    // is what keeps the Code Outline pane showing exactly what it always
    // showed while folding gains every multiline IF / CASE / loop / DML /
    // cursor / trigger / generic statement in the file. Single-line ones are
    // not emitted at all (D10 would drop them anyway).
    //
    // Appended AFTER EOutlineItemType::Comment so that no existing enumerator changes value,
    // and still ahead of the EOutlineItemType::Unknown sentinel that FoldModel::FilterItems
    // uses to reject an item whose range cannot be trusted.
    If,         // IF .. END IF;
    Case,       // CASE .. END CASE; and the CASE .. END expression
    Loop,       // FOR / WHILE / bare LOOP .. END LOOP;
    Insert,     // INSERT
    Update,     // UPDATE
    Delete,     // DELETE
    OpenCursor, // OPEN cur [FOR ...];
    Trigger,    // CREATE [OR REPLACE] TRIGGER
    Statement,  // any other recognised statement: GRANT, ALTER, JAVA ...

    Merge, // MERGE INTO .. USING .. ON .. WHEN .. THEN .. ;

    Unknown // sentinel, keep last
};

// ONE outline walk, TWO products (md/CodeFolding.md section 3.1).
//
// The tree traversal has always had two consumers wanting opposite things
// from it, and for most of this feature's life they shared a single vector:
// the walk built a fully enriched item for every construct it saw, folding
// read geometry out of it and ignored the rest, and the pane read a
// `paneVisible` projection of it. That made the EXPENSIVE payload the common
// case and the cheap one the exception, which is the wrong way round -
// folding wants many more items than the pane does, so the enriched path ran
// over the LARGER set and was then thrown away for most of it. The cost could
// not be avoided either: folding is what keeps the walk warm
// (OEDocument.cpp:297-301 pulls the snapshot even with the pane hidden, which
// is what stops a hidden pane starving folding), so a CLOSED Code Outline pane
// still paid for every BuildNodeLabel and every ExtractSnippet on every
// keystroke and discarded all of it.
//
// They are separate models now, filled by the same walk:
//
//   FoldCandidate - geometry only. POD, no heap, and significantly MORE of
//                   them: anonymous blocks, comment runs, every multiline
//                   statement, and every SELECT leg at whatever depth it
//                   sits. This is all folding ever consumed - `label` had no
//                   reader anywhere in OEFolding.cpp, and neither did a
//                   column.
//   OutlineItem   - the enriched PANE entry: a display label plus geometry,
//                   built only for what the pane is allowed to list.
//
// The split is what makes the label work SKIPPABLE rather than merely
// discarded: PlSqlParseProduct::GetOutlineProducts takes the pane sink as a
// POINTER, and a null one means no label builder and no snippet extraction
// runs at all. PlSqlSupport passes null unless the pane is really going to
// look, which is where the saving comes from.
//
// What the STORED `paneVisible` field used to encode is now structural. It was
// false for EOutlineItemType::Block and EOutlineItemType::Comment and inherited by everything nested inside a
// block, so a subprogram that only became reachable through an anonymous DECLARE /
// BEGIN..END stayed out of the pane while becoming foldable. The same rule holds -
// the walk simply emits such an item to the fold sink and not to the pane one.
//
// Be precise about what was removed, because the NAME survives. Gone is the
// per-item field on OutlineItem and the read-time projection that filtered on it.
// Still very much present is `paneVisible` as a PARAMETER of the walk
// (GetOutlineItemsWithCtx and the Emit* helpers): it is the inherited answer to
// "may the pane show what this subtree produces", seeded true at the root and
// forced false by an anonymous block, and it is what each emit site tests before
// pushing to the pane sink. That is not a leftover - it is the mechanism.
//
// The difference is where the answer lives. It used to be recorded on the item and
// re-interpreted later by a reader, so the field and the vector the reader built
// could drift apart. Now it is consumed at the emit site and the only record of it
// is which sink the item landed in, so there is no stored flag left that could
// disagree with that. Grepping `paneVisible` therefore finds live code, not a
// fossil; what a grep will NOT find is any reader filtering on it after the fact.
//
// `rangeTrusted` is ToDoNotes 107 step 3. It says whether `pos` was measured
// from real syntax or invented by a parse that gave up early. Two ways the
// parse gives up, and both leave a range whose END is fiction:
//   - a construct FAILED. PlSqlAnalyzer::PutToken sets m_error and stops
//     feeding the tree (OEPlsSqlSyntax.cpp:311), then CloseAll force-closes
//     every node below level 1 with Colapse() and marks the level-1 unit
//     failed (OEPlsSqlSyntax.cpp:233-243). So the node carrying IsFailed() is
//     the enclosing top-level unit, while the items whose ends were actually
//     invented are the ones Colapse()d underneath it - which is why this flag
//     is per item rather than per snapshot.
//   - a configured LIMIT cut the parse short (PlSqlFileMaxLines /
//     PlSqlFileMaxTokens), so nothing past the cut was ever looked at.
// The walk stamps it false when the item's own subtree contains a failed
// node. Defaults to true, so every emit site that has nothing to say about
// trust - comment runs, whose extents come from real comment tokens the
// lexer recorded rather than from parse structure - keeps folding exactly as
// it did before this field existed.
//
// MEASUREMENT STATUS: measured, and the rule the transcript chose is CLAMP,
// NOT DROP - which is why this field has a reader in the folding layer and
// not a filter.
//
// The reader is RegionEndLines (OEFolding.cpp:165-202), which tests the flag
// at :192 and pulls an untrusted end landing EXACTLY on the parse cut back to
// the line before it, so the construct the parser force-closed there stops
// short of the end it invented. FilterItems deliberately does NOT test it
// (:222-225): dropping the range was tried and measured, and it regressed the
// anti-thrash guarantee, because removing a region removes its identity and
// so pops the user's fold open on the next rebuild.
//
// The snapshot-level gate this field was originally measured against is gone
// as well - step 6 removed the wholesale refusal in RebuildFromSnapshot once
// the per-item clamp made it redundant AND harmful (md/CodeFolding.md, the
// stage 8 note at :464-467). The folding suite's `.outlinetrust` directive
// still prints the flag, now as a regression oracle on the rule above rather
// than as the measurement probe it started life as.
// `pos` keeps its columns even though OEFolding.cpp reads only `.line` out of
// it. They are free here in a way a label is not: every emit site already has
// the token's offset in hand, whereas a label needs a scan over the subtree or
// a copy of the source text. Keeping them costs 8 bytes of POD and preserves
// the automated suite's `.outlinetrust` transcript, which renders a candidate
// with the same FmtSquare spelling `.expect region` uses, so a range there and
// a region here stay the same thing on the page.
//
// `type` is transient in the same way: FilterItems' D9 and D10 rules ask which
// construct a candidate is, and so does the pane-leak oracle, but no FoldRegion
// carries one. It had a field of its own there once and was removed for having
// no reader (OEFolding.h:49-53).
struct FoldCandidate {
    Square pos;    // start/end positions (column first, then line)
    int depth = 0; // 0 = top-level, 1 = nested inside package
    // EOutlineItemType::Block, the zero a value-initialized candidate had before the members had defaults.
    EOutlineItemType type = EOutlineItemType::Block;
    bool rangeTrusted = true;
};
using FoldCandidates = std::vector<FoldCandidate>;

// The Code Outline PANE's view of one entry: what the pane lists, and what
// clicking a listed entry navigates to. Both halves of `pos` are read here -
// the pane indents by depth and navigates to the exact offset - which is the
// difference from FoldCandidate above.
struct OutlineItem {
    std::wstring label;                              // e.g. L"PACKAGE myschema.mypkg"
    Square pos;                                      // start/end positions (column first, then line)
    int depth = 0;                                   // 0 = top-level, 1 = nested inside package
    EOutlineItemType type = EOutlineItemType::Block; // as for FoldCandidate
};
using OutlineItems = std::vector<OutlineItem>;

// True for the outline item types that exist purely so that folding gets a
// region: anonymous blocks, comment runs and the folding-only statement
// kinds. None of them may ever reach the Code Outline pane, so THIS is the one
// list that says "folding only" - and with the two products split apart it is
// the list the walk consults to decide WHICH SINK an item goes to, rather than
// a flag it stamps onto a shared item. Adding a type here can change what folds
// but never what the pane lists, and the .paneoutline directive in the editor
// script harness still fails the run if an item of one of these types ever
// turns up in the pane's vector: the same guarantee, expressed against the new
// shape.
[[nodiscard]] inline bool IsFoldingOnlyOutlineType(EOutlineItemType type)
{
    switch (type) {
    case EOutlineItemType::Block:
    case EOutlineItemType::Comment:
    case EOutlineItemType::If:
    case EOutlineItemType::Case:
    case EOutlineItemType::Loop:
    case EOutlineItemType::Insert:
    case EOutlineItemType::Update:
    case EOutlineItemType::Delete:
    case EOutlineItemType::Merge:
    case EOutlineItemType::OpenCursor:
    case EOutlineItemType::Trigger:
    case EOutlineItemType::Statement:
        return true;
    default:
        return false;
    }
}
} // namespace OpenEditor
