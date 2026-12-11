/*
        SQLTools is a tool for Oracle database developers and DBAs.
        Copyright (C) 1997-2026 Aleksey Kochetov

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

#include "PlsSql/PlSqlParserEx.h"

#include "PlsSql/PlSqlParser.h"
#include "Text/AlternativeQuote.h" // Text::q_closer_for - shared with the other scanners

#include <algorithm>
#include <array>
#include <cstddef>
#include <cwctype>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>

namespace PlsSql {

namespace {

constexpr std::size_t npos = std::wstring_view::npos;

// The delimiter set of the former PlSqlParser lexer, which this one replaced; the formatter and the
// highlighter depend on exactly these characters splitting words. Its DelimitersMap always added the four
// blanks to the set it was given.
constexpr std::wstring_view Delimiters = L" \t\n\r'\"\\()[]{}+-*/.,!?;:=><%|@&^~";

bool IsDelimiter(wchar_t ch)
{
    return Delimiters.find(ch) != npos;
}

bool IsBlank(wchar_t ch)
{
    return std::iswspace(static_cast<std::wint_t>(ch)) != 0;
}

bool IsDigit(wchar_t ch)
{
    return std::iswdigit(static_cast<std::wint_t>(ch)) != 0;
}

bool IsLetter(wchar_t ch)
{
    return std::iswalpha(static_cast<std::wint_t>(ch)) != 0;
}

wchar_t ToUpper(wchar_t ch)
{
    return static_cast<wchar_t>(std::towupper(static_cast<std::wint_t>(ch)));
}

bool IsWordCharacter(wchar_t ch)
{
    return !IsDelimiter(ch) && !IsBlank(ch);
}

std::size_t SkipBlanks(std::wstring_view text, std::size_t pos)
{
    while (pos < text.size() && IsBlank(text.at(pos))) {
        ++pos;
    }
    return pos;
}

std::size_t WordEnd(std::wstring_view text, std::size_t pos)
{
    while (pos < text.size() && IsWordCharacter(text.at(pos))) {
        ++pos;
    }
    return pos;
}

// SQL*Plus command words are ASCII; _wcsnicmp, used before, folded only A-Z in the "C" locale.
bool EqualsIgnoringCase(std::wstring_view left, std::wstring_view right)
{
    const auto toUpperAscii = [](wchar_t ch) {
        return ch >= L'a' && ch <= L'z' ? static_cast<wchar_t>(ch - L'a' + L'A') : ch;
    };
    return left.size() == right.size() &&
           std::equal(left.begin(), left.end(), right.begin(), [&toUpperAscii](wchar_t lhs, wchar_t rhs) {
               return toUpperAscii(lhs) == toUpperAscii(rhs);
           });
}

// The columns a token covers on its line.
struct Span {
    std::size_t offset = 0;
    std::size_t length = 0;
};

Token MakeToken(EToken type, int line, Span span, std::wstring value)
{
    Token token;
    token.token = type;
    token.line = line;
    token.offset = static_cast<Token::size_pos>(span.offset);
    token.length = static_cast<Token::size_pos>(span.length);
    token.value = std::move(value);
    return token;
}

// ---------------------------------------------------------------------------
// SQL*Plus PRO[MPT] / REM[ARK] line commands
// ---------------------------------------------------------------------------
// Every abbreviation SQL*Plus itself accepts, and exactly the eight spellings the
// highlighter is already configured with for PL/SQL (Settings/Data/languages.xml,
// <StartLineComments>). Keeping the two lists in step is the point: a line the
// editor colours as a comment is now also a line the parser treats as one. They
// disagreed before, and only the parser's answer ever reached folding.
constexpr std::array<std::wstring_view, 8> SqlPlusCommentWords{
    L"PRO", L"PROM", L"PROMP", L"PROMPT", L"REM", L"REMA", L"REMAR", L"REMARK",
};

bool IsSqlPlusCommentWord(std::wstring_view word)
{
    return std::any_of(SqlPlusCommentWords.begin(), SqlPlusCommentWords.end(),
                       [word](std::wstring_view comment) { return EqualsIgnoringCase(word, comment); });
}

