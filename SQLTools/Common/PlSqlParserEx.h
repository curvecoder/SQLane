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

#pragma once

#include "Common/PlSqlParser.h" // Token, EToken, SyntaxAnalyser, TokenMapPtr, ReservedPtr

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace Common::PlsSql {

/*
 * PlSqlParserEx is the SQL tokeniser of the editor: formatter, smart indent and folding.
 * It replaced the former PlSqlParser lexer and adds:
 *   - signed numeric literals:   +2  -1000  -1.23E4  -1.23E-4
 *   - multi-line string literals: 'line1\nline2'  (value preserves \n)
 *   - escaped single quotes:     'Oracle''s Database'
 *   - alternative q-quoting:     q'[...]'  q'{...}'  q'(...)'  q'<...>'
 *   - multi-line q-literals spanning multiple PutLine calls
 *
 * Token values emitted for QUOTED_STRING always contain the complete
 * literal text including opening/closing delimiters and embedded newlines.
 */
class PlSqlParserEx {
public:
    PlSqlParserEx(SyntaxAnalyser* analyzer, TokenMapPtr tokenMap, ReservedPtr reserved);

    void Clear();
    bool PutLine(int line, const wchar_t* str, int length);
    void PutEOF(int line);

    // The token stream cannot express this: the end of line is sent on continuation lines too.
    // Smart indent needs it to leave literal text alone; the formatter never asks.
    enum class OpenLiteral : std::uint8_t { None, String, Comment };

    [[nodiscard]] OpenLiteral GetOpenLiteral() const;

private:
    // A literal left open at the end of a line: its closing is looked for on the next lines.
    enum class LiteralState : std::uint8_t { None, SingleQuote, QQuote, Comment };

    // The SQL*Plus command words found at the start of a statement, consumed by the word scan.
    struct LineCommand {
        EToken leadKind = etNONE;
        std::size_t leadStart = std::wstring_view::npos;
        std::size_t setStart = std::wstring_view::npos;
        bool setParamNext = false;
    };

    // The line being scanned. stopped is set when a scanner has consumed the rest of the line.
    struct Cursor {
        int line = 0;
        std::wstring_view text;
        std::size_t pos = 0;
        LineCommand command;
        bool stopped = false;
    };

    // lineStart is false when the text is the rest of a line after a literal that closed on it: it does
    // not begin at a line start even though it looks like one, and the SQL*Plus command probe depends on
    // the difference.
    void ScanLine(int line, std::wstring_view text, bool lineStart);
    void ProbeLineCommand(Cursor& cursor) const;
    void ContinueLiteral(int line, std::wstring_view text);
    [[nodiscard]] std::size_t LiteralEnd(std::wstring_view text) const;
    void OpenLiteralToken(LiteralState state, EToken type, const Cursor& cursor, std::size_t start);

    bool ScanQLiteral(Cursor& cursor);
    bool ScanString(Cursor& cursor);
    bool ScanQuotedName(Cursor& cursor) const;
    bool ScanLineComment(Cursor& cursor) const;
    bool ScanBlockComment(Cursor& cursor);
    bool ScanSignedNumber(Cursor& cursor) const;
    bool ScanLoneSlash(Cursor& cursor) const;
    bool ScanOperator(Cursor& cursor) const;
    void ScanDelimiter(Cursor& cursor) const;
    void ScanWord(Cursor& cursor) const;
    void EmitEndOfLine(int line, std::size_t length) const;

    SyntaxAnalyser* m_analyzer;
    TokenMapPtr m_tokenMap;
    ReservedPtr m_reserved;

    LiteralState m_literal = LiteralState::None;
    wchar_t m_qClose = 0; // closing delimiter of an open q-literal
    Token m_literalToken; // accumulates the open literal

    // Last non-space character of the most recent non-blank line (0 when no
    // line has been seen yet). PutLine only ever receives a single line, so
    // the signed-literal rule cannot scan back across a line break on its
    // own and would classify every line-leading '+'/'-' as a unary sign.
    // This carries the previous line's context across the break.
    //
    // Limitation: it is taken from the raw line text, so a trailing --
    // comment contributes its last character. That can only make a binary
    // sign look unary after an alphabetic comment character, which is the
    // behaviour the tokenizer already has for a same-line "ident +1".
    wchar_t m_prevLineLastNonSpace = 0;
};

} // namespace Common::PlsSql
