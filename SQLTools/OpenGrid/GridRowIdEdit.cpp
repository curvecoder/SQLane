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

#include "GridRowIdEdit.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace OG2 {

namespace {

bool SameNoCase(const std::string& text, std::string_view word)
{
    return text.size() == word.size() &&
           std::equal(text.begin(), text.end(), word.begin(), [](char a, char b) {
               return std::toupper(static_cast<unsigned char>(a)) ==
                      std::toupper(static_cast<unsigned char>(b));
           });
}

bool IsNameChar(char c)
{
    const auto byte = static_cast<unsigned char>(c);
    return std::isalnum(byte) != 0 || c == '_' || c == '$' || c == '#' || byte >= 0x80;
}

bool IsSpace(char c)
{
    return std::isspace(static_cast<unsigned char>(c)) != 0;
}

// After the last unquoted dot, unquoted: S.T, "S"."T" and s.t all give T.
std::string TrailingName(const std::string& s)
{
    std::size_t start = 0;
    bool inQuotes = false;

    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s.at(i) == '"') {
            inQuotes = !inQuotes;
        } else if (s.at(i) == '.' && !inQuotes) {
            start = i + 1;
        }
    }

    std::string name = s.substr(start);
    if (name.size() >= 2 && name.front() == '"' && name.back() == '"') {
        name = name.substr(1, name.size() - 2);
    }

    return name;
}

enum class TokenKind : std::uint8_t {
    Symbol,     // one character that is neither a name nor a quote
    Word,       // a bare identifier, keyword or number
    QuotedName, // a "..." identifier
    Literal,    // a '...' string
};

struct Token {
    std::string text; // verbatim, quotes included
    TokenKind kind = TokenKind::Symbol;
};

// Splits a query into tokens, comments dropped.
class SqlTokenizer {
public:
    explicit SqlTokenizer(std::string_view sql) : m_sql(sql) {}

    // False on anything unterminated, so a malformed query refuses rather than half-parses.
    bool Run(std::vector<Token>& out)
    {
        while (m_pos < m_sql.size()) {
            if (!ReadNext(out)) {
                return false;
            }
        }

        return true;
    }

private:
    [[nodiscard]] bool StartsWith(std::string_view prefix) const
    {
        return m_sql.substr(m_pos, prefix.size()) == prefix;
    }

    bool ReadNext(std::vector<Token>& out)
    {
        const char c = m_sql.at(m_pos);

        if (IsSpace(c)) {
            ++m_pos;
            return true;
        }
        if (StartsWith("--")) {
            SkipLineComment();
            return true;
        }
        if (StartsWith("/*")) {
            return SkipBlockComment();
        }
        if (c == '\'' || c == '"') {
            return ReadQuoted(out);
        }
        if (IsNameChar(c)) {
            ReadWord(out);
            return true;
        }

        out.push_back(Token{std::string(1, c), TokenKind::Symbol});
        ++m_pos;
        return true;
    }

    void SkipLineComment()
    {
        const std::size_t end = m_sql.find('\n', m_pos);
        m_pos = end == std::string_view::npos ? m_sql.size() : end;
    }

    bool SkipBlockComment()
    {
        const std::size_t end = m_sql.find("*/", m_pos + 2);
        if (end == std::string_view::npos) {
            return false;
        }

        m_pos = end + 2;
        return true;
    }

    // A '...' string or a "..." identifier. False when the closing quote is missing.
    bool ReadQuoted(std::vector<Token>& out)
    {
        const char quote = m_sql.at(m_pos);
        std::string text(1, quote);
        std::size_t j = m_pos + 1;

        while (j < m_sql.size()) {
            text += m_sql.at(j);

            if (m_sql.at(j) != quote) {
                ++j;
                continue;
            }
            if (j + 1 < m_sql.size() && m_sql.at(j + 1) == quote) { // '' and "" are an escaped quote
                text += quote;
                j += 2;
                continue;
            }

            out.push_back(Token{std::move(text), quote == '"' ? TokenKind::QuotedName : TokenKind::Literal});
            m_pos = j + 1;
            return true;
        }

        return false;
    }

    void ReadWord(std::vector<Token>& out)
    {
        std::size_t j = m_pos;
        while (j < m_sql.size() && IsNameChar(m_sql.at(j))) {
            ++j;
        }

        out.push_back(Token{std::string(m_sql.substr(m_pos, j - m_pos)), TokenKind::Word});
        m_pos = j;
    }

    std::string_view m_sql;
    std::size_t m_pos = 0;
};

bool IsSymbol(const Token& t, std::string_view symbol)
{
    return t.kind == TokenKind::Symbol && t.text == symbol;
}