// ---------------------------------------------------------------------------
// SQL*Plus Tier 2 + Tier 3 command words: the ones that are ordinary identifiers
// or ordinary clause keywords too
// ---------------------------------------------------------------------------
// ACCEPT, APPEND, ATTRIBUTE, BREAK, CLEAR, COLUMN, COMPUTE, CONNECT, COPY,
// DEFINE, DESCRIBE, DISCONNECT, HOST, PRINT, RECOVER, RUN, SHOW, START,
// VARIABLE. Every one is
// already wired to SqlPlusCmdNode in g_recognitionSeq (OEPlsSqlSyntaxImpl2.cpp
// :160-211) and none is in s_plsqlTokens, so a statement-leading one lexes as
// etUNKNOWN, matches nothing, and its GenericSqlNode fallback runs to the next
// ';' - the EXECUTE/Tier 1 failure mode exactly.
//
// They cannot go in the token map the way the Tier 1 thirteen did. A map entry is
// context-free, and these ARE the column names a formatted column list indents
// onto a line start (COLUMN, DEFINE, CLEAR, PRINT, SHOW, VARIABLE, ATTRIBUTE), so
// retyping them everywhere would rewrite the token stream of ordinary DDL. That
// is the same reasoning that put prompt/remark behind AtStatementStart();
// the difference is that these words carry arguments worth keeping, so they get
// their real kind rather than being collapsed into a comment.
//
// minLength is SQL*Plus's own abbreviation rule, taken from the commented-out
// script-mode twin (OEPlsSqlParser.cpp:59-96) so both tokenizers agree - with two
// deliberate deviations. That table gives APPEND and RUN minLength 1, matching
// SQL*Plus's interactive A and R shortcuts, but a single letter is far too weak a
// signal to retype on: it would fire on any one-character line. Both are required
// to be spelled in full here. Nothing else deviates, and CLEAR keeps its 2 ("CL").
//
// Tier 3 adds START and CONNECT. An earlier note here excluded them on the grounds
// that START WITH and CONNECT BY "occur at a statement start too". They do not:
// both are clauses of a SELECT that is already open, so m_top is that statement's
// node and AtStatementStart() is false. No Oracle statement begins with START or
// CONNECT. Measured unchanged by these two entries - a hierarchical query in both
// clause orders, an identity column's "(START WITH 1 INCREMENT BY 1)", a top-level
// DECLARE whose local variable is named START, and CONNECT as a selected column.
//
// minLengths are the script-mode twin's own (OEPlsSqlParser.cpp:68 CONN, :90 STA),
// so both tokenizers still agree. STARTUP is unaffected: it is 7 characters, and
// the whole-prefix rule rejects it here, so it keeps reaching its Tier 1 map entry.
//
// AT stays out, and not for the reason the old note gave - SQL*Plus has no AT
// command, and AT TIME ZONE is a mid-statement expression the gate never sees.
// etAT is the '@' script operator (OEPlsSqlParser.cpp:50): a delimiter, not a word,
// so this table cannot express it. The tokenizer hands '@' back as etAT_SIGN,
// recognised in g_recognitionSeq instead - see the note there.
struct SqlPlusCommandWord {
    std::wstring_view word;
    std::size_t minLength = 0;
    EToken kind = etNONE;
};

constexpr std::array<SqlPlusCommandWord, 19> SqlPlusCommandWords{{
    {L"ACCEPT", 3, etACCEPT},     {L"APPEND", 6, etAPPEND},     {L"ATTRIBUTE", 9, etATTRIBUTE},
    {L"BREAK", 3, etBREAK},       {L"CLEAR", 2, etCLEAR},       {L"COLUMN", 3, etCOLUMN},
    {L"COMPUTE", 4, etCOMPUTE},   {L"CONNECT", 4, etCONNECT},   {L"COPY", 4, etCOPY},
    {L"DEFINE", 3, etDEFINE},     {L"DESCRIBE", 4, etDESCRIBE}, {L"DISCONNECT", 4, etDISCONNECT},
    {L"HOST", 4, etHOST},         {L"PRINT", 3, etPRINT},       {L"RECOVER", 7, etRECOVER},
    {L"RUN", 3, etRUN},           {L"SHOW", 3, etSHOW},         {L"START", 3, etSTART},
    {L"VARIABLE", 3, etVARIABLE},
}};

