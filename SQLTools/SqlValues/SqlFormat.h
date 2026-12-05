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

#pragma once

#include "SqlNumber.h"
#include "SqlValue.h"

#include <algorithm>
#include <string>
#include <string_view>

namespace SqlValues {

// The fractional seconds precision of a TIMESTAMP column, 0 to 9, as OCI describes it: a TIMESTAMP(6)
// holds 6 digits. FF without a digit writes that many, and a precision of 0 drops X as well. A value
// outside the range is brought back into it rather than refused: the precision only shapes display text.
class FractionalPrecision {
public:
    static constexpr int MaxDigits = 9;

    // The widest precision, for a value whose column is not known: every stored digit is written.
    constexpr FractionalPrecision() = default;
    constexpr explicit FractionalPrecision(int digits) : m_digits(std::clamp(digits, 0, MaxDigits)) {}

    [[nodiscard]] constexpr int Digits() const { return m_digits; }

private:
    int m_digits = MaxDigits;
};

// Oracle format models plus the grid's display state, the piece Stage 5 (plan $4.3) adds.
// Renders a typed SqlValue to UTF-8 the way the grid draws it: the six GridNls*Format strings
// (Number, Date, Timestamp, TimestampTz, IntervalYm, IntervalDs), the null marker GridNullRepresentation,
// the BLOB hex row limit GridBlobHexRowLength, and the two NLS numeric characters.
//
// Deliberately free of MFC and oci.h so the console harness compiles it next to SqlValue, and so
// the whole reader is one place rather than the per-kind literals SqlValue already knows how to
// spell on the wire. The subset is deliberately written down rather than inferred from a live
// server: the tokens it resolves are listed in the token tables of SqlFormat.cpp, and any
// token outside them is emitted literally, never silently dropped.
//
// A number is written as TO_CHAR writes it for the same model, in an AMERICAN_AMERICA session: the corpus
// of tests/oracle, generated from a live database by Export-ToCharCorpus.ps1, checks it. One difference is
// deliberate: the leading blanks (the sign position, the padding to the width of the model) are dropped.
// A value too wide for its model writes '#'s, as Oracle does. L writes '$', the grid having no currency
// setting. Outside the subset: the elements C, U, RN, X and TME. A model Oracle refuses (ORA-01481) still
// renders, its unknown characters ignored.
//
// A datetime is written as TO_CHAR writes it too, checked by the same corpus, with the same leading
// blanks dropped (the sign position of SYYYY and SCC). Oracle's calendar is followed: Julian until
// 1582-10-04, Gregorian from 1582-10-15, signed years before Christ. Names are English (AMERICAN), padded
// to nine characters (RM to four) unless FM is on, and spelled in the case of the model. TZR writes the
// numeric offset when the value carries no region. FF without a digit writes the precision of the column
// (six for a TIMESTAMP(6)), which Render receives as a FractionalPrecision, and a precision of 0 drops X
// as well. X writes the decimal character (SetDecimalChar), as Oracle writes that of the session's
// NLS_NUMERIC_CHARACTERS. Outside the subset, and not written as Oracle writes them: the elements DS, DL, TS,
// TZD, E, EE, YEAR and SYEAR, and the TH, SP, SPTH and THSP suffixes. Their letters are read as the shorter
// elements they start with (YEAR as Y, then EAR copied) or copied as they are.
//
// A live client compares the results against OCI (Tests/grid/live) and can fall back to the eager
// GetString path behind ValueTable::SetLazyRender, so a deviation is a measured choice, never a silent one.
class SqlFormat {
public:
    // Format strings, one per kind the grid draws. Time is not a kind: SqlValueKind::Date carries
    // both date and time-of-day, so Date's picture is the only one a DATE consults. Intervals get
    // two pictures because they are two unrelated types with two disjoint token sets - see
    // FormatIntervalYm/FormatIntervalDs. A token outside the set its formatter resolves is emitted
    // literally, so sharing one picture between them rendered values as the picture's own text.
    void SetNumberFormat(const std::string& f) { m_numberFormat = f; }
    void SetDateFormat(const std::string& f) { m_dateFormat = f; }
    void SetTimestampFormat(const std::string& f) { m_timestampFormat = f; }
    void SetTimestampTzFormat(const std::string& f) { m_timestampTzFormat = f; }
    void SetIntervalYmFormat(const std::string& f) { m_intervalYmFormat = f; }
    void SetIntervalDsFormat(const std::string& f) { m_intervalDsFormat = f; }