bool IsName(const Token& t)
{
    return t.kind == TokenKind::Word || t.kind == TokenKind::QuotedName;
}

bool IsKeyword(const Token& t, std::string_view word)
{
    return t.kind == TokenKind::Word && SameNoCase(t.text, word);
}

template <std::size_t N> bool IsAnyKeyword(const Token& t, const std::array<std::string_view, N>& words)
{
    return std::any_of(words.begin(), words.end(),
                       [&t](std::string_view word) { return IsKeyword(t, word); });
}

// Where a FROM clause can legally stop. Deliberately not a comma and not a JOIN keyword: those are
// answered by falling through to the refusal in ResolveSingleTable, not by being listed here.
constexpr std::array<std::string_view, 14> ClauseEndKeywords{
    "WHERE", "GROUP",  "ORDER", "HAVING", "CONNECT",   "START",  "FETCH",
    "FOR",   "OFFSET", "MINUS", "UNION",  "INTERSECT", "SAMPLE", "PARTITION"};

constexpr std::array<std::string_view, 3> SetOperators{"UNION", "MINUS", "INTERSECT"};

bool IsClauseEnd(const Token& t)
{
    return IsAnyKeyword(t, ClauseEndKeywords) || IsSymbol(t, ")") || IsSymbol(t, ";");
}

int ParenthesisDepthChange(const Token& t)
{
    if (IsSymbol(t, "(")) {
        return 1;
    }

    return IsSymbol(t, ")") ? -1 : 0;
}

// The index of the first FROM outside any parenthesis, or the token count when the rows cannot be
// attributed to one table: unbalanced parentheses, no FROM, or a set operator - a UNION row could have
// come from either side of it.
std::size_t FindOuterFrom(const std::vector<Token>& tokens)
{
    const std::size_t none = tokens.size();
    std::size_t from = none;
    int depth = 0;

    for (std::size_t i = 1; i < tokens.size(); ++i) {
        depth += ParenthesisDepthChange(tokens.at(i));

        if (depth < 0 || (depth == 0 && IsAnyKeyword(tokens.at(i), SetOperators))) {
            return none;
        }
        if (depth == 0 && from == none && IsKeyword(tokens.at(i), "FROM")) {
            from = i;
        }
    }

    return depth == 0 ? from : none;
}

// The table named at `next`, schema qualifiers included; empty when FROM reads something else, such as
// a subquery. `next` is left on the first token after the name.
std::string ReadTableName(const std::vector<Token>& tokens, std::size_t& next)
{
    std::string table;
    if (next >= tokens.size() || !IsName(tokens.at(next))) {
        return table;
    }

    table = tokens.at(next).text;
    ++next;

    while (next + 1 < tokens.size() && IsSymbol(tokens.at(next), ".") && IsName(tokens.at(next + 1))) {
        table += '.';
        table += tokens.at(next + 1).text;
        next += 2;
    }

    return table;
}

// Moves `next` past the table alias, if there is one. False when AS is not followed by a name.
bool SkipTableAlias(const std::vector<Token>& tokens, std::size_t& next)
{
    if (next >= tokens.size()) {
        return true;
    }

    if (IsKeyword(tokens.at(next), "AS")) {
        ++next;
        if (next >= tokens.size() || !IsName(tokens.at(next))) {
            return false;
        }
        ++next;
        return true;
    }

    if (IsName(tokens.at(next)) && !IsClauseEnd(tokens.at(next))) {
        ++next; // a bare alias
    }

    return true;
}

constexpr std::array<std::string_view, 3> SetQuantifiers{"DISTINCT", "UNIQUE", "ALL"};

// The name a token gives a column as the cursor reports it: a bare identifier in capitals, a quoted one
// exactly as written between its quotes.
std::string ReportedName(const Token& t)
{
    if (t.kind == TokenKind::QuotedName) {
        return t.text.substr(1, t.text.size() - 2);
    }

    std::string name = t.text;
    std::transform(name.begin(), name.end(), name.begin(),
                   [](char c) { return static_cast<char>(std::toupper(static_cast<unsigned char>(c))); });
    return name;
}

// Whether tokens [first, last) are one column, qualified or not: `a`, `t.a`, `s.t."A"`.
bool IsColumnReference(const std::vector<Token>& tokens, std::size_t first, std::size_t last)
{
    if (first >= last || !IsName(tokens.at(first))) {
        return false;
    }

    std::size_t i = first + 1;
    while (i + 1 < last && IsSymbol(tokens.at(i), ".") && IsName(tokens.at(i + 1))) {
        i += 2;
    }

    return i == last;
}