// The kind of the first entry that matches, otherwise. An index rather than the iterator: std::array
// iterators are pointers under GCC and classes under MSVC, and no declaration of the iterator satisfies
// clang-tidy on both.
template <typename Entry, std::size_t Size, typename Predicate>
EToken FirstKind(const std::array<Entry, Size>& entries, Predicate matches, EToken otherwise)
{
    const auto index = static_cast<std::size_t>(
        std::distance(entries.begin(), std::find_if(entries.begin(), entries.end(), matches)));
    return index == Size ? otherwise : entries.at(index).kind;
}

// A word is a command if it is a whole prefix of one entry and at least that
// entry's minLength - the same rule buildTokenMap expands, so "COL", "COLU" and
// "COLUMN" all answer etCOLUMN while "COLUMNS" answers etNONE.
EToken SqlPlusCommandKind(std::wstring_view word)
{
    return FirstKind(
        SqlPlusCommandWords,
        [word](const SqlPlusCommandWord& command) {
            return word.size() >= command.minLength && word.size() <= command.word.size() &&
                   EqualsIgnoringCase(word, command.word.substr(0, word.size()));
        },
        etNONE);
}

struct OperatorKind {
    std::wstring_view text;
    EToken kind = etNONE;
};

constexpr std::array<OperatorKind, 13> TwoCharacterOperators{{
    {L">=", etGREATER_EQUAL},
    {L">>", etLABEL_END},
    {L"<=", etLESS_EQUAL},
    {L"<>", etNOT_EQUAL},
    {L"<<", etLABEL_BEGIN},
    {L"!=", etNOT_EQUAL},
    {L"~=", etNOT_EQUAL},
    {L"^=", etNOT_EQUAL},
    {L":=", etASSIGN},
    {L"=>", etASSOC},
    {L"||", etCONCAT_OP},
    {L"**", etEXPONENT},
    {L"..", etRANGE},
}};

// The kind of a one-character delimiter the token map does not declare; any other is etUNKNOWN, '+' included.
constexpr std::array<OperatorKind, 14> DelimiterKinds{{
    {L",", etCOMMA},
    {L".", etDOT},
    {L";", etSEMICOLON},
    {L"(", etLEFT_ROUND_BRACKET},
    {L")", etRIGHT_ROUND_BRACKET},
    {L"=", etEQUAL},
    {L"<", etLESS},
    {L">", etGREATER},
    {L"-", etMINUS},
    {L"*", etSTAR},
    {L"/", etSLASH},
    {L"%", etPERCENT_SIGN},
    {L"@", etAT_SIGN},
    {L":", etCOLON},
}};

template <std::size_t Size>
EToken KindOf(const std::array<OperatorKind, Size>& kinds, std::wstring_view text, EToken otherwise)
{
    return FirstKind(kinds, [text](const OperatorKind& kind) { return kind.text == text; }, otherwise);
}

// A sign is a unary prefix unless the character before it can end an operand.
// '/' and '*' cover a closing comment - as in "SELECT /*+rule*/" with "-1" on
// the next line - as well as the divide and multiply operators; '|' covers '||';
// ';' covers a sign that begins a new statement. No significant character before
// the sign (0) is the start of a statement.
bool IsUnaryContext(wchar_t previous)
{
    constexpr std::wstring_view operandStarters = L",(=<>+-/*|;";
    return previous == 0 || IsLetter(previous) || operandStarters.find(previous) != npos;
}

// Scans digits [. digits] [E [+-] digits] from digitStart, which holds a digit, and returns the end.
std::size_t NumberEnd(std::wstring_view text, std::size_t digitStart)
{
    const auto digitsEnd = [text](std::size_t pos) {
        while (pos < text.size() && IsDigit(text.at(pos))) {
            ++pos;
        }
        return pos;
    };
    std::size_t pos = digitsEnd(digitStart);
    if (pos < text.size() && text.at(pos) == L'.') {
        pos = digitsEnd(pos + 1);
    }
    if (pos >= text.size() || (text.at(pos) != L'E' && text.at(pos) != L'e')) {
        return pos;
    }
    std::size_t exponent = pos + 1;
    if (exponent < text.size() && (text.at(exponent) == L'+' || text.at(exponent) == L'-')) {
        ++exponent;
    }
    // An exponent without digits is not part of the number.
    return exponent < text.size() && IsDigit(text.at(exponent)) ? digitsEnd(exponent) : pos;
}

