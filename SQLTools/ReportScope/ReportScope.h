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

// The scope of an administration report, added on 2026-12-11: which schemas, tablespaces and objects it
// reads. A field holds several patterns separated by commas, any of which may match; the fields combine.
// The patterns reach Oracle as bind variables, never as SQL text.

#pragma once

#include <optional>
#include <string>
#include <vector>

namespace ReportScope {

/// One name of a pattern, in the form Oracle stores it: upper-cased unless it was written between double
/// quotes, with '*' read as '%'.
struct NamePattern {
    std::string text;
    /// Written between double quotes: compared as is, '%' included.
    bool quoted = false;
};

/// A pattern of a field, such as APP_%, HR.EMPLOYEES or "MixedCase".
struct ScopePattern {
    /// The schema part of a qualified pattern (HR in HR.EMPLOYEES).
    std::optional<NamePattern> owner = std::nullopt;
    NamePattern name;
    /// The pattern as written, for the preview and the report header.
    std::string source;
};

/// The patterns of a field, or the reason they cannot be read.
struct PatternList {
    std::vector<ScopePattern> patterns;
    /// Empty when the text was read; otherwise names the pattern at fault.
    std::string error;
};

/// Reads the patterns of a field, separated by commas; an empty pattern is skipped. With qualified, a pattern
/// may name its schema before a dot (HR.EMPLOYEES); without, a dot outside double quotes is an error.
[[nodiscard]] PatternList ParsePatterns(const std::string& text, bool qualified);

/// What a report reads. An empty field does not restrict the report.
struct Scope {
    std::vector<ScopePattern> schemas;
    std::vector<ScopePattern> tablespaces;
    std::vector<ScopePattern> objects;
    std::vector<ScopePattern> excludedObjects;
    /// Object or segment types, such as TABLE or INDEX PARTITION, in the form the dictionary view stores.
    std::vector<std::string> objectTypes;
};

/// The columns of the report query the fields apply to; an empty column for a field the report does not have.
struct ScopeColumns {
    std::string owner;
    std::string name;
    std::string tablespace;
    std::string type;
};

struct BindValue {
    std::string name;
    std::string value;
};

/// A condition for the WHERE clause of a query, with the values of its bind variables.
struct SqlCondition {
    /// Empty when the scope restricts nothing; otherwise conditions joined by AND, to follow an AND.
    std::string text;
    std::vector<BindValue> binds;
};

/// The condition of a whole scope. Throws std::logic_error when a field holds patterns and its column is
/// empty: the scope dialog shows only the fields of the report.
[[nodiscard]] SqlCondition ScopeCondition(const Scope& scope, const ScopeColumns& columns);

/// The condition of one pattern, for the count of what it matches in the preview; its bind variables begin
/// with bindPrefix.
[[nodiscard]] SqlCondition PatternCondition(const ScopePattern& pattern, const std::string& ownerColumn,
                                            const std::string& nameColumn, const std::string& bindPrefix);

/// The fields a part of a report reads: a part about schemas or tablespaces only applies those fields, rather
/// than failing on the others.
[[nodiscard]] Scope SchemasOf(const Scope& scope);
[[nodiscard]] Scope TablespacesOf(const Scope& scope);
[[nodiscard]] Scope SchemasAndTablespacesOf(const Scope& scope);

/// The condition after a keyword such as AND or WHERE, followed by a space; empty when the condition is.
[[nodiscard]] std::string ConditionClause(const char* keyword, const SqlCondition& condition);

/// The fields of a scope as the user typed them, kept between two runs of a report.
struct ScopeTexts {
    std::string schemas;
    std::string tablespaces;
    std::string objects;
    std::string excludedObjects;
    std::vector<std::string> objectTypes;
};

/// A scope read from its texts, or the reason it cannot be: the field, then the pattern at fault.
struct ScopeReading {
    Scope scope;
    std::string error;
};

/// Reads every field: schemas and tablespaces take names only, objects and excluded objects may be qualified.
[[nodiscard]] ScopeReading ReadScopeTexts(const ScopeTexts& texts);

/// The scope in words for the header of a report, one field per line ("Schemas: HR, APP_%"); empty when the
/// scope restricts nothing.
[[nodiscard]] std::vector<std::string> DescribeScope(const Scope& scope);

} // namespace ReportScope