// The alias of the select item [first, last) when it names something other than the item's own column:
// `a AS b`, `a b`, `UPPER(a) up`. `a AS a` renames nothing. A trailing name after a dot is the column of
// `t.a`, not an alias. A CASE item's END reads as an alias, which only refuses a header named END.
std::optional<std::string> RenamingAlias(const std::vector<Token>& tokens, std::size_t first,
                                         std::size_t last)
{
    if (last - first < 2 || !IsName(tokens.at(last - 1)) || IsSymbol(tokens.at(last - 2), ".")) {
        return std::nullopt;
    }

    std::string alias = ReportedName(tokens.at(last - 1));
    std::size_t sourceEnd = last - 1;
    if (IsKeyword(tokens.at(sourceEnd - 1), "AS")) {
        --sourceEnd;
    }

    const bool repeatsItsColumn =
        IsColumnReference(tokens, first, sourceEnd) && ReportedName(tokens.at(sourceEnd - 1)) == alias;
    if (repeatsItsColumn) {
        return std::nullopt;
    }

    return alias;
}

// A format model reaches the server as a string literal, so a quote inside it has to be doubled or it
// would close the literal early and leave the rest of the picture as SQL for the server to parse.
std::string QuoteLiteral(const std::string& text)
{
    std::string out;
    out.reserve(text.size() + 2);
    out += '\'';

    for (const char c : text) {
        if (c == '\'') {
            out += '\'';
        }
        out += c;
    }

    return out + '\'';
}

// The name a quoted header stands for; empty when the header is not one plain quoted name. A doubled
// quote is Oracle's escape rather than a terminator, and is refused: a name that unusual is not worth
// guessing.
std::string QuotedHeaderName(const std::string& rawHeader)
{
    std::string name;
    if (rawHeader.size() < 3 || rawHeader.back() != '"') {
        return name;
    }

    name = rawHeader.substr(1, rawHeader.size() - 2);
    if (name.find('"') != std::string::npos) {
        name.clear();
    }

    return name;
}

// Exactly one identifier. IsNameChar admits no dot, space, parenthesis or operator, which turns
// `UPPER(x)`, `a b` and `t.COL` all into refusals.
bool IsBareIdentifier(const std::string& rawHeader)
{
    return std::isdigit(static_cast<unsigned char>(rawHeader.front())) == 0 &&
           std::all_of(rawHeader.begin(), rawHeader.end(), IsNameChar);
}

} // namespace

int DetectRowIdColumn(const std::vector<std::string>& rawHeaders)
{
    int found = ercNone;

    for (std::size_t i = 0; i < rawHeaders.size(); ++i) {
        if (!SameNoCase(TrailingName(rawHeaders.at(i)), "ROWID")) {
            continue;
        }
        if (found != ercNone) {
            return ercAmbiguous;
        }

        found = static_cast<int>(i);
    }

    return found;
}

std::string ResolveSingleTable(const std::string& sql)
{
    std::string table;
    std::vector<Token> tokens;
    if (!SqlTokenizer(sql).Run(tokens) || tokens.empty() || !IsKeyword(tokens.front(), "SELECT")) {
        return table;
    }

    const std::size_t from = FindOuterFrom(tokens);
    if (from == tokens.size()) {
        return table;
    }

    std::size_t next = from + 1;
    table = ReadTableName(tokens, next);

    // Past the alias only a clause end or the end of the query is acceptable, so a comma and a JOIN
    // both land here and are refused - which is what stops a two-table query writing to the first one.
    const bool readsOneTable = !table.empty() && SkipTableAlias(tokens, next) &&
                               (next >= tokens.size() || IsClauseEnd(tokens.at(next)));
    if (!readsOneTable) {
        table.clear();
    }

    return table;
}