// The quote that closes a string, searched from `from`: a doubled quote stands for a quote and does not
// close it. npos when the string stays open past the end of the text.
std::size_t ClosingQuote(std::wstring_view text, std::size_t from)
{
    std::size_t quote = text.find(L'\'', from);
    while (quote != npos && quote + 1 < text.size() && text.at(quote + 1) == L'\'') {
        quote = text.find(L'\'', quote + 2);
    }
    return quote;
}

} // namespace

PlSqlParserEx::PlSqlParserEx(SyntaxAnalyser* analyzer, TokenMapPtr tokenMap, ReservedPtr reserved)
    : m_analyzer(analyzer), m_tokenMap(std::move(tokenMap)), m_reserved(std::move(reserved))
{
}

void PlSqlParserEx::Clear()
{
    m_literal = LiteralState::None;
    m_qClose = 0;
    m_literalToken = Token();
    m_prevLineLastNonSpace = 0;
}

PlSqlParserEx::OpenLiteral PlSqlParserEx::GetOpenLiteral() const
{
    switch (m_literal) {
    case LiteralState::None:
        return OpenLiteral::None;
    case LiteralState::Comment:
        return OpenLiteral::Comment;
    case LiteralState::SingleQuote:
    case LiteralState::QQuote:
        break;
    }
    return OpenLiteral::String;
}

void PlSqlParserEx::PutEOF(int line)
{
    m_analyzer->PutToken(MakeToken(etEOF, line, {0, 0}, std::wstring()));
}

void PlSqlParserEx::EmitEndOfLine(int line, std::size_t length) const
{
    m_analyzer->PutToken(MakeToken(etEOL, line, {length, 0}, L"\n"));
}

// ---------------------------------------------------------------------------
// PutLine - main entry point
//
// The tokenizer is fed one line at a time, so nothing inside ScanLine can
// look past the start of the current line. A '+'/'-' that begins a line would
// therefore always look like a unary sign prefix, even when it continues an
// expression from the previous line - e.g. a wrapped
//
//       endpoint_value - (LAG(...) OVER (ORDER BY endpoint_value) + 1)
//       + 1 AS vals_in_range
//
// where the second '+' is plainly binary. Because the signed-literal rule also
// tolerates whitespace between sign and digits, that mis-classification fuses
// "+ 1" into a single "+1" token and the formatted buffer no longer re-lexes to
// the original token stream (verifyFormatterLosslessness fails).
//
// Remembering the last non-space character of every line gives the next line
// the context it needs. Blank lines leave the value untouched so that
//
//       select a,
//
//              -1
//
// still sees the comma.
// ---------------------------------------------------------------------------
bool PlSqlParserEx::PutLine(int line, const wchar_t* str, int length)
{
    const std::wstring_view text(str, static_cast<std::size_t>(std::max(length, 0)));
    if (m_literal == LiteralState::None) {
        ScanLine(line, text, 0);
    } else {
        ContinueLiteral(line, text);
    }

    const auto last = std::find_if_not(text.rbegin(), text.rend(), IsBlank);
    if (last != text.rend()) {
        m_prevLineLastNonSpace = *last;
    }
    return true;
}

// Position just past the closing of the open literal on a continuation line, npos when it stays open.
std::size_t PlSqlParserEx::LiteralEnd(std::wstring_view text) const
{
    switch (m_literal) {
    case LiteralState::SingleQuote: {
        const std::size_t quote = ClosingQuote(text, 0);
        return quote == npos ? npos : quote + 1;
    }
    case LiteralState::QQuote: {
        const std::size_t close = text.find(std::wstring{m_qClose, L'\''});
        return close == npos ? npos : close + 2;
    }
    case LiteralState::Comment: {
        // The closing star must be on this line.
        const std::size_t close = text.find(L"*/");
        return close == npos ? npos : close + 2;
    }
    case LiteralState::None:
        break;
    }
    return npos;
}

