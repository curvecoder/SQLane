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

#include "ReportScope/ReportScope.h"

#include <array>
#include <cctype>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace ReportScope {

namespace {

// The words of a pattern between its dots, each with its quotes removed; quoted words keep their case.
struct PatternWords {
    std::vector<NamePattern> words;
    std::string error;
};

std::string Trimmed(const std::string& text)
{
    const std::size_t first = text.find_first_not_of(" \t");
    if (first == std::string::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(" \t") - first + 1);
}

// An unquoted name is stored upper-cased by Oracle; '*' is the wildcard most users type.
NamePattern UnquotedName(const std::string& word)
{
    NamePattern name;
    for (const char c : word) {
        name.text += c == '*' ? '%' : static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return name;
}

PatternWords SplitWords(const std::string& source)
{
    PatternWords result;
    std::string word;
    bool quoted = false;
    bool inQuotes = false;
    const auto endWord = [&]() {
        result.words.push_back(quoted ? NamePattern{word, true} : UnquotedName(word));
        word.clear();
        quoted = false;
    };
    for (const char c : source) {
        if (c == '"') {
            inQuotes = !inQuotes;
            quoted = true;
            continue;
        }
        if (!inQuotes && (c == ' ' || c == '\t')) {
            result.error = source + ": a space is not allowed outside double quotes.";
            return result;
        }
        if (!inQuotes && c == '.') {
            endWord();
            continue;
        }
        word += c;
    }
    if (inQuotes) {
        result.error = "The double quote of " + source + " is not closed.";
        return result;
    }
    endWord();
    return result;
}

std::string WordsError(const std::string& source, const PatternWords& words, bool qualified)
{
    if (!words.error.empty()) {
        return words.error;
    }
    if (words.words.size() > 2) {
        return source + " has more than one dot.";
    }
    if (words.words.size() == 2 && !qualified) {
        return source + ": a dot is not allowed here.";
    }
    if (words.words.size() == 2 && words.words.at(0).text.empty()) {
        return source + " has no schema before the dot.";
    }
    if (words.words.back().text.empty()) {
        return words.words.size() == 2 ? source + " has no name after the dot."
                                       : source + " is an empty name.";
    }
    return {};
}

// The patterns between the commas that are outside double quotes.
std::vector<std::string> SplitSources(const std::string& text)
{
    std::vector<std::string> sources;
    std::string source;
    bool inQuotes = false;
    for (const char c : text) {
        if (c == '"') {
            inQuotes = !inQuotes;
        }
        if (c == ',' && !inQuotes) {
            sources.push_back(Trimmed(source));
            source.clear();
            continue;
        }
        source += c;
    }
    sources.push_back(Trimmed(source));
    return sources;
}

// '_' is a letter of many Oracle names; only '%' is a wildcard, so '_' and the escape character are escaped.
std::string LikeText(const std::string& text)
{
    std::string escaped;
    for (const char c : text) {
        if (c == '_' || c == '\\') {
            escaped += '\\';
        }
        escaped += c;
    }
    return escaped;
}

std::string NameCondition(const NamePattern& name, const std::string& column, const std::string& bind,
                          std::vector<BindValue>& binds)
{
    if (name.quoted || name.text.find('%') == std::string::npos) {
        binds.push_back(BindValue{bind, name.text});
        return column + " = :" + bind;
    }
    binds.push_back(BindValue{bind, LikeText(name.text)});
    return column + " LIKE :" + bind + " ESCAPE '\\'";
}

std::string OnePattern(const ScopePattern& pattern, const std::string& ownerColumn,
                       const std::string& nameColumn, const std::string& bindPrefix,
                       std::vector<BindValue>& binds)
{
    if (!pattern.owner.has_value() || ownerColumn.empty()) {
        return NameCondition(pattern.name, nameColumn, bindPrefix + "n", binds);
    }
    const std::string owner = NameCondition(*pattern.owner, ownerColumn, bindPrefix + "o", binds);
    return "(" + owner + " AND " + NameCondition(pattern.name, nameColumn, bindPrefix + "n", binds) + ")";
}

std::string AnyPattern(const std::vector<ScopePattern>& patterns, const std::string& ownerColumn,
                       const std::string& nameColumn, const std::string& bindPrefix,
                       std::vector<BindValue>& binds)
{
    std::string text;
    for (std::size_t i = 0; i < patterns.size(); ++i) {
        text += (i == 0 ? "" : " OR ") +
                OnePattern(patterns.at(i), ownerColumn, nameColumn, bindPrefix + std::to_string(i), binds);
    }
    return "(" + text + ")";
}

void RequireColumn(bool used, const std::string& column, const char* field)
{
    if (used && column.empty()) {
        throw std::logic_error(std::string("ReportScope: the report has no column for the field ") + field +
                               ".");
    }
}

// A field of schemas or tablespaces names whole schemas or tablespaces: a qualified pattern would make no
// sense.
std::vector<ScopePattern> NamesOnly(const std::vector<ScopePattern>& patterns)
{
    std::vector<ScopePattern> names = patterns;
    for (ScopePattern& pattern : names) {
        pattern.owner = std::nullopt;
    }
    return names;
}

std::string Joined(const std::vector<ScopePattern>& patterns)
{
    std::string text;
    for (std::size_t i = 0; i < patterns.size(); ++i) {
        text += (i == 0 ? "" : ", ") + patterns.at(i).source;
    }
    return text;
}

void AddCondition(std::string& text, const std::string& condition)
{
    text += (text.empty() ? "" : " AND ") + condition;
}

} // namespace

PatternList ParsePatterns(const std::string& text, bool qualified)
{
    PatternList list;
    for (const std::string& source : SplitSources(text)) {
        if (source.empty()) {
            continue;
        }
        PatternWords words = SplitWords(source);
        const std::string error = WordsError(source, words, qualified);
        if (!error.empty()) {
            return PatternList{{}, error};
        }
        ScopePattern pattern;
        pattern.source = source;
        pattern.name = words.words.back();
        if (words.words.size() == 2) {
            pattern.owner = words.words.front();
        }
        list.patterns.push_back(std::move(pattern));
    }
    return list;
}

SqlCondition ScopeCondition(const Scope& scope, const ScopeColumns& columns)
{
    const bool usesObjects = !scope.objects.empty() || !scope.excludedObjects.empty();
    RequireColumn(!scope.schemas.empty(), columns.owner, "Schemas");
    RequireColumn(!scope.tablespaces.empty(), columns.tablespace, "Tablespaces");
    RequireColumn(usesObjects, columns.name, "Objects");
    RequireColumn(!scope.objectTypes.empty(), columns.type, "Types");

    SqlCondition condition;
    if (!scope.schemas.empty()) {
        AddCondition(condition.text,
                     AnyPattern(NamesOnly(scope.schemas), "", columns.owner, "sc_s", condition.binds));
    }
    if (!scope.tablespaces.empty()) {
        AddCondition(condition.text, AnyPattern(NamesOnly(scope.tablespaces), "", columns.tablespace, "sc_t",
                                                condition.binds));
    }
    if (!scope.objects.empty()) {
        AddCondition(condition.text,
                     AnyPattern(scope.objects, columns.owner, columns.name, "sc_o", condition.binds));
    }
    if (!scope.excludedObjects.empty()) {
        AddCondition(condition.text, "NOT " + AnyPattern(scope.excludedObjects, columns.owner, columns.name,
                                                         "sc_x", condition.binds));
    }
    if (!scope.objectTypes.empty()) {
        std::string list;
        for (std::size_t i = 0; i < scope.objectTypes.size(); ++i) {
            const std::string bind = "sc_y" + std::to_string(i);
            list += (i == 0 ? ":" : ", :") + bind;
            condition.binds.push_back(BindValue{bind, scope.objectTypes.at(i)});
        }
        AddCondition(condition.text, columns.type + " IN (" + list + ")");
    }
    return condition;
}

SqlCondition PatternCondition(const ScopePattern& pattern, const std::string& ownerColumn,
                              const std::string& nameColumn, const std::string& bindPrefix)
{
    SqlCondition condition;
    condition.text = OnePattern(pattern, ownerColumn, nameColumn, bindPrefix, condition.binds);
    return condition;
}

ScopeReading ReadScopeTexts(const ScopeTexts& texts)
{
    struct Field {
        const char* label;
        const std::string* text;
        bool qualified;
        std::vector<ScopePattern>* patterns;
    };
    ScopeReading reading;
    const std::array<Field, 4> fields{{
        {"Schemas", &texts.schemas, false, &reading.scope.schemas},
        {"Tablespaces", &texts.tablespaces, false, &reading.scope.tablespaces},
        {"Objects", &texts.objects, true, &reading.scope.objects},
        {"Excluded objects", &texts.excludedObjects, true, &reading.scope.excludedObjects},
    }};
    for (const Field& field : fields) {
        PatternList list = ParsePatterns(*field.text, field.qualified);
        if (!list.error.empty()) {
            return ScopeReading{Scope{}, std::string(field.label) + ": " + list.error};
        }
        *field.patterns = std::move(list.patterns);
    }
    reading.scope.objectTypes = texts.objectTypes;
    return reading;
}

std::vector<std::string> DescribeScope(const Scope& scope)
{
    std::vector<std::string> lines;
    const std::array<std::pair<const char*, const std::vector<ScopePattern>*>, 4> fields{{
        {"Schemas", &scope.schemas},
        {"Tablespaces", &scope.tablespaces},
        {"Objects", &scope.objects},
        {"Excluded objects", &scope.excludedObjects},
    }};
    for (const auto& [label, patterns] : fields) {
        if (!patterns->empty()) {
            lines.push_back(std::string(label) + ": " + Joined(*patterns));
        }
    }
    if (!scope.objectTypes.empty()) {
        std::string types;
        for (std::size_t i = 0; i < scope.objectTypes.size(); ++i) {
            types += (i == 0 ? "" : ", ") + scope.objectTypes.at(i);
        }
        lines.push_back("Types: " + types);
    }
    return lines;
}

Scope SchemasOf(const Scope& scope)
{
    Scope kept;
    kept.schemas = scope.schemas;
    return kept;
}

Scope TablespacesOf(const Scope& scope)
{
    Scope kept;
    kept.tablespaces = scope.tablespaces;
    return kept;
}

Scope SchemasAndTablespacesOf(const Scope& scope)
{
    Scope kept;
    kept.schemas = scope.schemas;
    kept.tablespaces = scope.tablespaces;
    return kept;
}

std::string ConditionClause(const char* keyword, const SqlCondition& condition)
{
    if (condition.text.empty()) {
        return {};
    }
    return std::string(keyword) + " " + condition.text + " ";
}

} // namespace ReportScope