namespace {

// The tokens of a statement, none when it cannot be read.
std::vector<Token> ReadTokens(const std::string& sql)
{
    std::vector<Token> tokens;
    if (!SqlTokenizer(sql).Run(tokens)) {
        tokens.clear();
    }
    return tokens;
}

// Whether the clauses of an ALTER TABLE, from `next` on, move rows: MOVE, or SHRINK SPACE of the table or
// of one of its partitions. A word inside parentheses is a column name, not a clause.
bool MovesRows(const std::vector<Token>& tokens, std::size_t next)
{
    int depth = 0;
    for (std::size_t i = next; i < tokens.size(); ++i) {
        depth += ParenthesisDepthChange(tokens.at(i));
        if (depth != 0) {
            continue;
        }
        if (IsKeyword(tokens.at(i), "MOVE")) {
            return true;
        }
        if (IsKeyword(tokens.at(i), "SHRINK") && i + 1 < tokens.size() &&
            IsKeyword(tokens.at(i + 1), "SPACE")) {
            return true;
        }
    }
    return false;
}

// The comma list of tables after FLASHBACK TABLE; none when one of them is not a name.
std::vector<std::string> FlashedBackTables(const std::vector<Token>& tokens)
{
    std::vector<std::string> tables;
    std::size_t next = 2;
    for (;;) {
        std::string table = ReadTableName(tokens, next);
        if (table.empty()) {
            return {};
        }
        tables.push_back(std::move(table));
        if (next >= tokens.size() || !IsSymbol(tokens.at(next), ",")) {
            return tables;
        }
        ++next;
    }
}

// The parts of a table name as the dictionary stores them; none when the text is not one dotted name.
std::vector<std::string> StoredNameParts(const std::string& name)
{
    const std::vector<Token> tokens = ReadTokens(name);
    std::vector<std::string> parts;
    if (tokens.size() % 2 == 0) {
        return parts;
    }
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const bool isPart = i % 2 == 0;
        if (isPart ? !IsName(tokens.at(i)) : !IsSymbol(tokens.at(i), ".")) {
            return {};
        }
        if (isPart) {
            parts.push_back(ReportedName(tokens.at(i)));
        }
    }
    return parts;
}

} // namespace

std::vector<std::string> TablesWhoseRowIdsChange(const std::string& sql)
{
    const std::vector<Token> tokens = ReadTokens(sql);
    if (tokens.size() < 3 || !IsKeyword(tokens.at(1), "TABLE")) {
        return {};
    }
    if (IsKeyword(tokens.at(0), "FLASHBACK")) {
        return FlashedBackTables(tokens);
    }
    if (!IsKeyword(tokens.at(0), "ALTER")) {
        return {};
    }

    std::size_t next = 2;
    std::string table = ReadTableName(tokens, next);
    if (table.empty() || !MovesRows(tokens, next)) {
        return {};
    }
    return {std::move(table)};
}

bool SameTableName(const std::string& left, const std::string& right)
{
    const std::vector<std::string> leftParts = StoredNameParts(left);
    const std::vector<std::string> rightParts = StoredNameParts(right);
    if (leftParts.empty() || rightParts.empty() || leftParts.back() != rightParts.back()) {
        return false;
    }

    // Without the current schema of the session an unqualified name may be any schema's table: taken as
    // the same one, which costs a grid a re-run rather than a write to another row.
    const std::size_t leftCount = leftParts.size();
    const std::size_t rightCount = rightParts.size();
    return leftCount < 2 || rightCount < 2 || leftParts.at(leftCount - 2) == rightParts.at(rightCount - 2);
}

std::string BuildValueExpr(const std::string& bind, const std::string& func, const std::string& picture,
                           const std::string& nlsParam)
{
    // No function named means no conversion wanted, and an empty bind has nothing to wrap. Either way
    // the caller gets the bind back exactly as it stands.
    if (bind.empty() || func.empty()) {
        return bind;
    }

    // An empty picture still wraps: besides naming the format model, the wrapper gives the SQLT_LVC bind
    // a character argument position, Oracle not coercing one into NUMBER/DATE/INTERVAL on its own.
    if (picture.empty()) {
        return func + "(" + bind + ")";
    }

    std::string expr = func + "(" + bind + ", " + QuoteLiteral(picture);

    if (!nlsParam.empty()) {
        expr += ", " + QuoteLiteral(nlsParam);
    }

    return expr + ")";
}

std::string BuildUpdateSql(const std::string& table, const std::string& column, bool returningRowId,
                           const std::string& valueExpr)
{
    std::string sql;
    if (table.empty() || column.empty()) {
        return sql;
    }

    sql = "UPDATE " + table + " SET " + column + " = " +
          (valueExpr.empty() ? std::string(":newval") : valueExpr) + " WHERE ROWID = CHARTOROWID(:rid)";

    if (returningRowId) {
        sql += " RETURNING ROWIDTOCHAR(ROWID) INTO :newrid";
    }

    return sql;
}

std::string BuildDeleteSql(const std::string& table)
{
    if (table.empty()) {
        return {};
    }

    return "DELETE FROM " + table + " WHERE ROWID = CHARTOROWID(:rid)";
}

std::string BuildLockSql(const std::string& table)
{
    if (table.empty()) {
        return {};
    }

    // Addressed by CHARTOROWID(:rid) for the same reason the writes are: the grid holds the ROWID as
    // display text. NOWAIT keeps a locked row an instant answer, not a wait on the shared connection.
    return "SELECT ROWID FROM " + table + " WHERE ROWID = CHARTOROWID(:rid) FOR UPDATE NOWAIT";
}