// A line read while a multi-line literal is open: the literal takes the text up to its closing, and the rest
// of the line is scanned as ordinary text. It is scanned within the whole line, so that the tokens after the
// literal and the end of the line carry their place in the line, and so that the rules looking back - a sign
// after an operand, a slash alone on its line - see the literal before them.
void PlSqlParserEx::ContinueLiteral(int line, std::wstring_view text)
{
    const std::size_t end = LiteralEnd(text);
    m_literalToken.value += L'\n';
    m_literalToken.value.append(text.substr(0, end));
    if (end == npos) {
        EmitEndOfLine(line, text.size());
        return;
    }

    m_literalToken.length = static_cast<Token::size_pos>(m_literalToken.value.size());
    m_analyzer->PutToken(m_literalToken);
    m_literal = LiteralState::None;
    ScanLine(line, text, end);
}

// ---------------------------------------------------------------------------
// ScanLine - tokenise a line, or the rest of one, outside any literal
// ---------------------------------------------------------------------------
// SQL*Plus PRO[MPT] / REM[ARK]: a line command, not a statement.
// Both end at end of line and both are pure text - SQL*Plus prints a PROMPT
// and ignores a REMARK - so neither may open a statement. SqlPlusCmdNode is
// exactly that node: it completes on etEOL as well as etEOS/etEOF
// (OEPlsSqlSyntaxImpl.cpp:1664-1666). The trouble is that almost none of the
// words that reach it are ever produced. s_scriptTokens, the table listing
// all 37 command words the factory maps to that node
// (OEPlsSqlSyntaxImpl2.cpp:159-211), is commented out at
// OEPlsSqlParser.cpp:48-159, and the map actually in use - s_plsqlTokens,
// :162-369 - kept precisely one of them, EXIT at :184, until EXECUTE joined it
// at :300 for the EXEC folding fix and thirteen more at :348-360 for Tier 1.
// So the map reaches the node through those fourteen, and Tier 2 below adds
// seventeen more by kind rather than by map entry. etPROMPT and etREMARK are
// still never emitted as such - this probe turns them into etCOMMENT - so the
// "ignore ; in REM and PROMPTS" exemption at :1667-1675, the one rule written
// specifically for those two commands, still cannot fire.
//
// A leading "prompt" therefore arrives as etUNKNOWN,
// ScriptFactory::RecognizeAndCreate matches nothing, and its fallback
// GenericSqlNode runs to the next ';'. On an APEX export, which opens
//
//     prompt application/set_environment
//     ----------------------------...
//     --
//     -- ORACLE Application Express (APEX) export file
//     ----------------------------...
//     begin
//       null;
//     end;
//     /
//
// that swallowed the banner AND the block opener into one EOutlineItemType::Statement region
// spanning prompt..null; : the begin..end got no fold of its own, the comment
// run started a line late, and GetLastOutlineQuality still said oqClean, so
// nothing downstream complained. Measured, not inferred - see
// md/CodeFolding_tests.md §7.
//
// Emitting the line as a comment fixes both halves at once. It keeps the text
// out of the tree entirely, so there is no node left to swallow anything, and
// it lands in PlSqlAnalyzer's CommentSpan side table, where AppendCommentRuns
// folds it together with the '--' banner below it into a single run - the
// grouping the highlighter has always shown.
//
// Three guards, each covering a distinct false positive. Tier 2 sits inside
// the same three, and inheriting them is precisely what makes it safe:
//  - AtStatementStart(): "prompt" and "remark" are ordinary identifiers
//    everywhere else, and a column list indents them onto a line start all the
//    time (CREATE TABLE t ( / prompt VARCHAR2(10) / );). Only a
//    statement-leading one is a command. This is why the probe lives here and
//    not in the token map: a map entry is context-free and would retype every
//    such column name in the file. It is also why the formatter is untouched -
//    SimpleSyntaxAnalyser inherits the false default and keeps its own
//    Root-scope probe instead.
//  - from == 0: the rest of a line after a multi-line literal closed mid-line
//    is not a line start, and on a statement whose FIRST token is the literal
//    AtStatementStart() would still say true.
//  - whitespace or end of line after the word, which is what makes it a
//    command word rather than the front of an identifier ("prompt_log" scans
//    as one word anyway, but "rem(1)" and "prompt.foo" must not match).
//
// Tier 2 state (LineCommand). Set by this probe, consumed by the word scan,
// because only that scan knows it really did reach a word: if the first
// non-space character turns out to be a quote, a number or a two-character
// operator, the override is simply never applied and the line lexes exactly as
// it would otherwise.
//  - leadStart/leadKind: the line's first word is a Tier 2 command.
//  - setStart: the line's first word is SET, so the word after it sits in
//    GenericSetNode's parameter position and is looked up there too. That is
//    not a statement start - SET is - so without this second hook
//    "SET DEFINE OFF" would keep arriving as etUNKNOWN and fall to the
//    ePendingSql arm at OEPlsSqlSyntaxImpl.cpp:1780, which completes only on
//    a semicolon. Same swallow, different row: the Tier 1 SET case fixed
//    TIMING and PAUSE by giving them map entries, and DEFINE and DESCRIBE are
//    the two parameters that cannot get one.
void PlSqlParserEx::ScanLine(int line, std::wstring_view text, std::size_t from)
{
    Cursor cursor{line, text, from, LineCommand(), false};
    if (from == 0 && m_analyzer->AtStatementStart()) {
        ProbeLineCommand(cursor);
    }

    for (cursor.pos = SkipBlanks(text, from); cursor.pos < text.size() && !cursor.stopped;
         cursor.pos = SkipBlanks(text, cursor.pos)) {
        if (ScanQLiteral(cursor) || ScanString(cursor) || ScanQuotedName(cursor) || ScanLineComment(cursor) ||
            ScanBlockComment(cursor) || ScanSignedNumber(cursor) || ScanLoneSlash(cursor) ||
            ScanOperator(cursor)) {
            continue;
        }
        if (IsDelimiter(text.at(cursor.pos))) {
            ScanDelimiter(cursor);
        } else {
            ScanWord(cursor);
        }
    }
    if (!cursor.stopped) {
        EmitEndOfLine(line, text.size());
    }
}

