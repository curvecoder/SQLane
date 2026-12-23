# Changes from SQLTools 2.5 build 5

*Version française : [changes-from-original.fr.md](changes-from-original.fr.md).*

This document describes what the modified version changes in SQLTools 2.5 build 5 by Aleksey Kochetov, and why. It is intended both for users of this version and for the original author, who can take from it anything he finds useful.

- Comparison baseline: commit `526881c`, import of the sources as received.
- Measured list of every file touched: [changes-inventory.md](changes-inventory.md).
- Licence and attribution notice: [NOTICE.md](../NOTICE.md).
- The commits cited are those of this repository; `git show <commit>` gives the details.

## Overview

At commit `fb99378` (2026-11-25), out of the 2,179 original files (current figures in [changes-inventory.md](changes-inventory.md)):

- 2,070 are untouched, including 1,256 of the 1,259 third-party library files;
- 104 are modified and 5 deleted;
- 64 files are added: mostly tests (29) and the build and quality-control tooling (12).

Most of the application changes fall into four categories:

1. **Defect fixes**, each first reproduced by a failing test.
2. **Rewrites with unchanged behaviour** of fifteen modules, to make them testable and readable. Before each rewrite, tests captured the behaviour of the original code and had to pass on that code, then on the new code.
3. **Removal of dead code**: code that no other file called.
4. **Interface modernisation**, with no change in how the application works.

## Fixed defects

The numbers are those of the code review carried out on the original sources, listed in ascending order; number 13, not reproduced, is under "Defects found, not fixed". The locations refer to the original code.

- **1. `Dialogs/ConnectDlg.cpp`, `ConnectData/ConnectData2.cpp`** (`8fab4fd`, `e753c8b`)
  - **Defect:** When no master password was entered, the passwords in `connections.xml` were encrypted with the hard-coded password "none": anyone who copied the file could read them. The encryption (fcrypt, AES-256 in counter mode) had no integrity check (`fcrypt_end` never called), derived the key with PBKDF2-SHA1 at 1,000 iterations and accepted a wrong password once in 65,536 times (2-byte verifier).
  - **Fix:** Without a master password, DPAPI under the Windows account; with a master password, PBKDF2-HMAC-SHA256 at 600,000 iterations and AES-256-GCM through CNG. An original file is migrated the first time the Connect dialog opens, and a copy of it is kept (`connections.xml.v1`). See [ADR 1](adr/0001-protection-des-secrets-de-connexion.md) (in French).

- **2. `OpenGrid/OciSource.cpp`** (`45edaba`)
  - **Defect:** Grid editing derived the column to modify from the displayed header. An alias in the `SELECT` (`a AS b`) made it write to a different column from the one displayed.
  - **Fix:** Columns renamed by an alias are read-only; `a AS a`, `t.a` and `t.*` remain editable.

- **3. `SQLWorksheet/SQLWorksheetDoc3.cpp`** (`eb16a8c`)
  - **Defect:** "Execute in SQL*Plus" passed the Oracle password in clear text on the command line, visible to other processes, and repeated it in the failure message.
  - **Fix:** SQL*Plus starts with `user@alias` in its own console, and SQLTools types the password at its masked prompt.

- **4. `sqlt-launcher/sqlt-launcher.cpp`** (`fb99378`)
  - **Defect:** The executable path was passed to `CreateProcess` without quotes (`a b\x.exe` launched `a.exe`), and the configuration was first looked up in the current directory.
  - **Fix:** Path in quotes; configuration read only from the launcher's folder.

- **5. `SQLWorksheet/SQLWorksheetDoc3.cpp`** (`eb16a8c`)
  - **Defect:** "Execute in SQL*Plus" did not check the read-only mode of the connection. In practice the command was already disabled in that mode.
  - **Fix:** Second check in the command handler.

- **6. `OpenGrid/GridSourceBase.cpp` (`CopyHTML`)** (`d8689aa`)
  - **Defect:** `GlobalFree` called after `SetClipboardData`, although the clipboard has become the owner of the memory. No observed effect: Windows copies the data as soon as the call is made.
  - **Fix:** The memory is freed only if `SetClipboardData` fails; `GlobalAlloc` and `GlobalLock` are checked.

- **7. `OpenGrid/OciSource.cpp`** (`77d2bcf`)
  - **Defect:** Grid editing locks the row (`SELECT … FOR UPDATE NOWAIT`) before the `UPDATE` of a cell or the `DELETE` of a row. When the server refused the write (invalid value, child row, trigger), the error was raised without a `ROLLBACK`: in autocommit, the row stayed locked for other sessions until a manual commit or rollback.
  - **Fix:** A failed write rolls back the transaction when autocommit is on, as the "not exactly one row" case already did.

- **8. `OCI8/Connect.cpp`** (`184f399`)
  - **Defect:** A failed connection attempt (wrong password, for example) kept its OCI handles and its server attachment: each failure left a network connection open, with a server process behind it.
  - **Fix:** The failure ends any session, detaches the server and frees the handles before rethrowing the error.

- **9. `OCI8/Connect.cpp`** (`12debfd`)
  - **Defect:** The error buffer size was passed to `OCIErrorGet` in characters instead of bytes: every Oracle message was cut at 255 characters (incomplete PL/SQL error stack). `errcode` was not initialised.
  - **Fix:** Buffer of 3,072 characters, size in bytes; `errcode` initialised, explicit message when there is no error record.

- **10. `OCI8/Connect.cpp`** (`12debfd`)
  - **Defect:** ORA-28001 (password expired) was shown as a warning and the connection went on without a session: the next call failed with ORA-01012.
  - **Fix:** ORA-28001 makes the connection fail like the other errors raised while opening it.

- **11. `sqlt-launcher/sqlt-launcher.cpp`** (`fb99378`)
  - **Defect:** `strcmp` on a null pointer when the `default` attribute was missing: crash.
  - **Fix:** A missing `default` opens the selection dialog.

- **12. `sqlt-launcher/sqlt-launcher.cpp`** (`fb99378`)
  - **Defect:** Array allocated by `new[]` handed to a non-array `unique_ptr`.
  - **Fix:** `std::vector`.

- **14. `Dialogs/ConnectDlg.cpp` (`readProfiles`)** (`0791514`)
  - **Defect:** After a master password reset (password rejected, "Try again?" No, "reset master password?" Yes, Connect Settings), the loop immediately asked again for the password that had just been chosen; a typo restarted the whole cycle.
  - **Fix:** The loop resumes at the check of the new password, which succeeds, and the Connect dialog opens.

- **15. `OCI8/Connect.cpp` (`EnableOutput`, `ResetOutput`)** (`184f399`)
  - **Defect:** The "keep the size" value (`ULONG_MAX`) was compared as a size: `dbms_output.enable` was sent to the server again before every statement executed.
  - **Fix:** Condition fixed; `ResetOutput`, which no longer had any effect, is removed. Changed behaviour: output that a script disables with `dbms_output.disable` is no longer re-enabled at the next statement.

- **16. `Common/SqlFormat.cpp`** (`cd7f727`)
  - **Defect:** `EEEE` format: the exponent of a number below 1 was wrong.
  - **Fix:** Exponent counted from the units digit (0.5 is written with the exponent -1).

- **17. `Common/SqlFormat.cpp`** (`cd7f727`)
  - **Defect:** `SYYYY` format misread.
  - **Fix:** The token consumes its five characters and writes the sign as Oracle does.

- **18. `Common/SqlValue.cpp`, `Common/SqlFormat.cpp`** (`61f908c`)
  - **Defect:** The sign of a time zone offset was read from the hour alone: an offset of -00:30 was written `+00:30`.
  - **Fix:** Sign read from the hour and the minutes.

- **19. `Common/ValueDict.cpp`** (`a1f4161`)
  - **Defect:** Once the interning table was full and could not grow, insertion looped forever.
  - **Fix:** The table always keeps empty slots; a rejected value is stored without being interned.

- **20. `Common/SqlArena.cpp`** (`561156c`)
  - **Defect:** `Allocate`: rounding up a very large size overflowed.
  - **Fix:** The size is compared with the reservation before rounding.

- **21. `Common/SqlArena.cpp`** (`561156c`)
  - **Defect:** `Retract` accepted a mark taken before the reservation and set the offset to zero.
  - **Fix:** Such a mark is ignored.

- **22. `OpenGrid/ValueTable.cpp`** (`962b3ff`)
  - **Defect:** `Reserve` on a table that already held values replaced the memory area under the cells.
  - **Fix:** Growth refused when the table holds values.

- **23. `OpenGrid/StringTable.cpp`** (`5bba2b8`)
  - **Defect:** `Insert` did not check the row number (undefined behaviour).
  - **Fix:** A row outside the table is ignored.

- **24. `OpenGrid/CalcLines.h`** (`3635aa8`)
  - **Defect:** A trailing `\r` removed a line even when it did not follow a `\n`.
  - **Fix:** Only a `\r` that follows a `\n` is removed.

- **25. `OpenEditor/OEPlsSqlSyntaxImpl.inl` (`MatchesEndLabel`)** (`2db150a`)
  - **Defect:** The label of an `END` was compared with the name declared by the block case-sensitively, whereas Oracle ignores case for an unquoted name. In a package, `PROCEDURE Foo ... END FOO;` made this `END` belong to the package: Find Match and folding attached the end of the procedure to the package.
  - **Fix:** Comparison by Oracle's rule (`Common/PlSqlIdentifier.h`): case-insensitive for an unquoted name, exactly as written for a quoted name.

- **26. `SQLWorksheet/PlsSqlParser.cpp` (`PutLine`), `SQLWorksheet/PlSqlAnalyser.cpp` (`PutToken`)** (`b2f0c26`)
  - **Defect:** The end-of-line token kept the length and value of the last token of the line, and `PlSqlAnalyser` took it for a word: `CREATE PROCEDURE hr.` followed by the name on the next line gave the program the name "HR." instead of "HR.P"; a colon at the end of a line gave a bind variable of the same name.
  - **Fix:** The end of line is an empty token (length 0, no value), which `PlSqlAnalyser` ignores like a comment: the name or variable is read from the next line.

- **27. `sqlt-launcher/sqlt-launcher.cpp`** (`fb99378`)
  - **Defect:** The `EnumWindows` callback wrote the window found to an address computed from the process identifier: the launcher crashed after every launch.
  - **Fix:** Structure passed to the callback. The launcher, which no project compiled, now has its own project in `SQLTools.sln`.

- **28. `sqlt-launcher/sqlt-launcher.cpp` (configuration editor)** (`8cfa3e3`)
  - **Defect:** Deleting a program did not renumber the following rows of the list: modifying or deleting a row further down then acted on the next entry, or outside the list for the last one.
  - **Fix:** The program is found by the position of the selected row.

- **29. `Common/PlSqlParserEx.cpp` (`ContinueLiteral`)** (`b38e0da`)
  - **Defect:** On the line where a multiline literal (string, `q'…'`, `/* */` comment) closes, the rest of the line was analysed as a separate line: its tokens were placed at columns counted from the closing point. In the editor, Find Match put the cursor too early on that line; a `/` or a sign just after the closing point was taken for an end of statement or a signed number.
  - **Fix:** The rest of the line is analysed within the whole line.

- **30. `Common/PlSqlParserEx.cpp` (`LiteralEnd`)** (`b38e0da`)
  - **Defect:** On a continuation line of a string, `''` was not recognised: the first quote closed the string. Format SQL then rewrote `'a` / `b''c'` as `'a` / `b' 'c'`, which changes the string and breaks the code.
  - **Fix:** The closing quote is looked for with the same rule as on the line that opens the string.

- **31. `OpenEditor/OEHelpers_2.cpp` (`MultilineQuotesScanner::buildMap`)** (`52027f6`)
  - **Defect:** The state at the end of a line was recorded only if the line opened or closed quotes overall. A line that closes a comment and opens a string balances to zero: when the view redrew the lines below it without those above (after scrolling), it coloured them as a comment.
  - **Fix:** Any line that ends in a different state from the one it starts in is recorded (`MultilineQuotesScanner::Rescan`).

- **32. `OpenEditor/OEHelpers_3.cpp` (`Searcher::compileExpression`)** (`ca48f16`)
  - **Defect:** After an invalid regular expression, the failed pattern stayed in the cache and Boost always reported it as found: the next search selected the whole line, and "Replace All" rewrote every line of the document.
  - **Fix:** The failed pattern is no longer kept; each search reports the error.

- **33. `OpenEditor/OEWorkspaceManager.cpp` (`DoSave`), `OpenEditor/RecentFileList.cpp` (`OnCloseDocument`)** (`efddb11`)
  - **Defect:** The loop that saved the numbered bookmarks stopped before the last one (`i < RandomBookmark::LAST`): bookmark 9 was never saved, either in a workspace or in the recent files list, and was missing when the file was reopened.
  - **Fix:** Both saves take all ten numbers (`RandomBookmarkArray::GetMarkedLines`).

Fixes outside the review, in the order they were made:

- **`Common/SqlFormat.cpp`** (`d9e98c0`, `61f908c`)
  - **Defect:** Several grid format models wrote a different text from Oracle's `TO_CHAR` for the same model.
  - **Fix:** Formatting of numbers, dates and time zones aligned with `TO_CHAR`, checked against a corpus of 5,742 cases produced by a real Oracle database (`tests/oracle`). The only difference kept on purpose: leading blanks are still removed.

- **`Common/SqlFormat.cpp`, `OCI8`** (`843c197`)
  - **Defect:** `FF` without a digit did not write the precision of the `TIMESTAMP` column.
  - **Fix:** `FF` writes as many digits as the precision of the column.

- **`Common/SqlFormat.cpp`** (`afa2a29`)
  - **Defect:** With the session format, `X` wrote `.` instead of the session decimal separator (`,` in French).
  - **Fix:** Session separator.

- **`SQLWorksheet/CommandParser.cpp` (`doVariable`)** (`f1156a2`)
  - **Defect:** `VARIABLE x CHAR(5 x` was accepted: the size was rejected only if both its parentheses were missing (`&&` instead of `||`).
  - **Fix:** The size is rejected as soon as either parenthesis is missing ("Variable size must be in parentheses.").