    [[nodiscard]] const std::string& NumberFormat() const { return m_numberFormat; }
    [[nodiscard]] const std::string& DateFormat() const { return m_dateFormat; }
    [[nodiscard]] const std::string& TimestampFormat() const { return m_timestampFormat; }
    [[nodiscard]] const std::string& TimestampTzFormat() const { return m_timestampTzFormat; }
    [[nodiscard]] const std::string& IntervalYmFormat() const { return m_intervalYmFormat; }
    [[nodiscard]] const std::string& IntervalDsFormat() const { return m_intervalDsFormat; }

    // True when the number picture asks for the shortest canonical text (TM/TM9), which is the form
    // the server's own implicit conversion reads back unchanged. A write-back bind needs no TO_NUMBER
    // wrapper then, and naming TM as an input format model would only add a way to fail.
    [[nodiscard]] bool IsMinimalNumberFormat() const;

    // GridNullRepresentation. An empty marker is legal and blanks NULLs.
    void SetNullText(const std::string& t) { m_nullText = t; }
    [[nodiscard]] const std::string& NullText() const { return m_nullText; }

    // GridBlobHexRowLength. 0 means "no limit"; a positive value caps a RAW's hex dump at that many
    // bytes (so the grid's long-BLOB preview has a single source of truth here too).
    void SetBlobHexRowLength(int rows) { m_blobHexRowLength = rows; }
    [[nodiscard]] int BlobHexRowLength() const { return m_blobHexRowLength; }

    void SetDecimalChar(char c) { m_decimal = c; }
    void SetGroupChar(char c) { m_group = c; }
    [[nodiscard]] char DecimalChar() const { return m_decimal; }
    [[nodiscard]] char GroupChar() const { return m_group; }

    // The display text for one arena value. Only the kinds a grid actually draws are specialised;
    // Text passes its bytes through (ValueTable short-circuits this to avoid a duplicate copy) and
    // Unsupported returns its raw bytes, so both stay readable even though neither has a picture.
    // `precision` is that of the value's column, which only a TIMESTAMP reads.
    [[nodiscard]] std::string Render(const SqlValue& v,
                                     FractionalPrecision precision = FractionalPrecision()) const;

private:
    [[nodiscard]] std::string FormatNumber(const SqlNumber& n) const;
    [[nodiscard]] std::string FormatReal(double v, int sigDigits) const;
    [[nodiscard]] std::string FormatDate(const SqlDate& d) const;
    [[nodiscard]] std::string FormatTimestamp(const SqlTimestamp& t, bool withZone,
                                              FractionalPrecision precision) const;
    [[nodiscard]] std::string FormatIntervalYm(const SqlIntervalYm& v) const;
    [[nodiscard]] std::string FormatIntervalDs(const SqlIntervalDs& v) const;
    [[nodiscard]] std::string FormatRaw(std::string_view bytes) const;

    std::string m_numberFormat = "TM9";
    std::string m_dateFormat = "YYYY-MM-DD HH24:MI:SS";
    std::string m_timestampFormat = "YYYY-MM-DD HH24:MI:SS.FF";
    std::string m_timestampTzFormat = "YYYY-MM-DD HH24:MI:SS.FF TZR";
    std::string m_intervalYmFormat;
    std::string m_intervalDsFormat;
    std::string m_nullText;
    int m_blobHexRowLength = 0;
    char m_decimal = '.';
    char m_group = ',';
};

} // namespace SqlValues