void PlSqlParserEx::ProbeLineCommand(Cursor& cursor) const
{
    const std::wstring_view text = cursor.text;
    const std::size_t wordStart = SkipBlanks(text, 0);
    const std::size_t wordEnd = WordEnd(text, wordStart);
    const std::wstring_view word = text.substr(wordStart, wordEnd - wordStart);
    if (word.empty() || (wordEnd < text.size() && !IsBlank(text.at(wordEnd)))) {
        return;
    }

    if (IsSqlPlusCommentWord(word)) {
        m_analyzer->PutToken(MakeToken(etCOMMENT, cursor.line, {wordStart, text.size() - wordStart},
                                       std::wstring(text.substr(wordStart))));
        EmitEndOfLine(cursor.line, text.size());
        cursor.stopped = true;
        return;
    }
    LineCommand& command = cursor.command;
    command.leadKind = SqlPlusCommandKind(word);
    if (command.leadKind != etNONE) {
        command.leadStart = wordStart;
    } else if (EqualsIgnoringCase(word, L"SET")) {
        command.setStart = wordStart; // SET itself is in the token map; only arm the slot
    }
}

void PlSqlParserEx::OpenLiteralToken(LiteralState state, EToken type, const Cursor& cursor, std::size_t start)
{
    m_literal = state;
    m_literalToken = MakeToken(type, cursor.line, {start, 0}, std::wstring(cursor.text.substr(start)));
}

// q-quoted string: q'X...X' or nq'X...X' (X is a bracket or any char).
// 'n' spells the national-character-set variant; the quoting rules are
// identical, so both prefixes share one code path.
//
// The prefix has to be a whole token. Requiring a delimiter, whitespace or
// start-of-line immediately before it is what keeps "myq'[x]'" an
// identifier followed by a string rather than a q-literal. The word scan
// would normally swallow "myq" whole anyway, but stating the rule
// here keeps it independent of scan order.
bool PlSqlParserEx::ScanQLiteral(Cursor& cursor)
{
    const std::wstring_view text = cursor.text;
    const std::size_t start = cursor.pos;
    const auto isQ = [text](std::size_t pos) {
        return pos < text.size() && (text.at(pos) == L'q' || text.at(pos) == L'Q');
    };
    const bool national = text.at(start) == L'n' || text.at(start) == L'N';
    const std::size_t qPos = national ? start + 1 : start;
    const bool tokenStart = start == 0 || IsBlank(text.at(start - 1)) || IsDelimiter(text.at(start - 1));
    if (!isQ(qPos) || !tokenStart || qPos + 2 >= text.size() || text.at(qPos + 1) != L'\'') {
        return false;
    }
    const wchar_t close = Text::q_closer_for(text.at(qPos + 2));
    if (close == 0) {
        return false;
    }

    const std::size_t closing = text.find(std::wstring{close, L'\''}, qPos + 3);
    if (closing == npos) {
        m_qClose = close;
        OpenLiteralToken(LiteralState::QQuote, etQUOTED_STRING, cursor, start);
        EmitEndOfLine(cursor.line, text.size());
        cursor.stopped = true;
        return true;
    }
    cursor.pos = closing + 2;
    m_analyzer->PutToken(MakeToken(etQUOTED_STRING, cursor.line, {start, cursor.pos - start},
                                   std::wstring(text.substr(start, cursor.pos - start))));
    return true;
}

