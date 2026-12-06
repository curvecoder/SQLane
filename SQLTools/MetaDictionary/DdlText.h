/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2015,2017 Aleksey Kochetov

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

#include <cstddef>
#include <string_view>

// The source text of the schema objects as the database returns it (PL/SQL code, view queries, trigger
// bodies): what the DDL writers skip in it before the object name, and how they copy the rest. A returned
// view points into the text it was taken from.
namespace OraMetaDict {

class TextOutput;

/// Length of the text without its trailing blanks.
[[nodiscard]] std::size_t skip_back_space(std::string_view text);

/// The first word of the text: what follows the leading blanks and punctuation, up to the next blank or
/// punctuation mark. Empty, at the end of the text, if there is none.
[[nodiscard]] std::string_view get_word_SP(std::string_view text);

/// Offset of the first character that is neither a blank nor in a comment (-- or /* */). The length of the
/// text if there is none, a comment left open included.
[[nodiscard]] std::size_t skip_space_and_comments(std::string_view text);

/// The identifier that follows the leading blanks and comments: letters, digits, '_', '$' and '#', or a
/// quoted name with its quotes (up to the end of the text if the closing quote is missing).
[[nodiscard]] std::string_view get_word_ID(std::string_view text);

/// Offset just after the name, qualified by its owner or not, that starts the text.
[[nodiscard]] std::size_t skip_db_name(std::string_view text);

[[nodiscard]] int count_lines(std::string_view text);

/// Whether the text starts with the prefix, whatever the case of its letters.
[[nodiscard]] bool starts_with_ignoring_case(std::string_view text, std::string_view prefix);

/// Whether the two texts are equal, whatever the case of their letters.
[[nodiscard]] bool equals_ignoring_case(std::string_view text, std::string_view other);

/// Writes what separates CREATE [OR REPLACE] from the kind of object: a blank when the header stays on one
/// line (SQL*Plus compatibility), otherwise a line break and the indentation. Returns the lines added.
int write_header_break(TextOutput& out, bool oneLine);

/// Writes "-- " and the comment on one line: a remark after "--" ends with its line, so each line break of
/// the comment becomes a space, or the next line of the comment would be read as code.
void write_remark(TextOutput& out, std::string_view comment);

/// Writes the text without its trailing blanks, either as it is or line by line without the trailing blanks
/// of each line (truncate); strip, with truncate only, also leaves out the empty lines.
void write_text_block(TextOutput& out, std::string_view text, bool truncate, bool strip);

/// Writes the text as write_text_block does but leaves its last line open, for a clause to follow on it.
void write_open_text_block(TextOutput& out, std::string_view text, bool truncate, bool strip);

/// Writes "&<name>_st" on a line in place of a storage clause: an SQL*Plus substitution variable named after
/// the object, in lower case, with '_' for anything but letters and digits.
void write_substituted_clause(TextOutput& out, std::string_view name);

} // namespace OraMetaDict