std::string BuildInsertSql(const std::string& table, const std::vector<std::string>& columns,
                           const std::vector<std::string>& valueExprs)
{
    const bool anyUnnamedColumn =
        std::any_of(columns.begin(), columns.end(), [](const std::string& column) { return column.empty(); });
    if (table.empty() || columns.empty() || anyUnnamedColumn) {
        return {};
    }

    std::string names;
    std::string values;

    for (std::size_t i = 0; i < columns.size(); ++i) {
        if (i != 0) {
            names += ", ";
            values += ", ";
        }

        names += columns.at(i);

        // The bind name stays the same either way, which is what lets the caller bind by name without
        // knowing whether a conversion ended up wrapped around it.
        const bool hasValueExpr = i < valueExprs.size() && !valueExprs.at(i).empty();
        values += hasValueExpr ? valueExprs.at(i) : ":v" + std::to_string(i + 1);
    }

    return "INSERT INTO " + table + " (" + names + ") VALUES (" + values +
           ") RETURNING ROWIDTOCHAR(ROWID) INTO :newrid";
}

WritableColumnPolicy::WritableColumnPolicy(const std::string& sql)
{
    std::vector<Token> tokens;
    if (!SqlTokenizer(sql).Run(tokens) || tokens.empty() || !IsKeyword(tokens.front(), "SELECT")) {
        return;
    }

    const std::size_t from = FindOuterFrom(tokens);
    if (from == tokens.size()) {
        return;
    }

    // The select list runs from after SELECT (and DISTINCT, UNIQUE or ALL) to the outer FROM; its items
    // are split at the commas outside parentheses, so `NVL(a, b) c` stays one item.
    std::size_t first = IsAnyKeyword(tokens.at(1), SetQuantifiers) ? 2 : 1;
    int depth = 0;

    for (std::size_t i = first; i <= from; ++i) {
        if (i < from && (depth != 0 || !IsSymbol(tokens.at(i), ","))) {
            depth += ParenthesisDepthChange(tokens.at(i));
            continue;
        }
        if (std::optional<std::string> alias = RenamingAlias(tokens, first, i)) {
            m_renamingAliases.push_back(std::move(*alias));
        }
        first = i + 1;
    }

    m_readable = true;
}

bool WritableColumnPolicy::Allows(const std::string& rawHeader) const
{
    if (!m_readable || !IsUpdatableColumnName(rawHeader)) {
        return false;
    }

    // A header that passed is either one bare identifier or one plain quoted name; the alias is held as
    // the name alone.
    const std::string name = rawHeader.front() == '"' ? QuotedHeaderName(rawHeader) : rawHeader;
    return std::find(m_renamingAliases.begin(), m_renamingAliases.end(), name) == m_renamingAliases.end();
}

std::vector<int> SelectInsertColumns(const std::vector<std::string>& rawHeaders, int rowIdColumn,
                                     const std::vector<std::string>& staged,
                                     const WritableColumnPolicy& policy)
{
    std::vector<int> cols;

    // Indexed by table column, and `staged` may be shorter than the header list - a row staged
    // before every column was known - so the walk stops at whichever ran out first.
    const std::size_t n = std::min(rawHeaders.size(), staged.size());

    for (std::size_t c = 0; c < n; ++c) {
        // Blank is "the user never filled this in", which is left out rather than bound as NULL so
        // the column's own DEFAULT still applies. Writing NULL here would silently override it.
        // The address comes from the server, so it is never a column an INSERT may name.
        // The same test SET applies: an expression, a qualified name, a renaming alias or ROWID has no
        // place here.
        const bool insertable =
            !staged.at(c).empty() && static_cast<int>(c) != rowIdColumn && policy.Allows(rawHeaders.at(c));
        if (insertable) {
            cols.push_back(static_cast<int>(c));
        }
    }

    return cols;
}

bool IsUpdatableColumnName(const std::string& rawHeader)
{
    if (rawHeader.empty()) {
        return false;
    }

    // Quoted, the bytes between the quotes are the whole name; bare, it must be exactly one identifier.
    const bool quoted = rawHeader.front() == '"';
    const std::string name = quoted ? QuotedHeaderName(rawHeader) : rawHeader;
    if (name.empty() || (!quoted && !IsBareIdentifier(rawHeader))) {
        return false;
    }

    // ROWID is the address this module updates by, so it is never a column SET may target - and the
    // grid's ROWID column is not data the user should be able to retype.
    return !SameNoCase(name, "ROWID");
}

} // namespace OG2