// Regular single-quoted string, where '' stands for a quote.
bool PlSqlParserEx::ScanString(Cursor& cursor)
{
    const std::wstring_view text = cursor.text;
    const std::size_t start = cursor.pos;
    if (text.at(start) != L'\'') {
        return false;
    }

    const std::size_t quote = ClosingQuote(text, start + 1);
    if (quote == npos) {
        // No end of line: it is internal to a multi-line string.
        OpenLiteralToken(LiteralState::SingleQuote, etQUOTED_STRING, cursor, start);
        cursor.stopped = true;
        return true;
    }
    cursor.pos = quote + 1;
    m_analyzer->PutToken(MakeToken(etQUOTED_STRING, cursor.line, {start, cursor.pos - start},
                                   std::wstring(text.substr(start, cursor.pos - start))));
    return true;
}

// Double-quoted identifier. One that is not closed (unusual) is dropped: an identifier cannot span lines.
bool PlSqlParserEx::ScanQuotedName(Cursor& cursor) const
{
    const std::wstring_view text = cursor.text;
    const std::size_t start = cursor.pos;
    if (text.at(start) != L'"') {
        return false;
    }

    const std::size_t quote = text.find(L'"', start + 1);
    if (quote == npos) {
        cursor.pos = text.size();
        return true;
    }
    cursor.pos = quote + 1;
    m_analyzer->PutToken(MakeToken(etDOUBLE_QUOTED_STRING, cursor.line, {start, cursor.pos - start},
                                   std::wstring(text.substr(start, cursor.pos - start))));
    return true;
}

bool PlSqlParserEx::ScanLineComment(Cursor& cursor) const
{
    const std::wstring_view text = cursor.text;
    const std::size_t start = cursor.pos;
    if (text.compare(start, 2, L"--") != 0) {
        return false;
    }

    m_analyzer->PutToken(
        MakeToken(etCOMMENT, cursor.line, {start, text.size() - start}, std::wstring(text.substr(start))));
    EmitEndOfLine(cursor.line, text.size());
    cursor.stopped = true;
    return true;
}

// Block comment. Its closing slash is looked for from the opening star on, so "/*/" is a whole comment.
bool PlSqlParserEx::ScanBlockComment(Cursor& cursor)
{
    const std::wstring_view text = cursor.text;
    const std::size_t start = cursor.pos;
    if (text.compare(start, 2, L"/*") != 0) {
        return false;
    }

    const std::size_t closing = text.find(L"*/", start + 1);
    if (closing == npos) {
        OpenLiteralToken(LiteralState::Comment, etCOMMENT, cursor, start);
        EmitEndOfLine(cursor.line, text.size());
        cursor.stopped = true;
        return true;
    }
    cursor.pos = closing + 2;
    m_analyzer->PutToken(MakeToken(etCOMMENT, cursor.line, {start, cursor.pos - start},
                                   std::wstring(text.substr(start, cursor.pos - start))));
    return true;
}