- **`OpenEditor/OpenEditorInc.rc` (New File dialog)** (`35c73db`)
  - **Defect:** The text of the `IDC_OENF_SUBSTITUTION` button, which opens the menu of fields to insert into the template, is U+FFFD in the sources received; the button displayed `ï¿½`.
  - **Fix:** ⮟ (U+2B9F), like the regular expression buttons of the Find dialog (user's choice, since the original glyph is not known).

- **`SQLWorksheet/SQLWorksheetDoc.cpp` (`BackgroundTask_DoSqlQuickQuery`)** (`ec41cb9`)
  - **Defect:** Quick query (F11) reported only Oracle errors: any other error, such as the rejection of a query where no column has a displayable type (`XMLTYPE` alone), left an empty grid with no message, under a status that announced the query.
  - **Fix:** Every error is reported, with the query.

- **`SQLWorksheet/SQLWorksheetDoc.cpp` (`DoSqlQuickQuery`), `SQLWorksheet/QuickQueryStatus.{h,cpp}` (new)** (`4f0ccdf`)
  - **Defect:** The quick query status bar (F11, Ctrl+F11) announced "Quick query from <TABLE>": the object name was replaced only in the query. Visible when the query returns no rows.
  - **Fix:** It names the queried object, on a single line even when the selection spans several lines.

- **`OpenEditor/OEContext_3.cpp` (`SortFunctor`)** (`32ee06b`)
  - **Defect:** In descending order, the sort comparator returned `!least(e1, e2)`: since it was true for a line compared with itself, it did not respect the strict ordering that `std::sort` requires (undefined behaviour, possible out-of-bounds read).
  - **Fix:** `least(e2, e1)`: same order for distinct lines; lines with the same key stay in last-to-first order (`LineSorter`).

- **`OpenEditor/OEContext_3.cpp` (`EditContext::Sort`)** (`32ee06b`)
  - **Defect:** A line containing tabs whose key start column exceeded its raw length, but not its expanded length, received an empty key and was sorted to the top.
  - **Fix:** The key is read from the expanded line, as for longer lines (fix chosen by the user).

- **`OpenEditor/OEContext_2.cpp` (`EditContext::MoveTo`)** (`437f7e1`)
  - **Defect:** Without "cursor beyond end of line" or "beyond end of file", a position below the last line brought the cursor back to the last line but bounded its column by the length of the requested line, which is outside the text, so 0. Unreachable with the shipped settings, which allow both.
  - **Fix:** The column is bounded by the length of the destination line, as in `AdjustPosition`.

- **`OpenEditor/OEContext_3.cpp` (`space4insertion`, now `TabColumns::Padding`)** (`2d2af3c`)
  - **Defect:** With tabs kept ("Tab expand" off), the blanks inserted to reach a column were counted from the start of its tab cell and not from the starting column, when both were in the same cell: extra blanks when typing beyond the end of a line, with Tab and with block indentation; in overtype mode, blanks left after the character typed at the end of a line; Del beyond the end deleted one of these blanks instead of joining the next line.
  - **Fix:** Spaces are counted from the starting column when no tab stop separates them from it.

- **`OpenEditor/OEAutocompleteCtrl.cpp` (`CheckMatch`)** (`fa91c8f`)
  - **Defect:** The autocomplete list closes when the cursor leaves the word it completes, but the condition compared the line of the start of the word with itself: only a change of column closed it. After a Backspace at the start of a line, or an arrow key to another line, at the same column, the list stayed open under the old line.
  - **Fix:** The list closes as soon as the start of the word changes position, line or column.

- **`OpenEditor/OEContext_3.cpp` (`EditContext::Redo`)** (`57fbf42`)
  - **Defect:** After restoring the selection of the redone action, `Redo` called `SetSelection` again with the recorded selection. No effect on a non-empty selection; for an empty selection (redoing a block deletion), the empty anchor moved from the old end to the recorded position and its line was repainted once too often.
  - **Fix:** Repeated call removed: the selection is restored once, as in `Undo`.

- **`OpenEditor/OEContext_3.cpp` (`EditContext::InsertBlock`)** (`5c4be3c`)
  - **Defect:** In column mode, pasting an empty text (clipboard whose text is empty) moved the cursor up one line and selected from the cursor line to the line above; from line 0, the computation landed on line -1.
  - **Fix:** An empty paste in column mode no longer does anything: text, cursor and selection unchanged.

- **`OpenEditor/OEView_1.cpp` (`COEditorView::OnChar`)** (`b764aa0`)
  - **Defect:** In column editing mode, the character typed over a column selection was narrowed to a `char` before being written on each line: any non-ASCII character (`é`, `ç`, `€`) became a different character.
  - **Fix:** The character is passed unchanged, as for input outside column mode.

- **`OpenEditor/OEContext_3.cpp` (`EditContext::FindMatch`)** (`add336a`)
  - **Defect:** Find Match on a broken pair (a parenthesis closed by a bracket) displayed "Match brocken." in the status bar.
  - **Fix:** "Match broken." (fix chosen by the user).

- **`MetaDictionary/TextOutput.cpp` (`TextOutput::SafeWriteDBName`)** (`f97fed9`)
  - **Defect:** A name that is an SQL keyword was never quoted in the DDL: the lookup targeted keyword group 0, which is "Operators" in `languages.xml`. A column created as `"DATE"` was written `DATE` (invalid DDL), or `date` with lower-case names.
  - **Fix:** The "SQL Keywords" group is looked up by its name; `PUBLIC` stays unquoted and in upper case (fix chosen by the user).

- **`MetaDictionary/TextOutput.cpp` (`TextOutputInMEM::TrimRight`)** (`f97fed9`)
  - **Defect:** A text made only of characters to remove kept the first of them; `MetaObjects.cpp` then tests the length of the partition text to decide whether to write it.
  - **Fix:** The text becomes empty (fix chosen by the user).

- **`MetaDictionary/MetaDictionary.cpp` (`Dictionary::LookupIndex`, `LookupConstraint` and `LookupTrigger` by integer key)** (`9c449d1`)
  - **Defect:** A missing key raised `XNotFound` with a message read from an uninitialised buffer: the name cited was wrong.
  - **Fix:** The message cites the key looked up (fix approved by the user).

- **`MetaDictionary/MetaObjects.cpp` (`write_text_block`)** (`6424bae`)
  - **Defect:** In SQL*Plus mode, the length received (without trailing blanks) was ignored and the whole text read again: the trailing blank lines of a trigger, view or PL/SQL code body were written before `/`.
  - **Fix:** Only the text without its trailing blanks is written (fix chosen by the user).

- **`MetaDictionary/MetaObjects.cpp` (`Grant::Write`, `ENQUEUE` privilege)** (`6424bae`)
  - **Defect:** The call to `Dbms_Aqadm.Grant_Queue_Privilege` received an empty fourth argument (`'HR','', FALSE);`) and was not followed by a line break: the next command stayed on the same line.
  - **Fix:** Written like `DEQUEUE`: three arguments and the option, then a line break (fix chosen by the user).

- **`MetaDictionary/MetaObjects.cpp` (`skip_space_and_comments`)** (`6424bae`)
  - **Defect:** An unclosed comment at the end of the text (`/* x`, or `-- x` without a line break) made reading go past the end of the text.
  - **Fix:** Reading stops at the end of the text (fix chosen by the user).

- **`MetaDictionary/MetaObjects.cpp` (`Index::WriteIOTClause`)** (`3f1c43c`)
  - **Defect:** The DDL of a non-partitioned index-organized table lost its key compression (`COMPRESS 1`): it was read from the dictionary but written only for a partitioned table.
  - **Fix:** `COMPRESS` is written after the storage clause in both cases; a database older than 8i, which has no compression, is not affected (fix chosen by the user).

- **`MetaDictionary/MetaObjects.cpp` (`DBLink::Write`)** (`3f1c43c`)
  - **Defect:** A link with a user but no host left the indentation increased by two spaces for the rest of the DDL; a link with a host only wrote three spaces before `USING`.
  - **Fix:** The indentation is restored after the clause and `USING` takes the indentation of the line (fix chosen by the user).

- **`MetaDictionary/MetaObjects.cpp` (`DBLink::Write`, `PROMPT` line)** (`3f1c43c`)
  - **Defect:** The `PROMPT` cited the owner (`PUBLIC.REMOTE`, or `SCOTT.REMOTE` with the schema name option) whereas the statement, correctly, never writes one: a link is created in the schema of the session.
  - **Fix:** The `PROMPT` writes the name alone, like the statement (fix chosen by the user).

- **`OCI8/Datatypes.cpp` (`TimestampVar::GetValue`)** (`d6c5b31`)
  - **Defect:** When the time zone file of the Oracle client is older than that of the server (Instant Client 19 against a 26ai database or an Autonomous Database), a `TIMESTAMP WITH TIME ZONE` or `WITH LOCAL TIME ZONE` value stored with a named region (`UTC`, `EUROPE/PARIS`, scheduler dates such as `dba_scheduler_job_run_details.actual_start_date`) stopped the fetch with ORA-01805: `OCIDateTimeGetTimeZoneOffset` refuses to return its offset. The grid kept only an empty row.
  - **Fix:** After this refusal, the offset of the column is read again from the `TZH:TZM` text returned by the client (`Common/TimeZoneOffsetParser`, new); other errors stop the fetch as before.

- **`MetaDictionary/MetaObjects.cpp` (`Table::WriteDefinition`, end-of-column comments)** (`1752f50`)
  - **Defect:** A table or column comment spanning several lines was written as is after `--`: its following lines became code and the DDL no longer ran.
  - **Fix:** The line breaks of the remark become spaces; `COMMENT ON` keeps the whole text (fix chosen by the user).

- **`MetaDictionary/MetaObjects.cpp` (`Table::writeColumns`, `writePartitions`, `writeSubpartitions`)** (`1752f50`)
  - **Defect:** Alignment counted the name without its quotes: after a quoted name (`"Mixed"`), the column types, the remarks and the `VALUES` clauses of partitions and subpartitions were shifted by two.
  - **Fix:** Alignment counts the name as it is written (fix chosen by the user).

- **`MetaDictionary/MetaObjects.cpp` (`Table::WriteComments`)** (`1752f50`)
  - **Defect:** An empty line was written whenever the table had columns, even without any column comment: two empty lines at the end of the DDL of almost every table.
  - **Fix:** The empty line follows column comments only (fix chosen by the user).

- **`MetaDictionary/MetaObjects.cpp` (`Table::WriteDefinition`, "substituted storage clause" option)** (`1752f50`)
  - **Defect:** `&table_st` replaced everything after the columns: a clustered table lost `CLUSTER`, an index-organized table lost `ORGANIZATION INDEX` and its overflow, a partitioned table lost its partitions, and `CACHE` disappeared.
  - **Fix:** The variable replaces only the storage of the table, or that of the index segment for an index-organized table; the organisation, the cluster, the partitions and `CACHE` remain; a clustered table, which has no storage of its own, does not receive one (fix chosen by the user).

- **`MetaDictionary/MetaIndex.cpp` (`LongestName`, `WriteValues`)** (`d92ff37`)
  - **Defect:** Like those of a table before `1752f50`, the `VALUES` clauses of the partitions and subpartitions of an index were aligned on the length of the name without its quotes: shifted by two after a quoted name (`"p_Low"`).
  - **Fix:** Alignment counts the name as it is written (fix chosen by the user).

- **`MetaDictionary/MetaObjects.cpp` (`View::Write`, end-of-column comments)** (`501f4d0`)
  - **Defect:** As for tables before `1752f50`: a view or view column comment spanning several lines was written as is after `--`, and its following lines became code; the remarks were aligned on the column name without its quotes, shifted by two after `"Mixed"`.
  - **Fix:** The line breaks of the remark become spaces, `COMMENT ON` keeps the whole text; alignment counts the name as it is written (fix chosen by the user).

- **`MetaDictionary/MetaObjects.cpp` (`View::Write`, `WITH CHECK OPTION` and `WITH READ ONLY`)** (`501f4d0`)
  - **Defect:** The text of the view, read from `USER_VIEWS`, ends with the option without the name of its constraint; the DDL added `CONSTRAINT <view name>`: a wrong name for a named constraint, and a constraint named after the view for a generated constraint (`SYS_C…`).
  - **Fix:** The real name is written if it was given at creation, on the option line as Oracle writes it (`WITH CHECK OPTION CONSTRAINT x`), and nothing if it was generated: Oracle generates a new one (fix chosen by the user, checked by a `DBMS_METADATA.GET_DDL` round trip).

- **`MetaDictionary/MetaObjects.cpp` (`JavaSource::Write`, `PROMPT` line)** (`501f4d0`)
  - **Defect:** `PROMPT CREATE OR REPLACE JAVA SOURCE JAVA SOURCE x`: the type was written twice.
  - **Fix:** The type is written only once (fix chosen by the user).

- **`MetaDictionary/MetaObjects.cpp` (`Type::WriteAsIncopmlete`, schema extraction, `Types.sql`)** (`501f4d0`)
  - **Defect:** The "AS TABLE" test compared `sizeof(pszBuff)-1` characters (the size of a pointer, 7 on x64) instead of 5: it always failed, and the incomplete declaration `CREATE OR REPLACE TYPE x;` was also written for an `AS TABLE OF` type.
  - **Fix:** The word `TABLE` is compared in full: a nested table type no longer receives an incomplete declaration. Method renamed `Type::WriteAsIncomplete` (fix chosen by the user).

- **`OpenEditor/OEUndo.cpp` (`UndoStack::removeAllAbove`)** (`24741bc`)
  - **Defect:** After a save, an undo and then new typing, the search for the saved action among the undone actions that the typing deletes stopped before the lowest one: the saved action, just above the current position, was not seen. When all the typing was then undone, the text differed from the saved file and the modified indicator went off.
  - **Fix:** The search covers all deleted actions: the text stays marked as modified.

- **`OpenEditor/OEUndo.cpp` (`UndoStack::m_saved`)** (`24741bc`)
  - **Defect:** The saved position was kept as the address of its action. Once the action was deleted, the allocator could give the same address to the next action, which was then taken for the saved position: modified text was shown as unmodified.
  - **Fix:** The saved position is identified by a sequence number that the stack never reuses.

- **`OpenEditor/OEUndo.cpp` (`UndoStack::AppendOnInsert`)** (`24741bc`)
  - **Defect:** A character typed just after a save was added to the saved typing action: the text was still shown as unmodified, and Undo also removed the characters typed before the save.
  - **Fix:** The saved action is no longer extended: the character opens a new action, the text is marked as modified, and Undo returns to the saved text.

- **`OpenEditor/OEStorage.cpp` (`Storage::SetText`)** (`85bda11`)
  - **Defect:** A single-line text ending with a line break (`a` then CR LF) was loaded without the final empty line, both on first load and when reloading a file modified outside the application: the line ending was lost, and the next save wrote the file without it. A text of several lines was not affected.
  - **Fix:** The final empty line is added whenever a line break ends the text.

- **`OpenEditor/OEStorage.cpp` (`Delete`, `MergeLines`, `DeleteLinePart`, `ReplaceLinePart`)** (`85bda11`)
  - **Defect:** The column, counted in characters, was compared with the length of the line in bytes. On a line containing a multi-byte character (`é` in UTF-8): Del at the end of the line did not join the next line, undoing a line join split the line at the wrong place, and a deletion or replacement starting after the last character recorded an empty action or modified the line.
  - **Fix:** Columns are compared with the number of characters in the line, as on an ASCII line.

- **`OpenEditor/OEStorage.cpp` (`ConvertToCodepage`)** (`85bda11`)
  - **Defect:** Conversion to the current code page (adding or removing the BOM of a UTF-8 file) pushed two undo actions that had no effect.
  - **Fix:** The conversion does nothing when the code page does not change.

- **`OpenEditor/OEStorage.cpp` (`PreviousBookmark`)** (`85bda11`)
  - **Defect:** The search for the previous bookmark stopped before the first line: a bookmark set on line 1 was never reached by "previous bookmark" from a line below it, and the search started again from the end of the text.
  - **Fix:** The first line is examined.

- **`OpenEditor/OEStorage.cpp` (`RemoveAllBookmark`)** (`85bda11`)
  - **Defect:** With no bookmarks, the views were notified of a change to lines -1 to -1.
  - **Fix:** The views are notified only if a bookmark was removed.

- **`OpenEditor/OEStorage.cpp` (`UnlinkContext`)** (`85bda11`)
  - **Defect:** Removing a view that the text did not know read the element after the end of the list of views.
  - **Fix:** The unknown view is ignored.

- **`OpenEditor/OESettings.cpp` (`SettingsManager::CreateClass`)** (`de8d9a4`)
  - **Defect:** A class created by `CreateClass` did not get the default class values: only the settings file reader set them. It had a tab size of 0, and empty delimiters and extensions. The application does not call `CreateClass` (only the tests do): no visible effect.
  - **Fix:** The default values are the member initialisers: every new class has them.

- **`OpenEditor/OESettings.cpp` (print margins)** (`de8d9a4`)
  - **Defect:** Real numbers in the settings file were written by `_gcvt` and read back by `atof`, which follow the locale of the application (`setlocale(LC_ALL, GetLocale())` after the first load). With a locale that uses a decimal comma, a margin of 5.5 was written "5,5" and read back as 5 at the next start. Found by reading the code, not reproduced: no locale with a decimal comma is available under WSL for a test.
  - **Fix:** Real numbers are always written and read with a decimal point, whatever the locale; a whole number keeps its trailing point ("20."), as `_gcvt` wrote it.

- **`OpenEditor/OESettings.cpp` (`SettingsManager::operator=`)** (`de8d9a4`)
  - **Defect:** Copying a manager into another that did not have the same number of classes first copied the global settings and the templates, then raised the "illegal assigment" exception: the manager was left half copied.
  - **Fix:** The number of classes is checked before any copy.

- **`MetaDictionary/Loader_Cluster.cpp` (key columns)** (`989be82`)
  - **Defect:** The scale of a cluster key column was read from the precision column: a `NUMBER(10,2)` key was written `NUMBER(10,10)` in the cluster DDL.
  - **Fix:** The scale is read from `data_scale`.

- **`MetaDictionary/Loader_PLSCode.cpp` (source line read again)** (`989be82`)
  - **Defect:** A source line too long for the buffer is read again on its own into a 4 KB buffer; the check applied to column 0 (the owner) instead of the text, and the result of the second read was not checked: a line longer than 4 KB was kept truncated with no error.
  - **Fix:** The second read raises "Code loading error" when the line has disappeared or exceeds 4 KB.

- **`MetaDictionary/Loader_Index.cpp` (index partitioning)** (`b5056b6`)
  - **Defect:** The subpartitioning type of an index was read from the partitioning type column: a range-partitioned index without subpartitions was taken as range-subpartitioned, and the subpartition query ran for nothing. No effect found on the DDL written: only a global index, which Oracle does not subpartition, reads this type when writing.
  - **Fix:** The type is read from `subpartitioning_type`, as for tables.

- **`App/ConnectionTasks.cpp` (password prompt)** (`c97f544`)
  - **Defect:** For a direct connection with no saved password, the prompt joined the user name to the host: `Enter password for "sqlt_testlocalhost:1521:FREEPDB1":`.
  - **Fix:** The prompt separates the user from the target with `@`, as for a TNS alias: `"sqlt_test@localhost:1521:FREEPDB1"`. The prompt is built in `ConnectData/PasswordPrompt`, which is covered by tests.

- **`SQLWorksheet/ExplainPlanView2.cpp` (`OnContextMenu`)** (`5c566bb`)
  - **Defect:** In the execution plan context menu, Copy, Open in Editor and Export stayed greyed out even with a plan displayed: the view loads its own menu without running the update handlers, and MFC does not run them for a menu owned by the view.
  - **Fix:** The update loop of `GridView::OnContextMenu` becomes `GridView::UpdatePopupMenuState`, which the plan menu also calls; the three entries, and "Copy as Markdown", are enabled as soon as the plan has rows.

- **`SQLWorksheet/ExplainPlanView2.cpp` (`OnContextMenu`, from the keyboard)** (`5ee628a`)
  - **Defect:** When opened from the keyboard while the current plan row was out of view, the menu took the vertical start of the data area as its x coordinate and kept -1 as its y coordinate: it opened above the view.
  - **Fix:** The vertical start goes into the y coordinate, as in the grid: the menu opens at the corner of the data.

- **`SQLWorksheet/ExplainPlanView2.cpp` (`OnContextMenu`, keyboard entries)** (`d16c2a7`)
  - **Defect:** When opened from the keyboard, the plan menu always lost Find Object and Copy: the keyboard marker (-1,-1) was tested as a click outside the data.
  - **Fix:** From the keyboard, the menu is the one for a data row, which acts on the current row, as in the grid.
- **`ConnectData/ConnectDataXmlStreamer.cpp` (`write`), `ConnectData/ConnectData.cpp` (`ChangePassword`)**
  - **Defect:** Two profiles with the same signature (user and alias, or user, host, port and SID), which the original lets exist in `connections.xml`, were both written to the first element: one overwrote the other, and the second element kept its previous value. After the password migration, that second element stayed in the SQLTools format; setting a master password then failed with "Master password is invalid.", with no way out from the interface.
  - **Fix:** Each profile gets its own element back, the n-th profile of a signature going to the n-th element of that signature (`ConnectProfiles::AssignElements`, tested). A value left in the SQLTools format in a migrated file is told apart from a wrong password (`OpenFailure::LegacyNotAccepted`): when the master password changes, the profile loses its saved password, which is asked for at the next connection, instead of blocking the change.
- **`OpenEditor/OEContextBulk.cpp` (`EditContext::FindMatch`, `GetMatchInfo`)**
  - **Defect:** Find Match, and the highlight of the matching pair, in an empty document stopped on a "QuickArray" error (index out of range): the language support read line 0 of a text that has none.
  - **Fix:** Past the last line, Find Match says "Match not found." and the highlight finds nothing (tested).
- **`Markdown/MarkdownPreviewWnd.cpp` (`ShowMarkdownPreview`), `Markdown/PreviewTabPlacement.cpp`**
  - **Defect:** A new tab goes at the end of the tab bar, and "Refresh data" closes and reopens the editor tab of the report, which then came after its preview: the preview stood at the far right, then moved one place to the left at the first "Refresh data".
  - **Fix:** Each time it is shown, the preview tab is moved right after the tab of its document, in the same tab group (`PreviewTabDestination`, tested); a preview dragged to another tab group stays there.
- **`App/SQLTools.cpp` (`InitInstance`), `App/SQLTools_2.cpp` (`HandleAnotherInstanceRequest`), `App/MainFrm.cpp`**
  - **Defect:** The command line was processed through a message posted to the thread, with no window. When a SQLane started after another one had ended abruptly, the question "Terminated program snapshot ... found in Backup folder! Would you like to restore it?" opened before that message was read, and the modal loop of the question dropped it: `/profile` (a double click in SQLane Hub), `/connect` and the files to open were ignored, without a Script 1 nor the Connect box. The same loss could hit the command line another instance forwards.
  - **Fix:** The message is posted to the main window (`UM_COMMAND_LINE_PROCESS`), which a modal loop dispatches; the Connect box, and the master password when one is set, now open first, then the restore question (checked with the Hub after a SQLane was killed).
- **`Common/MyUtf.h` (`is_right_to_left_lang`)**
  - **Defect:** The function counted the Old Persian range (U+103A0 to U+103DF) among the right-to-left scripts, whereas that script is written from left to right (Unicode bidi class L). Under Windows the comparison could never be true, since a UTF-16 `wchar_t` does not hold a code point outside the basic plane; the clang-cl build of the core reported it.
  - **Fix:** The range is removed; the application under Windows behaves as before (tested).

## Defects found, not fixed

Found during the review or the rewrite, and still present in this version. They are listed so that any reader, the original author included, can check them.

- **13. `OCI8/Connect.cpp`**: Reported by the review: UTF-16 connection identifier copied as 8-bit text. Not reproduced: with Instant Client 19, `OCI_ATTR_INSTNAME` arrives as correct 8-bit text. Left as is, since a conversion from UTF-16 would break the value on this client.
- **`MetaDictionary/MetaIndex.cpp` (`WritePartitioningHeader`)**: A list-partitioned global index without a key column is written `PARTITION BY LIST ("")`. Oracle does not accept a list-partitioned global index, so the case cannot come from a database (found, and kept as is by the user's choice).
- **`MetaDictionary/MetaTable.cpp` (`Measure`)**: In an index-organized table, the last column takes the comma that separates it from the primary key, which the remark width does not count: with "end-of-column comments" and a small remark position, the remark of this column, if it is the longest, sticks to the comma (`NOT NULL,-- x`). Cosmetic.

## Code rewritten with unchanged behaviour

Each module below first received characterisation tests, green on the original code, and was then rewritten until it passed the project's strict rules (formatting, `clang-tidy` and `cppcheck` without warnings, test coverage). Public APIs changed only when necessary, and all callers were adapted in the same commit.

- **`OpenGrid/GridRowIdEdit`** (`18dd153`)
  - **Characterisation tests:** 37
  - **Changes in the code:** Reading of the `FROM` clause split into short functions.

- **`Common/JsonWriter`** (`ca052bd`)
  - **Characterisation tests:** 26
  - **Changes in the code:** UTF-8 decoder and number grammar (RFC 8259) split according to their rules.

- **`Common/SqlNumber`** (`d6f1ade`)
  - **Characterisation tests:** 24
  - **Changes in the code:** `std::array` and `bool` instead of raw arrays, same memory layout (checked by `static_assert`).

- **`Common/SqlFormat`** (`d0f269a`)
  - **Characterisation tests:** 54
  - **Changes in the code:** Format models read through a shared cursor, `constexpr` token tables, `snprintf` removed. Then aligned with `TO_CHAR` (see above).

- **`Common/SqlValue`** (`028ce53`)
  - **Characterisation tests:** 49
  - **Changes in the code:** `Compare` (complexity 88) and `ToSqlLiteral` (77) split by value type.

- **`Common/ValueDict`** (`810432a`)
  - **Characterisation tests:** 20
  - **Changes in the code:** Table held in a `std::vector`, probing and insertion shared.

- **`Common/SqlArena`** (`e638cce`)
  - **Characterisation tests:** 17
  - **Changes in the code:** Memory held by a `std::unique_ptr` with a dedicated deleter.

- **`OpenGrid/ValueTable`** (`bcddbcf`)
  - **Characterisation tests:** 83
  - **Changes in the code:** Members initialised at declaration, dedicated types for row and column ranges.

- **`OpenGrid/XlsxCellMap`** (`bb1a6d7`)
  - **Characterisation tests:** 23
  - **Changes in the code:** Conversion of each value type in its own function.

- **`OpenGrid/StringTable`, `CalcLines.h`** (`5dd39e7`)
  - **Characterisation tests:** 22
  - **Changes in the code:** Property macros replaced by hand-written accessors.

- **`SQLWorksheet/PlsSqlParser` (lexer)** (`91139e4`)
  - **Characterisation tests:** 35
  - **Changes in the code:** `EToken` becomes an `enum class`. Only intended change: a byte ≥ 0x80 no longer goes through `isspace` or `toupper`, which are undefined for a negative `char`.

- **`SQLWorksheet/ScriptAnalyser`** (`f7fd3dc`)
  - **Characterisation tests:** 21
  - **Changes in the code:** A single `constexpr` table of SQL*Plus commands, from which the two former `switch` statements are derived.

- **`SQLWorksheet/PlSqlAnalyser`** (`0efb14e`)
  - **Characterisation tests:** 19
  - **Changes in the code:** Characteristics of each statement type held in a table instead of three `switch` statements.

- **`SQLWorksheet/CommandParser`** (`7a47905`)
  - **Characterisation tests:** 91
  - **Changes in the code:** The POSIX API of `boost::regex`, whose expressions were never freed, is replaced by `std::regex`.

- **`sqlt-launcher` (`LaunchPlan`)** (`fb99378`)
  - **Characterisation tests:** 13
  - **Changes in the code:** Launch logic separated from the interface so that it can be tested.

- **`Common/PlSqlParserEx` (editor lexer)** (`296c3b3`)
  - **Characterisation tests:** 44
  - **Changes in the code:** One scanner per token kind. Only possible difference: recognition of SQL*Plus commands ignores case for ASCII letters only, instead of following the process locale (`_wcsnicmp`).

- **`OpenEditor/DelimitersMap`, `OpenEditor/LineTokenizer` (extracted from `OEHelpers`)** (`c7f8f20`)
  - **Characterisation tests:** 14
  - **Changes in the code:** Delimiter table held in a `std::bitset` and a sorted vector instead of `FastmapW`, loaded with wide characters (the caller decodes the UTF-8). The line tokenizer no longer reads the character that follows the end of the line.

- **`OpenEditor/MultilineQuotesScanner` (extracted from `OEHelpers`)** (`e374b08`)
  - **Characterisation tests:** 20
  - **Changes in the code:** Reads lines through an interface instead of `Storage`; end-of-line state as a `QuoteState`; settings as wide strings; table of first characters instead of `FastmapW`.

- **`OpenEditor/Searcher` (extracted from `OEHelpers`)** (`5cbea1b`)
  - **Characterisation tests:** 24
  - **Changes in the code:** Reads and modifies the text through an interface instead of `Storage`; same engine (wide POSIX API of Boost.Regex); options, mode and batch result as dedicated types.

- **`OpenEditor/LineId`, `OpenEditor/SequenceId` (extracted from `OEHelpers`)** (`35dda05`)
  - **Characterisation tests:** 14
  - **Changes in the code:** Comparisons return `bool`, `constexpr` constants, `assert` instead of `_ASSERTE`; `Sequence` advances by prefix `++` instead of the postfix form that returned no value (29 calls adapted).

- **`OpenEditor/RandomBookmark` (extracted from `OEHelpers`)** (`a5ac7bc`)
  - **Characterisation tests:** 11
  - **Changes in the code:** Bounds as constants instead of an enumeration, lines in a `std::array`, `assert` instead of `_ASSERTE`; the bookmark advances by prefix `++` (one call adapted).

- **`OpenEditor/LineStatusMap` (extracted from `OEHelpers`)** (`e955704`)
  - **Characterisation tests:** 10
  - **Changes in the code:** Lines in a `std::vector` instead of `Common::nvector` (same exception, same message; no stack trace in Debug for this exception any more); `Reset` takes a `LineWindow` (two calls adapted).

- **`OpenEditor/Position`, `OpenEditor/Square` (extracted from `OEHelpers`)** (`29adc83`)
  - **Characterisation tests:** 18
  - **Changes in the code:** `union` types with an anonymous `struct` became plain `struct` types (the `coordinate[]` array had no reader), fields 0 by default, `clear()` without `memset`; `intersect_not_null(a, b)` becomes `a.intersects(b)` (two calls adapted).

- **`OpenEditor/OutlineProducts` (outline types, extracted from `OEHelpers`)** (`6a6e5f7`)
  - **Characterisation tests:** 3 and 24 `static_assert`
  - **Changes in the code:** `EOutlineItemType` as an `enum class` (`oitBlock` becomes `EOutlineItemType::Block` in 11 files, same values); default values for the `depth` and `type` fields.

- **`OpenEditor/EditContextBase` (extracted from `OEHelpers`)** (`9440f36`)
  - **Characterisation tests:** 1
  - **Changes in the code:** Named parameters; protected destructor, copy and move.

- **`OpenEditor/BlockMode` (extracted from `OEHelpers`)** (`b8b09ce`)
  - **Characterisation tests:** 1
  - **Changes in the code:** `EBlockMode` as an `enum class` with fixed values, usages renamed (`ebtStream` becomes `EBlockMode::Stream`).

- **`OpenEditor/IndentType` (extracted from `OEHelpers`)** (`c34fd59`)
  - **Characterisation tests:** 1
  - **Changes in the code:** `EIndent` as an `enum class` with fixed values, usages renamed (`eiAuto` becomes `EIndent::Auto`), explicit comparisons with the `int` setting.

- **`Common/OEString`** (`71fab09`)
  - **Characterisation tests:** 65
  - **Changes in the code:** Copies shared through a `std::shared_ptr` until the first modification, current text as a `std::basic_string_view`. Only differences, in cases that no caller reached: a string no longer writes into an external text or into a shared buffer (`assign` of a shorter text, `reserve`), and a source taken from the string's own text is no longer read after being freed.

- **`Common/QuickArray`** (`259c8b6`)
  - **Characterisation tests:** 42
  - **Changes in the code:** Array built on a `std::vector`, with the original growth policy. Differences: self-assignment no longer empties the array, and appending or inserting one of its own elements no longer reads a freed buffer (no caller reached these cases); a copy reserves exactly its elements; an out-of-range `insert` throws "invalid QuickArray<T> subscript" instead of "invalid FakeArray<T> subscript"; `operator[]` checks its index too, and throws `std::out_of_range` where an out-of-range index was undefined behaviour.

- **`OpenEditor/StorageString`** (`e85caf1`)
  - **Characterisation tests:** 12
  - **Changes in the code:** `ELineStatus` and `EBookmarkGroup` as `enum class` types, with the same values. Default copy and assignment, move without copy; the one-byte packing is removed (a line grows from 36 to 40 bytes on x64): the `Tag` fits in four bytes without it. No change in behaviour.

- **`OpenEditor/TabColumns` (extracted from `EditContext`)** (`c4cf833`)
  - **Characterisation tests:** 29
  - **Changes in the code:** Conversions between indexes and columns, `tabify`, `untabify` and line slicing moved out of `OEContext_4.cpp` and `OEContext_5.cpp`; `EditContext` delegates. Differences unreachable from the editor: a tab size below 1 throws `std::invalid_argument` instead of dividing by zero, an inverted column range gives an empty text instead of an `append` of negative length, and `Tabify` no longer reads past the end of the text.

- **`OpenEditor/LineTransforms` and `OpenEditor/LineSplitter` (extracted from `EditContext`)** (`d47e497`)
  - **Characterisation tests:** 30
  - **Changes in the code:** Case, column justification and whitespace cleanup (`OEContext_5.cpp`), splitting of pasted text into lines (`getLine`, `OEContext_4.cpp`); `EditContext` delegates, `getLine` is removed. Differences unreachable from the editor: centring a text wider than the block returns it truncated instead of throwing `std::length_error`, and removing extra spaces no longer reads past the end of a line that ends with whitespace other than spaces.

- **`OpenEditor/WordBounds`, `OpenEditor/LineSorter` and `OpenEditor/CodeFragmentAligner` (extracted from `EditContext`)** (`32ee06b`)
  - **Characterisation tests:** 46
  - **Changes in the code:** Word bounds (`OEContext_2.cpp`: Ctrl+Right and Ctrl+Left, word deletion and selection), line sorting (`SortFunctor`, `OEContext_3.cpp`) and alignment of a pasted code fragment (`AlignCodeFragment`); `EditContext` delegates. The two sorting defects are listed in "Fixes outside the review". Differences unreachable from the editor: a sort key that starts before column 1 or has a negative length throws `std::invalid_argument` instead of reading before the line, and a line with tabs that contains a null character before the key gets an empty key instead of throwing `std::length_error`.

- **`OpenEditor/OEContext.h`, `OEContext_1.cpp`, `OEContext_4.cpp` and `OEContext_5.cpp` (`EditContext`: binding to the storage, search, conversions between indexes and columns, block scanning and text tools)** (`fab6848`)
  - **Characterisation tests:** 48
  - **Changes in the code:** Strict files compiled under GCC and Clang only, with the editor (`quality/strict-editor-files.txt`). Typed conversions: `inx2pos(Position)`, `pos2inx(Position, bool)`, `std::wstring_view` instead of the pointer and length pair, `adjustPosByTab(Position, TabSnap)`, `line2buff(ligne, ColumnSpan, texte, SliceFill)`, `GetScanPosition()` returns a `ScanPosition`; 92 calls adapted in `OEContext_2.cpp`, `OEContext_3.cpp` and `OEView_1`, `_2`, `_4`, `_6.cpp`. The storage check (`_CHECK_AND_THROW_`) becomes `linkedStorage()`, which throws `std::runtime_error`, and the inline accessors in the header, which checked it only in Debug, now go through it too. `ScanAndReplaceText` hands the rewriting of lines to `rewriteScannedLines`. A match found in another text is passed to that text's view through `dynamic_cast`, and throws `std::logic_error` if that text has no view (before: access through a null pointer). The `DEBUG_NEW` block is removed (leak attribution in Debug). Differences unreachable from the editor, whose callers pass a non-empty, normalised block: a scan without a block also reads its whole first line (before: nothing), and a block with inverted corners is read from its first line (before: from the start corner).

- **`OpenEditor/OEContext_2.cpp` (`EditContext`: cursor movements, words under a point)** (`437f7e1`)
  - **Characterisation tests:** 95
  - **Changes in the code:** Strict editor file (`quality/strict-editor-files.txt`). `_CHECK_ALL_PTR_` becomes `linkedStorage()`, at the top of the functions that would change the cursor before reading the text. `LineWatcher` (current line highlighting) becomes explicit and non-copyable. Each line is read once. `MoveTo` and `AdjustPosition` share the clamping of a position to the text. Commented-out code and the `DEBUG_NEW` block are removed. Fixed difference: see "Fixed defects".

- **`OpenEditor/OEContextTyping.cpp` (`EditContext`: typing, extracted from `OEContext_3.cpp`)** (`2d2af3c`)
  - **Characterisation tests:** 55
  - **Changes in the code:** Strict editor file (`quality/strict-editor-files.txt`). `_CHECK_ALL_PTR_` becomes `linkedStorage()`. The private primitives take types (`Position`, `ColumnSpan`, `std::wstring_view`) instead of pairs of integers; the calls in `OEContext_3.cpp` are adapted. `Backspace` is split into two functions, its `catch (std::out_of_range)` is replaced by an index check, and deleting a word to the left and to the right share a single body. The editor harness gains the `.tabs` directive. Fixed difference: see "Fixed defects".

- **`OpenEditor/OEContextIndent.cpp` (`EditContext`: indentation, extracted from `OEContext_3.cpp`)** (`bd06196`)
  - **Characterisation tests:** 77
  - **Changes in the code:** Strict editor file (`quality/strict-editor-files.txt`): Tab and Shift+Tab without a selection, Enter with automatic and language-aware indentation, unindenting of a closing keyword, block indent and unindent. `setLineIndent` loses its line parameter, which was always the cursor line. The lookup of the language-aware indentation for a language (`FindSmartIndent`) moves to `OESmartIndent.cpp`, which `LanguageManager::GetSmartIndent` relays. Two dead branches removed: the guard against a zero indent size (the accessors clamp it to 1) and the reset to 0 of a selection after unindenting. Original behaviour kept and tested: Enter at column 0 never indents the new line.

- **`OpenEditor/OEContextSelection.cpp` (`EditContext`: selection and undo, extracted from `OEContext_3.cpp`)** (`57fbf42`)
  - **Characterisation tests:** 43
  - **Changes in the code:** Strict editor file (`quality/strict-editor-files.txt`): undo and redo, clearing, setting and extending the selection, select all, selecting a line, extending a selection to whole lines. `_CHECK_ALL_PTR_` becomes `linkedStorage()`. Undo and redo share the restoring of the recorded selection; clearing and setting a selection share its repaint. The commented-out code in `Undo` is removed. Fixed difference: see "Fixed defects".

- **`OpenEditor/OEContextBlocks.cpp` (`EditContext`: block operations, extracted from `OEContext_3.cpp`)** (`5c4be3c`)
  - **Characterisation tests:** 48
  - **Changes in the code:** Strict editor file (`quality/strict-editor-files.txt`): copying the selection block, pasting it and deleting it, in stream and column mode. `_CHECK_ALL_PTR_` becomes `linkedStorage()`. Each mode has its own functions (copy, paste, filling of a zero-width selection, rectangular paste, deletion). Dead branches and `TRACE` removed. Fixed difference: see "Fixed defects".

- **`OpenEditor/OEContextColumns.cpp` (`EditContext`: column operations, extracted from `OEContext_3.cpp`)** (`b6ec85c`)
  - **Characterisation tests:** 36
  - **Changes in the code:** Strict editor file (`quality/strict-editor-files.txt`): typing, surrounding, indenting, unindenting and deleting to the left or right in a column selection, after converting the tabs of the block to spaces. `ColumnarSurround` takes a `SurroundPair` (opening and closing) instead of two adjacent characters; its caller `COEditorView` follows. The unindent calculation and the deletion of a column become private functions (`blanksStartBefore`, `deleteColumn`); `ASSERT` becomes `assert`; unindenting no longer walks the lines below the end of the text, which `DeleteLinePart` already ignored.

- **`OpenEditor/OEContextBulk.cpp` (`EditContext`: sorting, bookmarked lines, empty lines, fragments and templates, Find Match; last remainder of `OEContext_3.cpp`, which is deleted)** (`add336a`)
  - **Characterisation tests:** 26
  - **Changes in the code:** Strict editor file (`quality/strict-editor-files.txt`). `_CHECK_ALL_PTR_` becomes `linkedStorage()`. Sorting separates key reading, duplicate removal and status; removing empty lines and removing bookmarked lines share the deletion from last to first; Find Match computes its selection separately. `AlignCodeFragment` becomes `const`, `ExpandTemplate` takes the template by const reference; copying bookmarked lines reserves space after the contents of the received buffer. Fixed difference: see "Fixed defects".

- **`MetaDictionary/TextOutput` (DDL writing)** (`f97fed9`)
  - **Characterisation tests:** 32
  - **Changes in the code:** Strict editor file (`quality/strict-editor-files.txt`), because it reads the keywords of the PL/SQL language. A single virtual write function per stream; the base class holds the line counter. `TextOutputInMEM` keeps its text in a `std::string` (no more `malloc` or `realloc`, and no implicit copy that freed the buffer twice); `TextOutputInFILE` takes a `FILE*` and throws `std::runtime_error`; the SQL keywords are read once. `ExtractSchemaHelpers.cpp`, `SqlDocCreater.cpp` and `DbBrowserList.cpp` are adapted; `OELanguage.h` is corrected with no effect on the executable. Unreachable difference: the line counter no longer stops at a null character in the middle of a buffer (no caller writes one). Fixed differences: see "Fixed defects".

- **`MetaDictionary/MetaSettings` and `MetaDictionary/MetaDictionary` (DDL writing settings, dictionary of loaded objects)** (`9c449d1`)
  - **Characterisation tests:** 35
  - **Changes in the code:** Strict editor files. `WriteSettings` without the macros of `Common/Properties.h`: same public members, in the same order for `XmlStreamerBase`, defaults in the member initialisers, text converted as `atoi` does. `Dictionary`: one `std::map` table per object type, with `std::string` keys and `std::unique_ptr` values, lookups by `std::string_view` (callers passing `const char*` unchanged); `XNotFound` and `XAlreadyExists` derive from `std::runtime_error` (same `what()`); `LookupObject` takes an `ObjectName` and looks up the type in a case-insensitive table. `MetaObjects.{h,cpp}`, now compiled under GCC, are corrected with no effect on the executable (includes, `explicit`, `override`, initialised member, `snprintf`, an `istringstream` whose length MSVC took for an ignored mode). Adapted callers: `ExtractSchemaHelpers2.cpp`, `ExtractDDLSettings.h`, `DbBrowserList.cpp`, `DBBrowserIndexList.cpp`, `SqlDocCreater.cpp`, `SQLWorksheetDoc.cpp`. Fixed difference: see "Fixes outside the review".

- **`MetaDictionary/DdlText`, `MetaStorage`, `MetaColumn` and `MetaGrant` (first batch of `MetaObjects`: DDL source text, base object and storage clauses, columns, grants)** (`6424bae`)
  - **Characterisation tests:** 85
  - **Changes in the code:** Strict editor files, extracted from `MetaObjects.{h,cpp}`, which still includes them. Text functions take `std::string_view`; `DbObject` keeps its dictionary, its owner and its name private (`Owner()`, `Name()`, `SetOwner`, `SetName`); `TableStorage::BuildDefault` returns the default clause; `CharLengthSemantics` becomes an `enum class`; `GrantContainer` holds its grants in a `std::map` of `std::unique_ptr`; `Grant::Write` no longer returns anything. Adapted callers: the `Loader_*.cpp` files, `ExtractSchemaHelpers.cpp`, `TableTransformer.cpp`, `ObjectTree_Builder_2.cpp`. Fixed differences: see "Fixes outside the review".

- **`MetaDictionary/MetaIndex`, `MetaConstraint`, `MetaSequence` and `MetaSynonym` (second batch of `MetaObjects`: indexes and index partitions, constraints, sequences, synonyms and database links)** (`3f1c43c`)
  - **Characterisation tests:** 58
  - **Changes in the code:** Strict editor files, extracted from `MetaObjects.{h,cpp}`, which still includes them. `PartitioningType` and `IndexType` become `enum class` types (`PartitioningType::Range`, `IndexType::IotTop`...); members initialised at their declaration (`Sequence::m_bGenerated` was not, with no effect: it is never read); write functions split into named functions; `snprintf` replaced by `std::to_string`; `Constraint::WritePrimaryKeyForIOT` throws `std::runtime_error` without going through `_ASSERTE`. Adapted callers: `Loader_Index.cpp`, `Loader_Table.cpp`, `MetaObjects.cpp` (`Table`). Fixed differences: see "Fixes outside the review".

- **`MetaDictionary/MetaTable` (third batch of `MetaObjects`: tables)** (`1752f50`)
  - **Characterisation tests:** 33
  - **Changes in the code:** Strict editor file, extracted from `MetaObjects.{h,cpp}`, which still includes it. `TableType` and `TemporaryTableDuration` become `enum class` types (`TableType::Iot`, `TemporaryTableDuration::Session`...); members initialised at their declaration; `writeColumns`, `writePartitions` and the other write functions leave the public interface and become internal named functions; constraint ordering (`least_constaint`, which returned an `int`) becomes `isWrittenBefore` in `MetaConstraint`, shared with `View`; `_CHECK_AND_THROW_` replaced by `std::runtime_error` (same messages, without `_ASSERTE`). Adapted callers: `Loader_Table.cpp`, `ExtractSchemaHelpers.cpp`. Fixed differences: see "Fixes outside the review".

- **`MetaDictionary/MetaTrigger`, `MetaView`, `MetaPlsCode`, `MetaCluster` and `MetaSnapshotLog` (fourth batch of `MetaObjects`: triggers, views, PL/SQL code, types and Java sources, clusters, materialized view logs)** (`501f4d0`)
  - **Characterisation tests:** 61
  - **Changes in the code:** Strict editor files; `MetaObjects.cpp` disappears and `MetaObjects.h` now only includes the object headers. Analysis of a trigger description becomes an internal class (`TriggerDescriptionAnalyzer`); `View::WriteConstraints` and `WriteTriggers` leave the public interface; end-of-line remarks and header line breaks are shared in `DdlText` (`write_remark`, `write_header_break`, `write_open_text_block` for the view constraint); `_CHECK_AND_THROW_` replaced by `std::runtime_error` (same messages, without `_ASSERTE`). Adapted caller: `ExtractSchemaHelpers.cpp`. Fixed differences: see "Fixes outside the review".

- **`OpenEditor/OEUndo.h` and `OEUndo.cpp` (`UndoStack` and undoable actions)** (`24741bc`)
  - **Characterisation tests:** 53
  - **Changes in the code:** Strict editor files (`quality/strict-editor-files.txt`). The stack becomes a `std::deque` of owning entries (`std::unique_ptr`) that carry their group and a sequence number, instead of a linked list of raw pointers; the saved position is identified by that number. `UndoContext` no longer carries the storage, which is passed to `Undo` and `Redo`; "above the save point" becomes its `m_aboveSaved` field. Typed constructors (`Position`, `TextReplacement`, `LineStatusPair`, `SettingChange`); callers adapted in `OEStorage`, `OEContextSelection.cpp` and `OEDocument` (`UndoFileEncoding`). Without `#pragma pack(1)`, the memory counted towards the stack limit grows by a few bytes per action. The `DEBUG_NEW` block is removed. The three defects are listed in "Fixes outside the review". The reported leak of an action pushed during an undo did not exist: the action was destroyed, and a test guards this.

- **`OpenEditor/OEStorage.h` and `OEStorage.cpp` (`Storage`, the text of a document), with `OEStorageText.cpp`, `OEStorageEdit.cpp` and `OEStorageBookmarks.cpp`** (`85bda11`)
  - **Characterisation tests:** 101
  - **Changes in the code:** Strict editor files. The 1,600-line file is split by responsibility: the core (guards, views, settings, search, undo), reading and writing the text, modifying it, its bookmarks. Parameters grouped into types: `SetText(std::string_view, TextLoad)`, `IndexSpan` for part of a line, `Position`, `LineStatusPair`, `SearchOptions`; `GetLineA` returns a `std::string_view`, `GetTextA` and `GetTextW` return the text instead of writing it into a buffer (saving then copies it into the mapped file, at the cost of one copy of the text in memory), `GetMemoryUsage` returns a structure; `ScanMultilineQuotes` becomes `QuoteStateBefore`, which returns a `QuoteState`, in `Storage` as in `EditContext`. `NotificationDisabler` takes a reference. Code page conversion errors throw an exception instead of emptying the line. Callers adapted in the editing contexts, `OEUndo.cpp`, `OEDocument.cpp`, `OEWorkspaceManager.cpp`, `OEView_2.cpp`, `OEView_5.cpp`, `OEView_6.cpp` and `EditorScriptHandler.cpp`. The `#pragma warning(disable : 4309)` in `Common/Fastmap.h`, which GCC rejects, is removed: the instantiations (`bool`, `int`) do not trigger this warning. `OELanguageManager.h` declares `HighlighterBase` instead of including `OEHighlighter.h`, which only `OELanguageManager.cpp` now includes: the highlighters, outside the strict rules, are no longer read with `OEStorage.cpp`. The six defects are listed in "Fixes outside the review". `ConvertToCodepage` does push two `UndoSetCodepage` entries: one serves undo, the other redo.

- **`OpenEditor/OESettings.h` and `OESettings.cpp` (global settings, document class settings, document settings, settings manager)** (`de8d9a4`)
  - **Characterisation tests:** 44
  - **Changes in the code:** Strict editor files. Each property is declared by a macro that carries its member, initialised to its default value, and its accessors; the list of properties read and written by name in the settings file is a `constexpr` table of `SettingAware`, instead of the `PropertyBinder` of `Common/Properties.h`, which `OESettings.h` no longer includes. The setters' notification flag becomes `OpenEditor::Notify` (`No`, `Yes`) instead of a `bool`; the 158 calls that passed `false` are adapted. `EFileEncoding`, `EFileFormat` and `EBackupMode` become `enum class` types (`EFileEncoding::UTF8`, `EFileFormat::Unix`, `EBackupMode::BackupDirectory`...), and the `Encoding`, `FileBackupV2` and `FileCreateAs` properties take their type; the settings file keeps the numbers. `KeymapLayoutList` becomes a function, with `SetKeymapLayoutList`. `OES_DECL_STREAMABLE_PROPERTY` moves to `Settings/SQLToolsSettings.h`, its only other user; `Common/VisualAttributes.h` declares the copy constructor of `VisualAttributesSet` (`= default`). Adapted callers: `OEDocument`, `OEWorkspaceManager.cpp`, the editor settings pages, `OEPropPage.cpp`, `OESettingsXmlStreamer.cpp`, `SqlDocCreater.cpp`, `EditorScriptHandler.cpp`, `SQLTools.cpp`, `OEStorage`. The three defects are listed in "Fixes outside the review".

- **`MetaDictionary/Loader`, `Loader_Synonym`, `Loader_DBLink`, `Loader_Sequence`, `Loader_SnapshotLog` and `Loader_Grant` (dictionary loaders, batch 2 of item A.1)** (`4968054`)
  - **Characterisation tests:** 26
  - **Changes in the code:** Strict editor files. The loaders of the batch and `LoadObjects` take an `ObjectName` (owner, name) instead of two `const char*`, and `LoadObjects` takes a `RelatedObjects` instead of two booleans; the `stricmp` chain in `LoadObjects` becomes a type -> load table, in the same order; `Loader_Grant` distinguishes grantor and grantee with an `enum class`. `Read` reads the text of a number with `strtoll`, clamped to `int` like MSVC's `atoi`, instead of `atoi`. `Text::Substitutor` has an `explicit` constructor. Adapted callers: `DbBrowserList.cpp`, `ExtractSchemaPipeline.cpp`, `SQLWorksheetDoc.cpp`, `TableTransformer.cpp`, `Loader_Table.cpp`.

- **`MetaDictionary/Loader_PLSCode`, `Loader_Trigger`, `Loader_View`, `Loader_Cluster`, `LongTextReader.h` (dictionary loaders, batch 3 of item A.1)** (`989be82`)
  - **Characterisation tests:** 26
  - **Changes in the code:** Strict editor files. The loaders of the batch take an `ObjectName` instead of two `const char*`. Re-reading trigger and view texts that are too long for the buffer (64 KB, then 512 KB) is a loop in `LongTextReader.h` instead of a recursion. `Loader_PLSCode` creates the code objects through a type -> creation table instead of a `stricmp` chain, and splits lines with `istringstream` instead of `istrstream`; `equals_ignoring_case` moves from `Loader.cpp` to `DdlText`. A `CALL` trigger with an empty body no longer reads before the start of the string. Adapted callers: `Loader.cpp`, `ExtractSchemaPipeline.cpp`, `TableTransformer.cpp`. The two defects are listed in "Fixed defects".

- **`MetaDictionary/Loader_Constraint` and `Loader_Index` (dictionary loaders, batch 4 of item A.1)** (`b5056b6`)
  - **Characterisation tests:** 25
  - **Changes in the code:** Strict editor files. The loaders of the batch take an `ObjectName` instead of two `const char*`. `Loader_Index` reads the index type through a name -> type table, substitutes the columns missing on older servers through a table, and reads the storage of indexes, partitions and IOT overflows with a single function; partition default values go through `Loader::ReadPartitionDefault`. `load_part_info` from `Loader_Table` becomes `LoadTablePartitioning`, declared in `Loader.h`. The condition of a constraint re-read on its own throws the expected error when the constraint disappeared between the two queries. Adapted callers: `Loader.cpp`, `Loader_Table.cpp`, `Loader_Cluster.cpp`, `Loader_View.cpp`, `TableTransformer.cpp`. The defect is listed in "Fixed defects".

- **`MetaDictionary/Loader_Table`, `PartitionReader`, `VersionedColumns.h` (table loader, batch 5 of item A.1)** (`c32e054`)
  - **Characterisation tests:** 31
  - **Changes in the code:** Strict editor files; all the loaders now are. `LoadTables` takes an `ObjectName`. `PartitionReader` reads the storage, the partition default values, the partitioning type, the logging of a partition and the parent partition for `Loader_Table` and for `Loader_Index`, which had a local copy of this code; `VersionedColumns.h` holds the table of columns missing on older servers. The comment of a table or the texts of a column re-read on their own throw the expected error when the object disappeared between the two queries. Adapted callers: `Loader.cpp`, `TableTransformer.cpp`, `ExtractSchemaPipeline.cpp`.

The shared headers that these modules include (`ExceptionHelper.h`, `MyUtf.h`, `StrHelpers.h`, `QuickArray.h`, `OEString.h`, `OEHelpers.h`) were made compilable under GCC and without MFC, with no change to the application's behaviour (`56da25c`).

`StorageString` (a line of the editor text, with its `Tag` label) was moved as is from `OEHelpers.h` into `OpenEditor/StorageString.h`, outside the strict rules; `OEString.h` and `QuickArray.h` received two corrections, with no effect under Windows, so that they compile without warnings under GCC (`21b51cb`).

Generic names of the `Common` headers (2026-11-27), code moved as is and function and class names unchanged, each file now including only the headers of what it uses: `PropTreePageHelpers.h` becomes `PropTreeRows.h`, and the relay header `OpenEditor/OEPropTreePageHelpers.h`, which re-exported its functions under `OEPropTreePage::`, is removed (`fb62b1e`); `AppUtilities` is split into `ComboHistory`, `FileSystemAccess`, `ClipboardTransfer` and `ResourceText`, and the `#pragma warning (disable : 4786)` in its header, which targeted a Visual C++ 6 warning, goes with it (`87eb081`); `ExceptionHelper` becomes `ExceptionHandling` (`c256c5c`); `StrHelpers` is split into `Substitutor`, `StringTransforms`, `EscapeSequences` and `DisplayFormatting` (`981e75b`).

Names that did not comply with the generic-names rule (item A.3, 2026-12-05), code unchanged: `App/SQLUtilities` becomes `App/DbObjectNameFormatter` and `Common/TiXmlUtils` becomes `Common/XmlDocumentFile`, namespaces included (`af4a3ff`); the `Utilities/` folder disappears (`ExtractSchema/`, `Grep/` and `TableTransformer/` move under `SQLTools/`) and `ExtractSchemaHelpers` becomes the `ExtractSchema` namespace, in `ExtractSchemaWriter` and `ExtractSchemaPipeline` (`93fdcac`); in `Common/ListCtrlDataProvider.h`, `ListCtrlDataProviderHelper` becomes `ListCtrlValueFormatter` and `ListCtrlManager` becomes `ListCtrlPresenter` (`b96aeba`); six `*Manager` classes are renamed along with their files and accessors: `TempFileTracker`, `HistoryFileStore`, `OEWorkspaceStore`, `LanguageSupportFactory` (`OELanguageSupportFactory`), `SettingsCatalog` (`GetSettingsCatalog`) and `COEFileExplorerPageTree`, the settings page keeping its title "Editor::File Manager" (`7e710ba`); the grid controllers `AGridManager`, `GridManager` and their `Calc`, `Nav`, `Paint`, `Edit`, `Resize` and `Oci` layers become `*GridController`, including the `GridController*` files and the `m_pController` members (`bcdaa60`); `CommonHighlighter` becomes `KeywordHighlighter`, `CommonLanguageSupport` becomes `PairMatchLanguageSupport` (`OEPairMatchLanguageSupport`) and `OEPlsSqlFormatterCommon` becomes `OEPlsSqlFormatWriter` (`419a74f`); `Fastmap`, `FixedArray`, `NVector` and `QuickArray` move from `Common/` to `Containers/` and from the `Common` namespace to the `Containers` namespace (`2d54dd9`); `MyUtf`, `StringTransforms`, `EscapeSequences`, `AlternativeQuote`, `OEString`, `Substitutor`, `FilenameTemplate`, `JsonWriter` and `ResourceText` move from `Common/` to `Text/` and to the `Text` namespace (`47da3bd`); `AppGlobal`, `ClipboardTransfer`, `ConfigFilesLocator`, `ExceptionHandling`, `FileSystemAccess`, `GlobalMutex`, `MemoryMappedFile`, `OsException`, `OsInfo`, `SEException`, `StackTracer`, `TempFileTracker`, `clock64`, `XmlDocumentFile`, `XmlStreamerBase`, `Properties` and `GUICommandDictionary` move from `Common/` to `Platform/`, and from the `Common` namespace to the `Platform` namespace for those that were in it (`6475b55`); `SqlValue`, `SqlNumber`, `SqlFormat`, `SqlArena`, `ValueDict`, `TimeZoneOffsetParser` and `DisplayFormatting` move from `Common/` to `SqlValues/` and to the `SqlValues` namespace (`3e071ec`); `PlSqlParser`, `PlSqlParserEx` and `PlSqlIdentifier` move from `Common/` to `PlsSql/`, and the `Common::PlsSql` namespace becomes `PlsSql` (`bf1871f`); the rest of `Common/` (MFC controls and dialogs) becomes `Controls/` and the `Common` namespace becomes `Controls`, so `Common` no longer exists (`19cfa60`).

To compile the editor under GCC (batch 4 of moving `OEContext` to the strict rules, `b45cde6`), a few constructs that only MSVC accepts are corrected with no effect on the executable (missing `typename`, forward declaration of `EFileFormat` with its underlying type, `inline` on a function called from another file, qualified member address in `Properties.h`, `constexpr` tab bounds), two Win32 calls are put under `#ifdef _WIN32` (`GetLocaleInfo`, `UuidCreate`), and `EditContext` goes through two view methods for the status bar and the beep (`ShowStatus`, `Beep`), which `COEditorView` implements with the previous calls.

For the strict rules of these four files (`fab6848`), the non-strict headers that they include are corrected with no effect on the executable: explicit conversions (`OEStorage.h`, `OESettings.h`, `OETemplates.h`, `VisualAttributes.h`, `OEUndo.h`, whose `#pragma warning(disable : 4244)` disappears), `override` and `explicit` constructors (`OEUndo.h`, `OEStorage.h`, `OESettings.h`, macros in `Properties.h`), members initialised at their declaration (properties in `Properties.h`, `Template::m_sortedList`, `UndoBase`, whose constructor cleared a polymorphic object with `memset`), initialisation order of `Template`. In `OEString.h`, the `str` parameters, which shadowed `Common::str`, are renamed.

To test the dictionary loaders without a database (item A.1, batch 1, 2026-12-06, `8b07eef`), `Loader` no longer holds `OCI8::Connect` and `OCI8::BuffCursor` but a `DictionarySession` (`MetaDictionary/DictionarySession.h`), which the application implements with `OciDictionarySession`: same queries, same bindings, same read buffers, and OCI errors reach the callers unchanged. The `EServerVersion` enumeration moves to `OCI8/ServerVersion.h`. Only difference: a null bind value throws `std::invalid_argument` instead of an `OCI8::Exception` with code 0 (no caller passes one). The loaders are also compiled under GCC (`sqltools_editor`) and characterised by `tests/LoaderTests.cpp`.

## Removed code

Only code that no other file called.

- **`PlSqlParser` class (`Common/PlSqlParser.cpp`)** (`78ee515`): Never instantiated: the editor uses `PlSqlParserEx`, which does not derive from it. The types still in use remain in `PlSqlParser.h`.
- **`SQLWorksheet/BindParser.{h,cpp}`** (`91139e4`): Never instantiated: bind variables are collected by `ScriptAnalyser`.
- **`OCI8/Conversions.{h,cpp}`** (`e426451`): No caller. The code contained two defects that had no effect: writing one byte past the end of a buffer, and indexing a table with a signed `char`.
- **`q_ident_char`, `CommandParser::IsEmpty/IsCompleted/IsExecutable` and a few parameters that were never passed** (`91139e4`, `7a47905`): No caller.
- **`DelimitersMap::Get`, `DelimitersMap::m_cszDefDelimiters`, `LineTokenizer::cbSpaceChar`, `cbVirtSpaceChar` and `cbTabChar`** (`c7f8f20`): No caller.
- **`parsingLength` parameter of `MultilineQuotesScanner::ScanLine`, indexes returned by its `Add*Quotes` functions, `spair` in `OEHighlighter.cpp`** (`e374b08`): No reader.
- **`persistent` parameter and self-destruction of `Searcher`, second attempt in `Searcher::Find`** (`5cbea1b`): No non-persistent searcher was ever attached; the condition for the second attempt was always 1.
- **`LineStatusMap(int baseLine, int count)` constructor** (`e955704`): No caller: the views and the harness create the map empty, then fill it with `Reset`.
- **`ConnectData::Encrypt` in the old format and `entropy_fun` (`ConnectData/ConnectData2.cpp`)** (`e753c8b`): Replaced by `SecretKeyring`; the old format is now only read, for migration (`LegacyDecrypt`).
- **`OpenEditor/OEHelpers.h`** (`241e010`): Emptied by the split into components; each file includes the headers of what it uses, and the names that its `using` declarations imported into the `OpenEditor` namespace are qualified where the qualification was missing.
- **`OEString::first`, `max_size`, `is_static_str`, `Common/OEString.cpp`** (`71fab09`): No caller; the `.cpp` file contained only an empty namespace.
- **`QuickArray::init`, `first`, `last() const`, `push_back()`, `swap`, `cut`, `free`, `extract`, `operator new`, `Common/QuickArray.cpp` (`FakeArray`)** (`259c8b6`): No caller; `FakeArray` was used only by `QuickArray`.
- **`Common/RecArray.{h,cpp}`, `ConnectData/ConnectData3.cpp`** (`b22bb97`): No caller: no file included `RecArray`; `ConnectData3.cpp` contained only two unused `static` functions and the old import of connections from the registry, commented out.
- **`TextOutputInMFCFile`, `TextOutput::Fill`, `GetIndent` and `IsLowerDBName`, `TextOutputInMEM::Realloc` and `operator const char*`, `CHECK_OPER_ERROR` and `CHECK_WRITE_ERROR` in `TextOutput.cpp` (`MetaDictionary/TextOutput`)** (`f97fed9`): No caller, except `Realloc`, used only for the 256 KB and 64 KB reservation of the `SqlDocCreater` buffers, and the conversion operator, replaced by `GetData()` in `SqlDocCreater` and `DbBrowserList`.
- **`Dictionary::Destroy*` and `DestroyAll`, the const `LookupObject`, the const `Lookup*` functions except `LookupUser` and `LookupTablespace`, ten `Enum*` functions, sixteen `InitIterators` without a definition, the lookups by integer key except those for indexes, constraints and triggers, `CreateSnapshot`, the `*Ptr`, `*Map` and `*MapIter` typedefs, the `cnDb*` constants (`MetaDictionary/MetaDictionary`); `PlsCode::GetDefExt`, identical to the one in `DbObject` (`MetaDictionary/MetaObjects.h`)** (`9c449d1`): No caller. `destroy_object` threw `XNotFound` when the deletion succeeded, `DestroyAll` left out Java sources, and the const `LookupObject` expected the type `JAVA_SOURCE` instead of `JAVA SOURCE`. Only caller of `CreateSnapshot`: `Loader_Snapshot.cpp`, which is not in the project.
- **`GrantContainer::DestroyGrant`, `skip_space`, the sorting of grants by `least` and the `sort` parameter of `EnumGrants` (`MetaDictionary/MetaObjects`); the `IsDefault()` tests with no effect on a "DEFAULT" tablespace (`Loader_Index.cpp`, `Loader_Table.cpp`)** (`6424bae`): No caller for the first two; `DestroyGrant` threw `XNotFound` when the deletion succeeded. The sorting changed nothing: the grants of a container all have the same owner or the same grantee. `IsDefault()` only reads the state: the call had no effect (removal chosen by the user, behaviour unchanged).
- **`Snapshot` class, `Loader_Snapshot.cpp`, `Dictionary::LookupSnapshot` and `Loader::LoadSnapshots` (`MetaDictionary`)** (`501f4d0`): No caller: `LoadSnapshots` was never called and `Loader_Snapshot.cpp` was not in the project. `LookupObject` no longer knows the "SNAPSHOT" type and answers "Invalid object type", as for any unknown type.
- **`Loader::Close`, `Loader::m_isOpen` and the inheritance from `OCI8::Object` (`MetaDictionary/Loader`)** (`8b07eef`): `m_isOpen` was never set to true: `Close`, called by the connection on disconnect, changed nothing, and the "Loader is already open!" check in `Init` always passed.
- **`UndoInsertLine`, `UndoBase::AboveSaved`, `GetGroupId`, `SetGroupId` and `IsAppendable`, `UndoStack::IsSavedPos`, `Size` and `debug_checking`, the `UndoOverwrite` constructor taking an `OEStringW` (`OpenEditor/OEUndo`)** (`24741bc`): `UndoInsertLine` was pushed only by `Storage::InsertLine`, which is called only during an undo, when the stack records nothing; `Size` was declared without a definition; `debug_checking` was called only by an empty macro. The others served the linked list, replaced by the sequence numbers, or had no caller. The `typeid` check in `Push` compared the type of a pointer with that of an object: always true.
- **`Storage::GetChar`, `GetCodepageName`, `GetTextLengthW`, `ResetLineStatusOnSave` (merged into `SetSavedUndoPos`, its only caller), the `Position*` parameter of the `UndoGroup` constructor, `EditContext::GetMemoryUsage` (`OpenEditor/OEStorage`, `OEContext.h`)** (`85bda11`): No caller, or no caller left once saving moved to `GetTextW`: no `UndoGroup` received a position.
- **`GlobalSettings::GetSysPrintMeasuremnt`, `SettingsManager::DestroyClass`, the `PO_LOAD_ON_INIT_ONLY` options set by the `GlobalSettings` constructor, the friends and forward declarations of classes that do not exist (`SettingsManagerReader`, `SettingsManagerWriter`, `TemplateCollectionReader`, `TemplateCollectionWriter`, `SettingsReader`, `SyntaxAnalizer`, `Highlighter`, `Language`) (`OpenEditor/OESettings`)** (`de8d9a4`): No caller; the load option was not read anywhere.
- **`MetaDictionary/Config.h`** (`c32e054`): Held only the `TEST_LOADING_OVERFLOW` debug switch (reduced buffers to test the re-reading of long texts), whose last reader was `Loader_Table`; the fake session tests cover this re-reading.
- **Dialog templates `IDD_PLAN_VIEWER`, `IDD_DB_DELETE`, `IDD_DFP_DIRSELECT` (`SQLTools.rc`, `Controls/DirSelectDlg.dlg`) and `IDD_OE_SQL_FORMAT2` (`OpenEditor/OpenEditorInc.rc`), the `CDeleteTableDataDlg` class (`DatabaseBrowser/DeleteTableDataDlg.{h,cpp}`), the `_MFC_VER < 0x0600` branch of `CDirSelectDlg`, the `View.ExplainPlan` command (`ID_SQL_PLAN_VIEWER`) and their identifiers** (`0d2a50f`): Never created: no code opened these templates; `CDeleteTableDataDlg` was called only by a commented-out `OnDelete`; the `CDirSelectDlg` branch compiled only with an MFC older than 6.0; `View.ExplainPlan` had no handler, no menu and no shortcut.
- **Classic "Fonts and Colors" page (`Controls/VisualAttributesPage.{h,cpp}`, template `IDD_OE_PROP_FONT_COLORS`) and the `ColourPickerXP` library (`ThirdParty/ColourPickerXP/`)** (`9b06f0d`): No settings sheet created the page any more; it had been replaced by the tree page `CVisualAttributesPageTree`. It was the only user of `ColourPickerXP`, whose clause "no commercial use without the author's permission" is a restriction that GPL v3 does not allow to be added.

## Visible interface changes

With no change in functionality:

- flat theme for toolbars, tabs and panes, except in high contrast mode (`e83f917`, `9c53581`);
- toolbar icons redrawn in 32 bits from the Fluent UI System Icons, at 16 and 24 pixels (`43e15db`), then coloured by family of functions, two-tone (light fill, darker outline), with neutral commands kept as a grey outline (roadmap item 8). The look is chosen in **Tools > Settings > Editor > General > Icon style** and applies at the next start (a warning says so, like for the keymap layout): **Colour** (default), **Colour (strong)** (fill in the full colour of the family, grey outline) or **Monochrome** (the grey outline alone, as the toolbar icons were before the colour). The three sets of bitmaps are in the executable, generated by `tools/toolbar_icons.py`; an unknown value in the settings file gives **Colour**;
- the last SQLTools 2.5 images redrawn the same way, in the three icon styles: pane icons (Object Viewer, Object List, Properties, Find in Files, Open Files, Code Outline, Snippets) and Object List buttons, image lists of the object types and their states, autocompletion, Output, Find in Files and Code Outline (roadmap item 8). Oracle object types have a colour and a shape each: table in blue, view in teal, procedure, function, package and type in violet, trigger in amber, sequence in grey, index in brown. The Object List buttons now load the small icon size, where the original drew its 32 x 32 icon about 16 pixels wide with a margin. Two bitmaps never loaded by the original (`connect.bmp`, `db_obj_state_list.bmp`) are removed;
- Segoe UI 9 pt font in dialogs (`6a89872`);
- support for the DPI of the main screen: toolbars, image lists, editor gutter, grid, property trees and column widths follow the screen scale (`9f49323`, `c614502`, `a415cd4`, `2e3663f`, `eedf5a4`, `aa3ef12`); at 125%, the "OVR" indicator in the status bar is no longer cut off under the size grip, and the "Black & White printing" checkbox in Page Setup is no longer truncated (`a12d5e0`);
- labels of the "New File" dialog left-aligned at the same width; "Category" was right-aligned (`e8bfcec`).

With a change in functionality:

- grid formatting follows Oracle's `TO_CHAR` (see "Fixed defects");
- "Execute in SQL*Plus" types the password at the prompt instead of passing it as an argument (`eb16a8c`);
- Markdown export (roadmap item 1): the grid has a twelfth export format, "Markdown table", offered for the clipboard, the editor and files (`.md`), and a "Copy As > Markdown" command. It writes a GitHub Flavored Markdown table: column names in the header (always written; the "With column headers" checkbox is greyed out for this format), numeric columns right-aligned, `|` written as `\|`, backslashes doubled, each line break written as `<br>` and a NULL written as an empty cell; a transposed grid gives the field names in the first column and the numbered records in the header. The execution plan context menu gains "Copy as Markdown": the whole plan, collapsed steps included, with the `id` and `parent_id` columns and the operation indented by two `&nbsp;` per level. The format choice per destination in "Copy/Export Options" now lists only the formats offered for that destination, instead of assuming they form a contiguous sequence. The help ("Data Grid") describes the format;
- database health report (roadmap item 2): "Tools > Administration > Database Health Report", enabled while connected, runs four read-only checks in the background (usage of permanent tablespaces, accounts whose password has expired or expires within 14 days or that are locked, invalid objects by schema, unusable indexes and index partitions; the last two leave out the schemas Oracle maintains), then writes a Markdown report and its measures in JSON to `Reports\<database>\health-<date>-<time>.md` and `.json` under the settings folder and opens the report in an editor tab. The report lists the checks that could not run, with the reason (a missing privilege on a DBA view, for example), so that a report without findings is not read as a healthy database; the proposed scripts are in an appendix and none is run;
- space usage report (roadmap item 3): "Tools > Administration > Space Usage Report", enabled while connected, reads the dictionary in the background and writes `Reports\<database>\space-<date>-<time>.md` under the settings folder, then opens it in an editor tab. It lists the tablespaces (permanent, undo and temporary: allocated, used and free space, maximum size with autoextend, share of the maximum used; a temporary tablespace counts as used the blocks its sort segments hold, on every instance, because `DBA_TEMP_FREE_SPACE` describes the shared TEMP of Autonomous Database apart from its files and showed more used than allocated), the schemas largest first with the schemas Oracle maintains grouped on one line, and the 20 largest segments, where a LOB segment also shows the table and column it belongs to. Nothing is run on the database;
- a grid stops saving edits when a worksheet moves the rows of its table: after a successful `ALTER TABLE ... SHRINK SPACE`, `ALTER TABLE ... MOVE` (partitions included) or `FLASHBACK TABLE`, every worksheet grid whose query reads that table becomes read-only until the query runs again, and the output of the worksheet that ran the statement names each such grid. These statements give the rows new ROWIDs, by which the grid writes; after a shrink, an old ROWID can come to address another row once inserts refill the freed space, which the row count of the write cannot reveal. A grid on a table reorganised by another session or program is still only protected by that row count;
- tablespaces script (roadmap item 3): "Tools > Administration > Tablespaces Script", enabled while connected, reads the tablespaces of the container and their files in the background and writes `Reports\<database>\tablespaces-<date>-<time>.sql` under the settings folder, then opens it in an editor tab. Every statement is a comment, filled with the names and sizes of the database: the next file of a smallfile tablespace beside its files, `RESIZE` and `AUTOEXTEND` of each file or of a bigfile tablespace, and a `CREATE` of each kind of tablespace. Nothing is run on the database;
- users script (roadmap item 3): "Tools > Administration > Users Script", enabled while connected, reads the accounts of the container that Oracle does not maintain, with their quotas, roles and system privileges, in the background and writes `Reports\<database>\users-<date>-<time>.sql` under the settings folder, then opens it in an editor tab. Every statement is a comment, filled with the values of the database, and `<password>` stands where a password goes: password change and expiry, lock or unlock, tablespaces, quotas, profile, the revoke of each grant, and a `CREATE USER` template. Nothing is run on the database;
- Windows 11 look (roadmap item 7, steps 1 and 2): the floating panes and toolbars get the rounded corners of Windows 11 (no change on Windows 10), and the hover highlights, checked buttons, document and pane tabs and tab close buttons are drawn rounded. The original drew them square. The toolbars, panes, tab strips, status bar and title bar (Windows 11) are drawn on a white ground, which the *White menus, toolbars and panes* setting (Tools > Settings > Editor > General) turns back to the grey of the system, and on Windows 11 the border of the main window is drawn in a light blue that *Colour the window border* and *Window border colour* control;
- the SQL history no longer keeps passwords: the password of an `IDENTIFIED BY` clause (`ALTER USER`, `CREATE USER`, `CREATE DATABASE LINK`, including `VALUES` and `REPLACE`) is replaced by `<password>` before the statement is added to the history, which is saved to disk. The original kept the statement as typed;
- settings of the administration tools (roadmap item 3): a page "Administration" in "Tools > Settings" sets the thresholds of the health report (tablespace used, warning and critical, 85 % and 95 % by default; warning before a password expires, 14 days) and the limits of the reclaimable space script (smallest segment looked at, 10 MB; smallest reclaimable share, 20 %; smallest gain on a data file, 10 MB). The page refuses a critical level that is not above the warning level; out-of-range values in a settings file edited by hand give way to the defaults. Before, these values were fixed in the code;
- refresh of a report or script (roadmap item 3): when the administration tools find a report or script of the same kind for the database under `Reports\<database>`, they ask whether to refresh the last one, rewritten under its own name and reopened, to write a new one, or to keep neither. Before, each run wrote a new timestamped file;
- database diagram (roadmap item 4): "Diagram" in the context menu of the tables of the Schema Browser, and "Tools > Schema Diagram", enabled while connected, read the dictionary in the background and write `Reports\<database>\diagram-<schema>[-<table>]-<date>-<time>.md` under the settings folder, a Mermaid `erDiagram` of the tables with their columns, types and keys, then open it with its preview. The first draws the selected tables and the tables of the schema linked to them by a foreign key; the second draws the schema chosen in the Object List (the current schema before the list is filled), cut to its 60 most linked tables, and lists the others. Nothing is run on the database;
- Markdown preview (roadmap item 12): "View > Markdown Preview" shows the active editor document rendered in a preview tab beside the editor tabs, one per document, through WebView2, the Edge engine that Windows provides; the health and space reports open it themselves. The text of the page runs no script, and its links open in the default browser; the preview runs Mermaid, embedded in the executable, on the diagram blocks of a page only. The loader `WebView2Loader.dll` ships beside `SQLane.exe`; without it or without the WebView2 runtime, the tab says what is missing. The tab names the document above the page, with two buttons: **Refresh data** runs again the report that wrote the document (health, space usage or diagram, written during this run of SQLane) and rewrites the same file without asking, once connected to the same database, at the same place in the page; **Stop**, enabled while that run lasts, cancels it, as "Session > Cancel" does; **Redraw** renders the text of the editor again. Saving the document also renders it again, where the reader was in the page;
- sessions and blocking scripts (roadmap item 3): "Tools > Administration > Sessions Script" and "Tools > Administration > Blocking Sessions Script", enabled while connected, read `V$SESSION` in the background and write `Reports\<database>\sessions-<date>-<time>.sql` or `blocking-<date>-<time>.sql` under the settings folder, then open it in an editor tab. The first lists the user sessions but your own, with their client, wait, blocker and SQL; the second draws who blocks whom. Each `ALTER SYSTEM KILL SESSION` is a comment: nothing is run on the database;
- invalid objects script (roadmap item 3): "Tools > Administration > Invalid Objects Script", enabled while connected, reads the dictionary in the background and writes `Reports\<database>\recompile-<date>-<time>.sql` under the settings folder, then opens it in an editor tab. For each user schema with invalid objects it writes a comment listing them and a `DBMS_UTILITY.COMPILE_SCHEMA` block that compiles only the invalid ones, then a query of the objects still invalid. Nothing is run on the database;
- unindexed foreign keys script (roadmap item 3): "Tools > Administration > Unindexed Foreign Keys Script", enabled while connected, reads the dictionary in the background and writes `Reports\<database>\fk-indexes-<date>-<time>.sql` under the settings folder, then opens it in an editor tab. It proposes a `CREATE INDEX` for each enabled foreign key of the user schemas that no index covers (an index covers a key when its leading columns are the columns of the key, in any order), largest child table first, with a comment naming the key, its columns and its parent table. Nothing is run on the database;
- cancel of a background task: "Session > Cancel" (and the Stop button of a preview) stops a report, script or diagram being written as well as the statement running. The reads of the dictionary check the cancel before each statement and each row, so a task caught between two statements stops too; it writes no file. A cancelled task is reported in the status bar ("Task ... cancelled.") instead of an error box with ORA-01013, for every background task;
- reclaimable space script (roadmap item 3): "Tools > Administration > Reclaimable Space Script...", enabled while connected, asks whether to measure the segments exactly with `DBMS_SPACE` (full mode, 12c and later) or to estimate the tables from their optimizer statistics (quick mode), reads the dictionary in the background, and writes `Reports\<database>\reclaim-<date>-<time>.sql` under the settings folder, then opens it in an editor tab. The script proposes, in this order, `PURGE TABLESPACE ... USER ...` for the recycle bin, `ALTER TABLE ... SHRINK SPACE CASCADE` (or `MOVE ONLINE`, `MOVE`, `ALTER INDEX ... SHRINK SPACE`) for the segments of at least 10 MB with at least 20 % reclaimable, and `ALTER DATABASE DATAFILE ... RESIZE` for the data files with at least 10 MB above their last used block. It states the mode, the limits, the reason a table cannot be shrunk, and that SHRINK SPACE and MOVE change the ROWIDs a grid uses to save its edits. Nothing is run on the database;
- the program is called SQLane: title, "About" window, executable `SQLane.exe`, help file `SQLane.chm`, version information and a new icon (blue tile, database cylinder crossed by an amber track, produced by `tools/app_icon.py`). The copyright and the name of the original author remain displayed. The help refers to SQLane, states in "About" that it is a modified, unofficial version, and describes in "Initial setup" the new settings folder (`%APPDATA%\SQLane`) and the import of settings; the version history of the original ("What's new") and the launcher examples keep the SQLTools name. SQLane has no installer: it is distributed as a portable version, a zip archive to extract anywhere (`__Package/do.bat` and `do_x64.bat`, using `Compress-Archive` instead of `pkzip25`), with `SQLane.exe` and `SQLane.chm` under these names in both 32 and 64 bits (the original renamed them `SQLToolsU.exe` or `SQLTools_x64.exe`). The NSIS scripts of the original and their icons (`InstallSQLTools14.ico`, `Uninstall.ico`, `UninstallSQLTools14.ico`) are removed, and `__Install` becomes `__Package`. The `sqlt-launcher.xml` in the archive is an example for SQLane (two programs, Instant Client 23ai and Oracle client 19c, with paths to adapt and a comment that describes each attribute) instead of the paths on the original author's machine;
- the help describes how saved passwords are protected ("Initial setup", "Connect Settings"): without a master password, by the Windows account, with the consequence for a portable copy used on several machines; it still referred to the default password of the original;
- settings are no longer shared with the original SQLTools: registry key `HKCU\Software\SQLane\SQLane` instead of `HKCU\Software\KochWare\SQLToolsU`, folder `%APPDATA%\SQLane` instead of `%APPDATA%\GNU\SQLToolsU`, document type `SQLane.Document`, and separate names for the single instance, the main window class, the automation window and the locks on settings files. On first launch, SQLane offers to copy the SQLTools settings (files, except the `Instances` folder, and window layout); the SQLTools settings are only read. Without SQLTools 2.5, the import from the old non-Unicode version (`%APPDATA%\GNU\SQLTools`) is still offered, as in the original;
- the Help menu item "SQLane on the Web" ("SQLTools on the Web" in the original) opens https://github.com/curvecoder/SQLane instead of www.sqltools.net, and the "About" window shows this address. Error messages that pointed to the forum of the original no longer do: the grid drawing exception asks the user to report the problem on the repository's issues page, the failure to allocate an OCI handle says to check that an Oracle client with the same architecture (32 or 64 bits) as the program is installed, and the crash report (32-bit version) also points to this issues page;
- the "About SQLane" window states that this is a modified, unofficial version of SQLTools by Aleksey Kochetov, modified by curvecoder since 2026-11-21, and asks users to report problems on the GitHub page rather than to the original author (dated modification notice required by section 5a of GPL version 3); "Development tools for Oracle 8i/9i/10g/11g/12c" becomes "Development tool for Oracle databases". The original copyright and contributors remain displayed;
- SQLane has its own numbering, using semantic versioning (MAJOR.MINOR.PATCH), and starts at 1.0.0 instead of continuing from "2.5 build 4" of the original, so that the two programs are not confused. The build number becomes the patch number: the window title shows "SQLane 1.0.0 x64" ("SQLane 2.5b4x64" before; "SQLane 1.0.0" in 32 bits), the "About" window and the crash report show "SQLane 1.0.0 64-bit" or "32-bit" ("SQLane 2.5 build 4 64-bit" before), the version information of the executable shows 1.0.0.0 ("2, 5, 0, 4" before) and the help shows "SQLane 1.0". `__Package/do.bat` and `do_x64.bat` no longer take a build number as an argument: they read the version of the compiled `SQLane.exe` and produce `SQLane_1.0.0.zip` and `SQLane_1.0.0_x64.zip` (`SQLane_25b<build>…` before). The registry key for the window layout (`Workspace_2.5.2`) keeps its name: it is the key that the import of SQLTools settings fills;
- saved passwords are protected by the Windows account when no master password is entered: the warning about the "none" password disappears, and the Connect Settings label says what an empty master password means. `connections.xml` moves to version 2, which the original SQLTools rejects; the copy `connections.xml.v1` allows going back. A profile whose saved password cannot be read remains usable: the dialog reports it once and the password is asked for again (`8fab4fd`, `e753c8b`);
- `connections.xml` prepares SQLane Hub (roadmap item 11): each connection gains the attributes `Folder` (its folder, "A/B/C", empty at the root), `Client` (the named Oracle client it is started with) and `NlsLang` (its own `NLS_LANG`), written empty by SQLane, and the file may hold a `<Folders>` section (the folders, kept even when empty, with their colour and default Oracle client) and an `<OracleClients>` section (each client's bin folder, `ORACLE_HOME`, `TNS_ADMIN` and `NLS_LANG`). SQLane reads these sections without changing them and never writes them back, so that it cannot overwrite what the Hub saved; the original SQLTools already rejects this file (version 2);
- new command line option `/profile=<profile>` (roadmap item 11, for SQLane Hub): connects to a saved connection named `user@alias`, `user@host:port:sid` or `user@host:port/service`, without a password on the command line where `/connect=` shows it to other processes. It opens the Connect dialog on that profile and confirms it at once when its password is saved (the master password is asked for as usual); otherwise the dialog stays open on it, and an unknown profile is reported before the dialog shows the list. `/profile=` always starts a new instance and cannot be combined with `/connect=`, `/nolog` or `/reuse`;
- new program SQLane Hub (`SQLaneHub.exe`, roadmap item 11, first version): next to `SQLane.exe`, it shows the saved connections of `connections.xml` as a tree of their folders, a coloured folder marked by a square of its colour, and opens a connection, by double-click or Enter, in a SQLane of its own started with `/profile=` and the environment of the connection's Oracle client. Each SQLane keeps its own window, without caption, laid over the tab area of the Hub and owned by it; its tab carries the colour of its folder. Opening a connection that already has a tab asks whether to start another SQLane on it, and otherwise brings that tab back; the cross of a tab, or Ctrl+F4, asks its SQLane to close, and closing the Hub asks every SQLane, the Hub staying open when one of them is kept open. The Hub only reads `connections.xml` (F5 reads it again) and never sees a password. SQLane itself is unchanged and runs without the Hub;
- SQLane Hub edits the tree (roadmap item 11, lot 4a): a context menu and an Edit menu create, rename in place and delete folders, a folder being deleted moves its connections and subfolders one level up and no connection is ever deleted; connections and folders are moved by drag and drop, a connection without an Oracle client taking the default client of its new folder; Properties sets a folder's name, tab colour and default client, and a connection's Oracle client and `NLS_LANG`; "Oracle Clients..." edits the list of named clients, a client still in use cannot be removed. The Hub reads `connections.xml` again before each change and writes only the `Folder`, `Client` and `NlsLang` attributes and the `<Folders>` and `<OracleClients>` sections; it reloads the tree when SQLane changes the file. SQLane, when it writes a connection back, now keeps these three attributes as the file has them instead of its own copy, read when its Connect dialog opened.
- SQLane Hub tests a client (roadmap item 11, lot 4b): a "Test" button in the properties of a connection tests the Oracle client and `NLS_LANG` chosen in the dialog on that connection, and one in "Oracle Clients" tests the client as edited on every connection that uses it. The Hub starts itself again as `SQLaneHub.exe /probe <OCI folder> <target>...`, with the environment SQLane would get, so that the OCI.DLL it loads never stays in the Hub; that process reads the version of the client and asks the listener of each target for a server process, without a session and so without a password, then reports on its standard output. The result window shows the path of OCI.DLL, its version and, per connection, "listener reached" with the time taken or the Oracle error; a test still running after 60 seconds is stopped, and closing the window stops it;
- SQLane Hub replaces `sqlt-launcher` (roadmap item 11, lot 5): the launcher, its sample `sqlt-launcher.xml`, its help page and its tests are removed, and the archive holds `SQLaneHub.exe` beside `SQLane.exe` instead of the `Launcher` folder. "Import..." in the Oracle Clients window of the Hub reads an existing `sqlt-launcher.xml` and adds each named `<program>` as an Oracle client (Oracle client folder, `ORACLE_HOME`, `TNS_ADMIN`, `NLS_LANG`; the path of SQLane is not kept, the Hub starts the SQLane beside it). A client already in the list keeps its settings; the window says which clients were imported and which were left as they were, and nothing is saved before OK. A file that does not declare UTF-8 is read in the ANSI code page, as the launcher wrote it. The help page "SQLane Hub" replaces the launcher's;
- The Connect dialog shows the folders of SQLane Hub (roadmap item 11): a tree on the left of the list, "All connections" then the folders of `connections.xml`, each with the colour mark the Hub gives it. Choosing a folder lists its connections and those of its subfolders, with the columns, sorting and filters of the list unchanged; the dialog opens on "All connections". A connection saved or connected for the first time goes to the folder chosen, or, with "All connections", keeps the folder of the profile it was typed over; an existing connection stays where the Hub put it. Folders are still created, renamed and moved in the Hub only. The dialog is wider by the width of the tree.
- SQLane Hub, tree of connections: the bar between the tree and the tabs is dragged to widen or narrow the tree, which keeps at least 120 pixels, as do the tabs; the width is stored in `HKCU\Software\SQLane\SQLaneHub\Layout`. A search box above the tree (Ctrl+F, Edit > Find Connection) shows only the connections whose label or folder holds the text typed, without regard to case, with the folders above them expanded; the selection goes to the first connection found when the one selected is not among them, Down or Enter moves to the tree, Escape empties the box and the folders collapsed before the search are collapsed again. New Folder empties the box first, an empty folder matching no search. Connection Properties gains a Folder list, the root then every folder of the tree: OK moves the connection there in the same change as its client, a connection left without a client taking the default client of its new folder as when it is dragged. The menu bar of the Hub is white, the window colour, instead of the grey of the system menu colour.
- SQLane Hub drawn flat on white, as the Windows 11 look of SQLane: no sunken borders around the tree and the search box, which gets a rounded border (blue while it has the focus) and a magnifier; a light rule marks the splitter; taller rows in the tree; a white title bar on Windows 11. The tabs are drawn by the Hub: a square in the colour of the folder before the label, a line under the current tab in that colour (blue without one), a light grey behind the tab under the mouse, and with no tab "Double-click a connection to open it". The status line is a window of the Hub drawn on white under a rule, in place of the MFC status bar. The SQLane of a tab is placed right under the row of tabs. In high contrast, every colour is the one of the system. A press on the splitter that Windows takes for a double click also starts a drag.
- The menu bar of SQLane is drawn on white too while *White menus, toolbars and panes* is on, with and without a document open, as the toolbars under it. It kept the grey of the system menu colour: being a menu of Windows, not a bar of MFC, the white style did not reach it.
- The thin lines of the white chrome take one colour, a pale blue by default, which *Separator colour* (Tools > Settings > Editor > General, after *Window border colour*) sets; it takes effect at the next start. It is used for the borders of the panes and of the tab strips, the separators between toolbar buttons and the borders of the toolbar rows, the borders of the views (the editor, the result grid, the file and recent files lists), the edge of the editor margin, and the lines of the grid and of its headers. The editor margin and ruler, the bar between the editor and the results, and the grid headers lose the grey of the system for the window colour; the headers are drawn flat, a selected header shaded in the line colour, where the original drew them raised. These parts kept the greys and sunken 3D edges of the system, which the white style did not reach. With *White menus, toolbars and panes* off, or in high contrast, nothing changes.
- SQLane starts without an Oracle client (`OCI.DLL` is delay-loaded): in the original, and in SQLane before, a missing `OCI.DLL` stopped the program at start-up, so a SQLane started on its own needed the client folder in `PATH`. The client is loaded by the first connection: the one chosen for it in SQLane Hub (`Client` of `connections.xml`), whether the Hub or the user started SQLane, or else the `OCI.DLL` of `PATH`. The Hub names the client it starts SQLane with in `SQLANE_ORACLE_CLIENT`, so that SQLane does not apply it twice. A missing `OCI.DLL`, or one of the wrong kind (32-bit and 64-bit), is reported by the connection that needed it, with what to do. A SQLane cannot change client once loaded: a connection of another client, chosen in the Connect dialog, is offered in a new SQLane started with that client, and its **Test** button says so instead of testing.
- A connection with no Oracle client of its own takes the default client of its folder, inherited from the folders above, in SQLane started on its own as in SQLane Hub: SQLane read the client of the connection only, so a connection saved into a folder from the Connect dialog, or left without a client, loaded the `OCI.DLL` of `PATH` when SQLane was started without the Hub. The status bar of the Hub adds "(folder)" to a client that comes from the folder.
- SQLane Hub, context menu of the tree: **Move To** lists every folder, the root first, the current one checked and greyed, and moves the connection or the folder chosen there; a folder is not offered its own branch. It reaches the folders a search hides, where dragging cannot.
- SQLane Hub: **View > Connections Pane** (Ctrl+B) hides the search box and the tree, the tabs taking the whole width, and shows them again; Ctrl+F shows them too, and the choice is stored in `HKCU\Software\SQLane\SQLaneHub\Layout`.
- With *White menus, toolbars and panes*, the left and bottom edges of a toolbar, left to the bar beside or below it since the pale-blue rules, were painted by no one: the connection bar, drawn composited, showed them black. They are painted white.
- Activity log: SQLane and SQLane Hub write what they do in a `Logs` folder beside their executable, one file a day for each program (`SQLane-2026-12-10.log`, `SQLaneHub-2026-12-10.log`), the instances of SQLane of a day sharing a file; each line gives the time to the millisecond, the process, the thread, the level and the event. SQLane logs its start (version, command line with the password of `/connect` masked), the connections and disconnections, the Oracle errors, the tasks that fail, the exceptions, and Load DDL step by step (where it was asked, whether the DDL preferences opened, with which owner window, and how they closed, the objects written); the Hub logs the SQLane it starts, hosts and sees end. A file older than seven days is removed at the start of its program. Load DDL was reported to do nothing at times, without a message, in a SQLane hosted by the Hub, and could not be reproduced: the log is there to say where it stops next time. A folder that cannot be written leaves the program as it was, without a log.
- SQLane Hub no longer hosts SQLane (roadmap item 13, lot 1): each connection opened starts SQLane in its own ordinary window, with its caption, its frame and its place in the taskbar, as if started alone; the Hub becomes a narrow window holding the search box and the tree, and keeps the folders, the Oracle clients and the start of SQLane with the client of the connection. The tabs, the splitter, File > Close Tab (Ctrl+F4) and View > Connections Pane (Ctrl+B) are removed. Opening a connection already open asks whether to start another SQLane on it; No brings the open one back to the foreground, restored if minimized. Closing the Hub leaves the SQLane it started open. The folder colour, shown on the tabs, now shows on the folder icons of the tree only; in Folder Properties, "Tab colour" becomes "Colour". Why: taking over the window of another process gave faults of foreground, focus and modal dialogs, and Load DDL that sometimes did nothing in a hosted SQLane may come from it.
- SQLane Hub lists the open sessions (roadmap item 13, lot 2): under the tree, "Open sessions (n)" shows one row per SQLane running, those the Hub started first, in the order it started them, then the others, started on their own or before the Hub was, by process. A row is labelled by the connection the title of that SQLane names, so a SQLane connected elsewhere since shows where it is now; a SQLane not connected keeps the label of the connection the Hub started it on, or "SQLane (not connected)". A SQLane started by the Hub on a connection of a coloured folder shows that folder, in its colour; the others show the icon of SQLane. Double-click or Enter brings that SQLane to the foreground, restored if minimized. The list is read again four times a second; the titles are read without sending a message to SQLane (`InternalGetWindowText`), so a SQLane busy with a long query does not freeze the Hub. The count at the right of the status line counts these rows.
- SQLane Hub switches sessions from anywhere (roadmap item 13, lot 3): while the Hub runs, Ctrl+Alt+S, from any program, opens a small window in the middle of the screen with the open sessions, the first SQLane other than the one in front selected. Typing keeps the sessions whose label holds every word typed, without regard to case; Up, Down and Tab move, Enter or a double click brings the SQLane chosen forward, Escape or a click elsewhere closes the window, and Ctrl+Alt+S pressed again moves to the next row. File > Switch Session does the same. The close button of the Hub now hides it in the notification area, where it keeps the shortcut, with a balloon the first time; its icon shows the Hub on a click and offers Show SQLane Hub, Switch Session and Exit; File > Exit ends the Hub. Only one Hub runs at a time: starting it again shows the one running. When another program holds Ctrl+Alt+S, the Hub writes so in its log and the switcher opens from the menus only.
- Short title for SQLane (roadmap item 13, lot 4): the main window shows the connection, then the active document, such as "SCOTT@PROD - Script 1", or "SQLane - Script 1" when not connected, so that the taskbar, Alt+Tab and the session switcher of the Hub tell the SQLanes apart. Before, it read "SCOTT@PROD - SQLane 2.1.0 x64 - Script 1"; the version is still in Help > About. The workspace, when *Show workspace name in the application title bar* is set, follows the connection: "SCOTT@PROD - {work} - Script 1". Fixed at the same time: after connecting or disconnecting, the title lost the active document until another document was activated. Message boxes take the same caption without the document.
- SQLane Hub opens in the middle of the work area of the screen under the mouse, no taller than that area; before, Windows placed it at its default position. Its scroll bars, those of the tree and of the list of sessions, are thin and blue, as the rest of the Hub: a line of the accent colour at rest, wider over a light grey track under the mouse or while dragged, without arrows. The Hub draws them over the grey bars of the controls (`HubScrollBar`), which keep their own scrolling; a drag of the thumb, a click on the track (one page) and the wheel scroll the control, and the thumb follows any other scrolling. The place and length of the thumb come from `ScrollThumbGeometry` (tested). In high contrast the colours are those of the system.
- Schema Browser, **Compile** (views, code, triggers, types, synonyms, invalid objects): `ALTER ... COMPILE` succeeds even when the object stays invalid (ORA-24344, success with compilation error), and the original showed nothing, so one had to query `ALL_ERRORS` to learn why. After the last object of the command, SQLane reads the status and the errors of each object compiled, and of the body of a package or a type (`SchemaTools::ReadCompilationOutcome`, tested). When one stays invalid, a **Compilation Errors** window counts them ("1 of 3 compiled objects is still invalid.") and lists each error: the object, its line and column (none for a view, to which Oracle gives line 0) and the Oracle message; an invalid object without a recorded error says so. **Load DDL**, or a double click, loads the object into the editor, which shows the errors of PL/SQL code at their line; **Copy** puts the list on the clipboard. When every object is valid, the status bar says so. An object whose `ALTER` failed keeps its error box and is left out.
- Worksheet: the errors of a view are shown, and those of `ALTER ... COMPILE`. `CREATE [OR REPLACE] [[NO] FORCE] VIEW` is read as a view (`PlSqlAnalyser`, tested): after it, the errors Oracle recorded go to the Output tab, as for a procedure, on the line of the statement, since Oracle gives them line 0; before, a view created with errors (`FORCE`) only said it was created. The words `[NO] FORCE`, `EDITIONABLE`, `NONEDITIONABLE` and `EDITIONING` after `CREATE [OR REPLACE]` are skipped, so that `CREATE OR REPLACE EDITIONABLE PACKAGE`, which the original did not recognize, is read as a package too. `ALTER VIEW`, `PROCEDURE`, `FUNCTION`, `PACKAGE`, `TRIGGER` or `TYPE ... COMPILE` reads the status and the errors of the unit (`CommandParser::GetCompiledObject`, tested) and writes each error on the line of the statement, with its place in the stored source; an invalid unit without a recorded error says so.
- Tools > Administration > **Invalid Objects Script**: under the comment line of each schema, each object listed that has a recorded error gets a comment with its first error, its place and the number of the others (`-- PACKAGE BODY PAYROLL, line 12, column 5: PLS-00201: ... (and 1 more error)`), read from `DBA_ERRORS` with the objects; an object invalidated by a change in an object it depends on has none.
- Tools > Administration > **Invalid Objects Script** asks first for the scope of the script in a **Report Scope** dialog: schemas, objects, excluded objects and types. Each field takes several patterns separated by commas, without regard to case; `%` or `*` matches any text; `SCHEMA.NAME` names an object of one schema (`HR.EMPLOYEES, APP_%.ORDERS_%`); a name between double quotes is taken as is. The patterns reach Oracle as bind variables only. A preview, read again in the background half a second after the last key and stoppable, lists the objects kept (the first 200), their total, and what each pattern matches on its own, in red when nothing. The fields are kept per tool in the registry. The script states the scope under its title; when the scope keeps objects by name, exclusion or type, it compiles each object alone (`ALTER ... COMPILE`, `COMPILE BODY` for a body, `RESOLVE` for a Java class) instead of `DBMS_UTILITY.COMPILE_SCHEMA`, which would compile the whole schema. The other administration tools ask for their scope in the same dialog, with the fields that apply to them:
  - **Health Report**: schemas, for the checks of invalid objects, unusable indexes and accounts; tablespaces, for the check of their usage. The report states the scope under its title, or only that it is limited when the names are masked.
  - **Space Usage**: schemas, tablespaces, objects, excluded objects and segment types. With no field filled, it still lists every schema, those Oracle maintains included. The tablespaces keep their whole totals; only the tablespaces field limits them.
  - **Reclaimable Space Script**: the same fields, for tables and indexes. The recycle bin follows the schemas and tablespaces, the data files the tablespaces only.
  - **Unindexed Foreign Keys Script**: schemas and child tables, excluded tables included.
  - **Sessions Script**: users and session status (ACTIVE, INACTIVE). **Blocking Sessions Script** keeps no scope: a blocking chain is shown whole.
  - **Tablespaces Script**: tablespaces and contents (PERMANENT, TEMPORARY, UNDO).
  - **Users Script**: accounts.
  A report run again from its tab keeps the scope it was written with.

## Third-party libraries

Only `ColourPickerXP` has been removed (see its row below); otherwise `SQLTools.vcxproj` compiles the same third-party files as the original. The licences below are those stated in the files themselves.

| Component | Author | Stated licence | Status |
|---|---|---|---|
| `boost_1_88_0` | Boost | Boost Software License 1.0 | Unchanged. `CommandParser` no longer uses `boost::regex`, but the editor, the search in files and the loading of errors still use it. |
| `libxlsxwriter` | John McNamara | BSD 2-clause | Unchanged |
| `zlib` | Jean-loup Gailly, Mark Adler | zlib licence | Unchanged |
| `tinyxml` | Lee Thomason | zlib licence | Unchanged |
| `TextEncodingDetect` | Jonathan Bennett | Apache 2.0 | Unchanged |
| `Cryptography` | Brian Gladman | Author's BSD licence | Unchanged; now used only to read the old `connections.xml` format |
| `PropTree` | Scott Ramsay | Modification and redistribution permitted if a modification notice accompanies the copyright | **Modified**: sizes and indents scaled to the screen (`2e3663f`), notice added in the three files touched |
| `CTreePropSheet` | Sven Wiegand | See header | Unchanged |
| `ColourPickerXP` | Zorglab | Commercial use subject to the author's permission | Removed, along with the page that was its only user (`9b06f0d`) |
| `CppToolTip` | Davide Calabro | Donation requested for commercial use | Unchanged |
| `CGFileType` | Blake Miller | See header | Unchanged |
| `TreeCtrlEx` | Bendik Engebretsen | See header | Unchanged |
| `WinException` | Armen Hakobyan | Free, with a request to report fixes to the author | Unchanged |
| `ModulVer` | Paul DiLascia | See header | Unchanged |
| `DirTreeCtrl` | Unnamed; modified by Aleksey Kochetov | See header | Unchanged |
| `FileWatch` | Based on code by Herbert Griebel | See header | Unchanged |
| `MemDC.h` | Keith Rule | Free if the copyright is kept | Unchanged |
| `XPTheme` | Pål Kristian Tønder | See header | Unchanged |
| `base64` | Dominik Reichl | GPL version 2 or later | Unchanged |
| `ShellContextMenu` | Unnamed | See header | Unchanged |
| `CrimsonEditor`, `FileGlob`, `glob.c` | `glob.c`: Ozan S. Yigit, public domain | — | Present but not compiled, as in the original |

Additions in this version: md4c (MIT, in the executable), Mermaid (MIT, in the executable), the WebView2 SDK (BSD, headers and the loader shipped beside the executable), Fluent UI System Icons (MIT, in the executable), doctest (MIT, tests only), jscpd (MIT, development tool). See [NOTICE.md](../NOTICE.md).

## Added tooling

With no effect on the executable:

- a CMake project (`CMakeLists.txt`, `CMakePresets.json`) that compiles and tests the MFC-independent files under Windows and Linux; the application is still compiled by `SQLTools.vcxproj`;
- 54 test files (doctest) and a `TO_CHAR` reference corpus (`tests/oracle`);
- under GCC and Clang, the editor compiled outside the strict rules (`sqltools_editor`: `EditContext`, storage, undo, settings, language manager and PL/SQL support) on a `compat/winapi` layer that stands in for MFC and Win32 (threads, code pages, paths), and the editor tests (`sqltools_editor_tests`) with a test view; the strict editor files (`quality/strict-editor-files.txt`), built and checked under GCC and Clang;
- `verify.ps1`, which runs in sequence formatting, a search for empty `catch` blocks without a comment (`tools/Test-EmptyCatch.ps1`), warning-free compilation, tests, coverage, duplication, `clang-tidy`, `cppcheck` and SonarQube;
- the configuration files of these tools (`.clang-format`, `.clang-tidy`, `.editorconfig`, `sonar-project.properties`, `quality/strict-files.txt`);
- `tools/Test-PackageTraces.ps1`, called by `__Package/do*.bat` before the archive is written: it stops the release when a file to publish holds the parent folder of the repository, the profile folder of the user or a term of an optional private file kept outside the repository.

With an effect on the executable: Release builds compile with `/experimental:deterministic /pathmap:<repository>=.` and link with `/PDBALTPATH:%_PDB%` (`SQLTools/ReleasePaths.props`), so that the published executables no longer hold the folders of the build machine. The error log and the bug report name the source file from the repository root (`.\SQLTools\...`) instead of its absolute path.

## Before a release

Points still to settle before distributing an executable:

- **Oracle Instant Client**: the portable archive does not contain it (`__Package/do*.bat`); its licence would need to be checked before shipping it with the executable.
- **Inventory**: regenerate [changes-inventory.md](changes-inventory.md) and [changes-inventory.fr.md](changes-inventory.fr.md) on the published commit (`tools/Export-ChangeInventory.ps1`).