// Signed numeric literal: [+-][ws]digits[.digits][E[+-]digits], sent as etUNKNOWN with the blanks left out
// of its value. Unary context: the sign is a prefix to a literal, not a binary operator.
//
// "Nearest non-space char" may sit on a previous line: PutLine only
// ever sees one line, so m_prevLineLastNonSpace supplies the context
// a line-leading sign would otherwise lose. A line break does not
// turn a binary operator into a unary sign.
bool PlSqlParserEx::ScanSignedNumber(Cursor& cursor) const
{
    const std::wstring_view text = cursor.text;
    const std::size_t start = cursor.pos;
    const wchar_t sign = text.at(start);
    if (sign != L'+' && sign != L'-') {
        return false;
    }
    const std::size_t digitStart = SkipBlanks(text, start + 1);
    if (digitStart >= text.size() || !IsDigit(text.at(digitStart))) {
        return false;
    }
    const std::wstring_view before = text.substr(0, start);
    const auto previous = std::find_if_not(before.rbegin(), before.rend(), IsBlank);
    if (!IsUnaryContext(previous != before.rend() ? *previous : m_prevLineLastNonSpace)) {
        return false;
    }

    const std::size_t end = NumberEnd(text, digitStart);
    std::wstring value(1, sign);
    value.append(text.substr(digitStart, end - digitStart));
    m_analyzer->PutToken(MakeToken(etUNKNOWN, cursor.line, {start, end - start}, std::move(value)));
    cursor.pos = end;
    return true;
}

// SQL*Plus / on its own line ends the statement; any other slash is an operator.
bool PlSqlParserEx::ScanLoneSlash(Cursor& cursor) const
{
    const std::wstring_view text = cursor.text;
    const std::size_t start = cursor.pos;
    if (text.at(start) != L'/' || SkipBlanks(text, 0) != start ||
        SkipBlanks(text, start + 1) != text.size()) {
        return false;
    }

    m_analyzer->PutToken(MakeToken(etEOS, cursor.line, {start, 1}, L"/"));
    cursor.pos = start + 1;
    return true;
}

// Two-character operators, checked before the one-character delimiters.
bool PlSqlParserEx::ScanOperator(Cursor& cursor) const
{
    const std::size_t start = cursor.pos;
    const std::wstring_view pair = cursor.text.substr(start, 2);
    const EToken kind = KindOf(TwoCharacterOperators, pair, etNONE);
    if (kind == etNONE) {
        return false;
    }

    m_analyzer->PutToken(MakeToken(kind, cursor.line, {start, 2}, std::wstring(pair)));
    cursor.pos = start + 2;
    return true;
}

void PlSqlParserEx::ScanDelimiter(Cursor& cursor) const
{
    const std::size_t start = cursor.pos;
    const std::wstring value(1, cursor.text.at(start));
    const auto mapped = m_tokenMap->find(std::wstring(1, ToUpper(value.front())));
    const EToken kind = mapped != m_tokenMap->end() ? static_cast<EToken>(mapped->second)
                                                    : KindOf(DelimiterKinds, value, etUNKNOWN);
    m_analyzer->PutToken(MakeToken(kind, cursor.line, {start, 1}, value));
    cursor.pos = start + 1;
}

// A keyword or an identifier. The SQL*Plus command kinds apply only where the
// probe established the context. Matching on the start position rather than on
// "the first word seen" is what keeps this self-limiting: the override can only
// ever land on the exact character range the probe recognised.
void PlSqlParserEx::ScanWord(Cursor& cursor) const
{
    const std::size_t start = cursor.pos;
    const std::size_t end = WordEnd(cursor.text, start);
    const std::wstring_view word = cursor.text.substr(start, end - start);
    std::wstring upper;
    std::transform(word.begin(), word.end(), std::back_inserter(upper), ToUpper);

    const auto reserved = m_reserved->find(upper);
    const auto mapped = m_tokenMap->find(upper);
    EToken kind = mapped != m_tokenMap->end() ? static_cast<EToken>(mapped->second) : etUNKNOWN;

    LineCommand& command = cursor.command;
    if (start == command.leadStart) {
        kind = command.leadKind;
        command.leadStart = npos;
    } else if (start == command.setStart) {
        command.setParamNext = true; // this word IS the SET; arm the next one
        command.setStart = npos;
    } else if (command.setParamNext) {
        command.setParamNext = false; // parameter position only, never further
        const EToken commandKind = kind == etUNKNOWN ? SqlPlusCommandKind(word) : etNONE;
        kind = commandKind != etNONE ? commandKind : kind;
    }

    Token token = MakeToken(kind, cursor.line, {start, end - start}, std::wstring(word));
    token.reserved = reserved != m_reserved->end() ? reserved->second : 0;
    m_analyzer->PutToken(token);
    cursor.pos = end;
}

} // namespace PlsSql
