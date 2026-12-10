# Roadmap: planned changes to SQLTools

*Version française : [roadmap.fr.md](roadmap.fr.md).*

Written on 2026-11-25 from discussions with the user. It describes the changes considered beyond the quality harness and the fixes, their value, their cost and the recommended order.

Complexity is rated from 1 (a few days) to 5 (several months).

## Guiding principle

SQLTools stands out for one thing: it is a light, native and fast Oracle tool. The changes kept strengthen that use rather than dilute it. Any new logic is written outside MFC, in strict files tested on Windows and Linux, so that it stays reusable if the interface ever changes.

## Recommended order

| Order | Change | Complexity | Value | Status |
|:---:|---|:---:|:---:|---|
| 1 | Markdown export of data and execution plan | 1 | Medium | Done (2026-12-06) |
| 2 | Common mechanism for administration checks, and Markdown audit report | 2 | High | Done in quick mode (2026-12-07) |
| 3 | First set of administration tools | 2 to 3 per tool | High | Done (space usage, reclaimable space, unindexed foreign keys and invalid objects on 2026-12-07; sessions, blocking, thresholds, tablespaces and users on 2026-12-08) |
| 12 | Markdown preview in SQLane (WebView2) | 3 | High | Done (2026-12-08) |
| 4 | Database diagram in Mermaid or DOT, then in SVG | 2, then 3 to 4 | Medium | Done in Mermaid (2026-12-08) |
| 5 | Multi-provider AI assistant, Claude first | 2 to 3 | High | Kept |
| 6 | Further administration tools | 1 to 2 per tool | Varies | Kept |
| 7 | Windows 11 look: rounded corners and hover highlights | 1 to 2 | Medium | Steps 1 and 2 done (2026-12-08) |
| 8 | Colour icons, and replacement of the last SQLTools 2.5 icons | 2 | Medium | Done (2026-12-07) |
| 9 | Schema comparison between two databases | 3 | High | Kept |
| 10 | Favourites: files and connections | 2 | Medium | Kept |
| 11 | Host window: list of connections, one SQLane per connection in tabs, Oracle client per connection | 3 | High | Kept |
| 13 | Session switcher: the Hub starts SQLane without hosting it, lists the open sessions and brings one forward from a global shortcut | 2 to 3 | High | Done (2026-12-10) |
| — | Local AI model | — | — | Set aside for now (decision of 2026-11-25) |
| — | Other databases (PostgreSQL, SQLite) | 5 | Medium | Deferred |
| — | Multi-connection SQLane (several connections in one SQLane) | 5 | High | Deferred |
| — | Qt interface, Windows and Linux | 5+ | Medium to high | Deferred |

## 1. Markdown export

- **Data**: one more formatter next to the existing grid exports, written in the strict core, from `ValueTable` and `SqlFormat`.
- **Execution plan**: its tree rendered with indentation or a depth column.
- Use: documentation, tickets, reviews. A good first batch, testable without a database.
- **Done on 2026-12-06**, as chosen by the user: "Markdown table" format (no. 11) for the clipboard, the editor and `.md` files, "Copy As > Markdown" in the grid and "Copy as Markdown" in the plan menu, with no shortcut; `|` is written `\|`, `\` is written `\\`, a line break is written `<br>`, NULL as an empty cell; plan with `id` and `parent_id` columns and the operation indented by two `&nbsp;` per level. Strict formatters `Text/MarkdownTableWriter` and `SQLWorksheet/ExplainPlanMarkdown`.

## 2. Administration checks and audit report

Each administration tool is first a **check** that produces structured **findings**:

| Field | Content |
|---|---|
| Severity | critical, warning, information |
| Title and detail | the finding, with figures |
| Object | tablespace, user, index… |
| Proposed script | optional, never run without confirmation |

The same findings feed the tool's interactive screen and the **audit report**. Both follow the same cycle: report, proposed script, confirmation, logged execution. The mechanism is written once, as pure functions tested without a database or MFC.

### Markdown audit report

Overall health of the database, assembled from the available checks:

```markdown
# Health check — <database> (<version>, <CDB/PDB>)
Generated on <date> by SQLTools, account <account>, mode <quick|full>

## Summary             (number of findings by severity, the most serious ones)
## Space and storage
## Users and security
## Sessions and activity (snapshot)
## Objects and maintenance
## Instance health
## Checks not performed   (privileges, licence, time limit)
## Appendix: proposed scripts (not run)
```

Rules:

1. **Read-only**: the report runs nothing; scripts stay in the appendix.
2. **Checks not performed are listed**, so that a report without alerts is not mistaken for a healthy database.
3. **Two modes**: quick (statistics and dictionary) or full (exact measurements with `DBMS_SPACE`, slower). The mode used is written at the top.
4. **No sensitive data**: no password and no password hash. An anonymisation option masks user, schema and host names.
5. **Adjustable thresholds**, restated in the report.
6. **Raw measurements saved as JSON** next to the report: two reports can be compared, and the history feeds fill-rate projections, without AWR.

- **Done on 2026-12-07 in quick mode**, as chosen by the user: four checks (tablespace usage, account status, invalid objects, unusable indexes), report in English opened in an editor tab and saved with its JSON measures in `Reports\<database>` under the settings folder, command "Tools > Administration > Database Health Report". Thresholds (tablespace 85 % and 95 %, password expiry 14 days by default) are restated in the report and set in "Tools > Settings > Administration" since 2026-12-08. Not done yet: full mode, the anonymisation option in the interface (the masking itself is written and tested), and checks for the "Sessions" and "Instance" sections. Strict code in `HealthCheck/`.

## 3. First set of administration tools

| Tool | Complexity | Content |
|---|:---:|---|
| Space usage | 2 | By tablespace, schema and largest segments; temporary and undo shown separately |
| Reclaimable space | 3 | Data files that can shrink down to the last used block (`RESIZE`), oversized segments (`SHRINK SPACE`, `MOVE ONLINE`, `REBUILD`), recycle bin (`PURGE`) |
| Tablespaces | 2 to 3 | Creation, adding or resizing a data file, autoextend; temporary, undo, bigfile, OMF, CDB/PDB |
| Users | 2 | Creation, locking, password, default tablespace, quotas, profile, roles and privileges |
| Sessions | 2 | Filterable list, current SQL, killing a session after confirmation |
| Locks and blocking | 2 | "Who blocks whom" tree, locked object, duration |
| Invalid objects | 1 | Recompilation in dependency order (`UTL_RECOMP`) |
| Unindexed foreign keys | 1 | Proposed `CREATE INDEX` script |

Points specific to reclaimable space:

- `ENABLE ROW MOVEMENT` and `SHRINK SPACE` change ROWIDs. Grid editing in SQLTools relies on them: a grid open on the table concerned must stop writing.
- A `MOVE` without `ONLINE` makes indexes unusable.
- `SHRINK` has restrictions depending on the segment type; the tool checks them before proposing it.
- The estimate states its source: statistics (quick, approximate) or `DBMS_SPACE` (exact, costly).

- **Choices of the user (2026-12-07)**: the space tools come first, space usage then reclaimable space, the latter with the full mode (`DBMS_SPACE`). A tool never acts on the database itself: it writes a commented SQL script into a new editor tab, which the user reads and runs.
- **Space usage done on 2026-12-07**: "Tools > Administration > Space Usage Report" writes a Markdown report in English to `Reports\<database>\space-<date>-<time>.md` and opens it: tablespaces (permanent, undo and temporary, with allocated, used and free space, maximum size with autoextend and share of it used), schemas largest first with the Oracle-maintained ones on one line, and the 20 largest segments, a LOB segment named after its table and column. Strict code in `SpaceTools/`.
- **Menu, decided by the user on 2026-12-08**: the administration tools are grouped in the "Tools > Administration" submenu, so that the Tools menu stays short as tools are added. Done the same day, at the request of the user: when a report or script of the same kind already exists for the database, SQLane asks, once the new one is ready, whether to refresh the last one (rewritten in place under its name, its tab and the preview reopened), to write a new one beside it, or to keep neither. A tab of the refreshed file that holds unsaved edits is only closed after the user agrees to lose them.
- **Sessions and blocking done on 2026-12-08**: "Tools > Administration > Sessions Script" writes `Reports\<database>\sessions-<date>-<time>.sql`: the user sessions of the instance but your own, active ones first, each with its client, its wait (idle waits left out), its blocker, its SQL and the statement that kills it. "Tools > Administration > Blocking Sessions Script" writes `blocking-<date>-<time>.sql`: each blocker with its last SQL, the sessions waiting for it indented under it with their wait time and the object they wait for, then sessions waiting for each other. Departure from the table above, chosen by the user on 2026-12-08: no filterable window and no kill run by the tool, every `ALTER SYSTEM KILL SESSION` is written as a comment, to uncomment. Only the instance of the connection is read (`V$SESSION`). Strict code in `SessionTools/`.
- **Invalid objects done on 2026-12-07**: "Tools > Administration > Invalid Objects Script" writes `Reports\<database>\recompile-<date>-<time>.sql` and opens it: per user schema with invalid objects, a comment listing them (ten at most, then a count of the rest) and a `DBMS_UTILITY.COMPILE_SCHEMA(schema => ..., compile_all => FALSE)` block, then the query of the objects still invalid. Departure from the table above: `UTL_RECOMP` may only be run by SYS, while `COMPILE_SCHEMA` also compiles in dependency order and is open to the owner of the schema and to a DBA. Strict code in `SchemaTools/`.
- **Unindexed foreign keys done on 2026-12-07**: "Tools > Administration > Unindexed Foreign Keys Script" writes `Reports\<database>\fk-indexes-<date>-<time>.sql` and opens it: one `CREATE INDEX` per enabled foreign key of the user schemas whose columns lead no index (in any order), largest child table first, the index named after the constraint with `_IX`. Strict code in `SchemaTools/`.
- **Reclaimable space done on 2026-12-07**: "Tools > Administration > Reclaimable Space Script..." asks for the mode (full measures tables and indexes with `DBMS_SPACE` from 12c; quick estimates tables from their optimizer statistics), then writes `Reports\<database>\reclaim-<date>-<time>.sql` and opens it. The script runs nothing by itself: it purges the recycle bin by tablespace and owner, shrinks the segments with at least 20 % reclaimable among those of 10 MB or more (`SHRINK SPACE CASCADE`, with row movement enabled only for the shrink; `MOVE ONLINE` from 19c, or `MOVE` with a rebuild of the indexes, when the dictionary shows a restriction; a table with a LONG column only gets an explanation), then resizes the data files with at least 10 MB above their last used block. Each comment stands on the line before its statement, as SQL*Plus requires. Since 2026-12-08 these limits are set in "Tools > Settings > Administration", with the thresholds of the health report; the page refuses a critical level that is not above the warning level, and values out of range in a settings file edited by hand give way to the defaults. The grid guard came the same day: once a worksheet runs `ALTER TABLE ... SHRINK SPACE`, `ALTER TABLE ... MOVE` or `FLASHBACK TABLE` successfully, every grid on that table stops saving edits until its query runs again, and the output of the worksheet names it.
- **Tablespaces done on 2026-12-08**: "Tools > Administration > Tablespaces Script" writes `Reports\<database>\tablespaces-<date>-<time>.sql` and opens it. Departure from the table above, chosen by the user on 2026-12-08: no dialog, the script is filled from the dictionary and every statement in it is a comment. For each tablespace of the container, its files with their size and autoextend; for a smallfile tablespace, the next data or temp file beside the others (`ADD DATAFILE` or `ADD TEMPFILE`), then `RESIZE` and `AUTOEXTEND` per file at their current values; for a bigfile tablespace, `RESIZE` and `AUTOEXTEND` on the tablespace. It ends with a `CREATE` of each kind (smallfile, bigfile, temporary, undo). With Oracle-managed files (`DB_CREATE_FILE_DEST`), the new files get no name. Strict code in `SpaceTools/`.
- **Users done on 2026-12-08**: "Tools > Administration > Users Script" writes `Reports\<database>\users-<date>-<time>.sql` and opens it. Departure from the table above, chosen by the user on 2026-12-08: no dialog, the script is filled from the dictionary, every statement in it is a comment and `<password>` stands where a password goes, so no password is ever typed into SQLane by the tool. For each account of the container that Oracle does not maintain: its status, authentication, profile, tablespaces, quotas, roles and system privileges, then the password change and `PASSWORD EXPIRE` (password accounts only), `ACCOUNT LOCK` or `ACCOUNT UNLOCK` by its status, the default and temporary tablespaces, each quota at its value (or 100 MB on the default tablespace where it has none), the profile, and the `REVOKE` of each role and privilege. It ends with a `CREATE USER` on the database default tablespaces and its first grants. The SQL history now keeps `<password>` in place of the password of any `IDENTIFIED BY` clause, whatever ran it. Strict code in `UserTools/` and `Text/PasswordClauseMasker`.

The password typed in the users tool never appears in the history or in the logs.

## 12. Markdown preview

Requested on 2026-12-08: the reports (health, space) and the Markdown exports open as text, and reading them rendered needed an outside tool. Placed before item 4 by the user on 2026-12-08: the diagram and the AI assistant will reuse its window.

- **Engine, chosen by the user on 2026-12-08: WebView2** (Edge, Chromium), rather than the Internet Explorer engine (`CHtmlView`) that the grid value viewer (`OpenGrid/PopupViewer`) already uses. Microsoft no longer develops the latter, and it cannot run Mermaid; WebView2 will also serve the database diagram (item 4) and the answers of the AI assistant (item 5).
- **Size**: the WebView2 runtime is part of Windows (preinstalled on Windows 11 and on up-to-date Windows 10, shared by every application) and is not shipped. SQLane adds the WebView2 loader, `WebView2Loader.dll` (about 0.2 MB), shipped beside `SQLane.exe` and loaded only when a preview opens, and the Markdown converter, about 0.1 MB in the executable. The fixed-version runtime shipped with the application (over 150 MB) is set aside: it would multiply the size of the portable archive by twenty. Without the loader or the runtime, SQLane starts as before and the preview window says what is missing.
- **Conversion**: md4c 0.6.0 (C, MIT licence, compatible with the GPL), GitHub dialect: headings, tables, lists, task lists, strike-through, code blocks. HTML written in the text is shown as text. The page has a style sheet of its own, light or dark after the background of the editor's text.
- **Done on 2026-12-08**: **View > Markdown Preview** shows the active editor document rendered in a window of its own, beside the main one; running it again refreshes the page, after an edit or for another document. The health and space reports open it themselves. The text stays in its editor tab, editable and saved as before. The page runs no script (scripts disabled, and a content security policy that lets nothing load); its links open in the default browser. The window keeps its place between sessions. Strict code in `Markdown/MarkdownPage`, window in `Markdown/MarkdownPreviewFrame`.
- **Changed on 2026-12-08, at the request of the user**: the preview is a tab among the editor tabs, "Preview - <document>", one per document, instead of a single window of its own; a report run again keeps its tab. A line above the page names the document and holds two buttons: **Refresh data** runs again the report that wrote the document, during this run of SQLane, and rewrites the same file; **Redraw** renders the text of the editor again. Saving the document shown renders it again, at the same place in the page. Pane in `Markdown/MarkdownPreviewWnd` (`MarkdownPreviewChild` for the tab).

## 4. Database diagram

1. **Mermaid (`erDiagram`) or Graphviz (DOT)**: tables, columns and foreign keys come from `MetaDictionary`, and the layout is left to the rendering tool. Mermaid fits directly into a Markdown export.
2. **SVG produced by SQLTools**, only if step 1 is not enough: it then needs its own layout algorithm.

- **Decisions of the user on 2026-12-08**: two commands, one for a table and its neighbours, one for the whole schema with a limit; every column of each table; Mermaid shipped with SQLane, so that the preview draws the diagram without any network access.
- **Done on 2026-12-08 (step 1, Mermaid)**: **Diagram** in the context menu of the tables of the Schema Browser draws the selected tables and the tables of the schema linked to them by a foreign key, either way; **Tools > Schema Diagram** draws the schema chosen in the Object List, cut to its 60 most linked tables, the others listed below the diagram. Each table shows its columns with their types, the marks PK, FK and UK, and NOT NULL. A link reads its cardinality from the key: "exactly one" parent when the columns of the key are mandatory, "zero or one" child when a primary or unique key of the child holds the same columns, a solid line when the key is part of the primary key of the child. A table of another schema appears by name only. The diagram is written as a Markdown report under `Reports\<database>` and opened with its preview, which runs Mermaid 12.4.1 (MIT licence, 5.7 MB, embedded in the executable) on the diagram blocks of the page only; the text of the page still runs no script. Strict code in `Diagram/SchemaDiagram` and `Diagram/DiagramReportWriter`.

## 5. AI assistant

Decision of 2026-11-25: no local model for now; Claude first, with the option of adding other providers (Gemini, ChatGPT).

- **One `AiProvider` interface**, one implementation per provider: Claude (Messages API), then OpenAI and Gemini. They differ in authentication, message format, streaming and tool description. An "OpenAI-compatible" implementation would also cover other services, and a local server if the decision changes.
- **Uses**: explain a query or an ORA- error, read an execution plan, write SQL from the actual schema, summarise and prioritise an audit report.
- **Context**: the actual schema, read from `MetaDictionary`, is attached to requests; this is what makes the generated SQL correct.
- **API keys** encrypted with DPAPI, never in plain text in `sqltools.xml`.
- **Consent**: option off by default; confirmation before sending a schema, and again before sending row data. An audit report can be anonymised before it is sent.
- Corporate **proxy** supported.

## 6. Further administration tools

| Area | Tools | Complexity |
|---|---|:---:|
| Space | Tablespace fill-rate projection (from the report's JSON measurements) | 2 |
| Security | Expiring passwords and locked accounts; privilege audit (`DBA`, `ANY` privileges, grants to `PUBLIC`); copying a user (`DBMS_METADATA`); comparing two users | 1 to 2 |
| Activity | Long-running operations (`V$SESSION_LONGOPS`); most expensive statements in the cache (`V$SQL`) | 1 to 2 |
| Maintenance | Stale statistics (`DBMS_STATS`); unusable indexes and partitions; sequences close to their maximum; disabled constraints and triggers; tables without a primary key | 1 to 2 |
| Instance | Modified parameters; alert log (`V$DIAG_ALERT_EXT`); redo log switches and recovery area; RMAN backup status; failed scheduler jobs | 1 to 2 |

## Constraints common to administration

1. **Oracle licences**: base views only (`V$`, `DBA_`). Excluded: AWR, ASH, `DBA_HIST_*` and `V$ACTIVE_SESSION_HISTORY` (Diagnostics Pack); SQL Tuning Advisor and `V$SQL_MONITOR` (Tuning Pack).
2. **Privileges**: most tools need `SELECT_CATALOG_ROLE` or `DBA`. SQLTools detects the available privileges and greys out what is out of reach.
3. **Test database**: an administration account is needed on the test database to check these tools against Oracle; `sqlt_test` does not have these privileges. Creating it is the user's decision.

## 7. Windows 11 look

Requested on 2026-12-06: a more rounded look, close to the Windows 11 File Explorer, with no change in behaviour. It extends interface batches 1 to 3 (flat theme in `FlatVisualStyle`, Fluent icons, Segoe UI, system DPI).

- **Rounded corners** on the windows that MFC draws itself and that Windows 11 leaves square: drop-down and context menus, tooltips, floating panes and toolbars, the autocompletion list. One `DwmSetWindowAttribute(DWMWA_WINDOW_CORNER_PREFERENCE)` call when they are created; no effect on Windows 10. Complexity 1.
- **Rounded hover highlights and tabs** in `FlatVisualStyle`: rounded highlight (radius of about 4 px) on toolbar buttons, tabs with rounded top corners and an accent bar on the active tab, a palette close to Windows 11 (very light grey frame, white content), Segoe UI Variable if the font is installed. High contrast is still left to the system. Complexity 1 to 2.
- **Steps 1 and 2 done on 2026-12-08**, checked on before and after captures. Windows 11 already rounds the menus, the tooltips and the autocompletion list of SQLane, and already gives the menus a rounded highlight: only the floating panes and toolbars were left square, and they now get the rounded corners, border and shadow of the system. The toolbar highlights, the checked buttons, the tabs (rounded on their outer side, the accent bar on the side next to their content) and the tab close buttons are drawn with GDI+ antialiasing. Segoe UI Variable was tried and left out: the text looked the same and the tab strips grew 3 pixels taller. Strict code in `App/RoundedOutline`. The toolbars, panes, tab strips, status bar, connection box and the toolbar of the result pane also get a white ground, as the native menu bar already had, and so does the title bar of the main window on Windows 11; *White menus, toolbars and panes* (Tools > Settings > Editor > General, on by default, taken into account at the next start) brings back the grey of the system. On Windows 11 the 1-pixel border of the main window is drawn in a light blue, RGB(153, 201, 239), which *Colour the window border* turns off and *Window border colour* changes (same page, at the next start); Windows draws that border opaque, so the pastel colour stands in for the transparency asked for.
- **Then, depending on the result**: menus drawn by SQLane instead of the inherited Windows 7 rendering (spacing and rounded highlight). Complexity 2.
- **Rejected**: Mica background in the title bar (the MFC docking frame would have to be made transparent and fully repainted) and, as already decided, a full dark mode and the ribbon. The grid and the editor keep their own drawing.
- Trial: before and after screenshots on the second screen, approved by the user before the commit.

## 8. Colour icons

Requested on 2026-12-06: the current Fluent icons are almost all grey, and 26 resources are still those of SQLTools 2.5 (pane icons such as Open Files, image lists). Everything goes through the `tools/toolbar_icons.py` generator. The style is chosen in Tools > Settings > Editor > General > Icon style (Colour, Colour (strong), Monochrome), applied at the next start.

- **One colour per family of functions** in the toolbars, in the style of Visual Studio 2022: neutral outline (Fluent Regular font) and a coloured part (Fluent Filled font drawn underneath). Indicative palette: files and saving in blue, folders in amber, execution in green, stop and errors in red, database, connection and commit in teal, execution plan and statistics in purple, search neutral with the magnifier in blue, clipboard and editing neutral. Complexity 1.
- **Last SQLTools 2.5 icons**: extend the generator to the pane `.ico` files (`OpenFiles`, `ObjectList`, `ObjectViewer`, `FindInFiles`, `CodeOutline`, `Snippets`, `properties`, `filter`, `refresh`, `settings`…) and to the position-indexed image lists (`db_obj_list`, `sql_gen_list`, `pane_list`, `find_files_list`, `connect`, the connection dialog toolbars). Oracle object types colour-coded in the object browser and autocompletion: table in blue, view in teal, procedure, function and package in purple, trigger in amber, sequence in grey, index in brown. Complexity 1 to 2.
- **Rejected**: Microsoft's Fluent Color set (too little coverage, and an SVG renderer would be needed).
- High contrast: keep shapes readable without colour. Trial: before and after screenshots on the second screen, approved by the user before the commit.

## 9. Schema comparison

Requested on 2026-12-07: compare the objects of a schema between two databases (for example test and production) and report the differences.

- **Reading**: both sides go through `MetaDictionary` and its loaders, already strict; the DDL of each object comes from the same generator as the schema extraction, with the same settings on both sides so that only real differences show.
- **Comparison** in the strict core, tested without a database: objects present on one side only, then, for tables, columns, constraints, indexes and grants compared item by item; for PL/SQL code, views and triggers, text comparison with options (case, white space, comments).
- **Output**: list of differences by object type, side-by-side view of the DDL of both databases, Markdown report like the administration checks.
- **Then**: a proposed upgrade script (`ALTER`, `CREATE`, `DROP` commented out), never run by SQLane.
- Two connections open at the same time: to check against the current session architecture before estimating.

## 10. Favourites

Requested on 2026-12-07: mark files and connections as favourites to reopen them in one click.

- **Existing**: `FavoritesList` only holds workspace quick saves, the file explorer has its favourite folders, and the recent-files and recent-connections lists drift with use.
- **Files**: add and remove from the document tab and from the explorer; a "Favourites" menu with the pinned files, grouped by folder or by label.
- **Connections**: pinned profiles at the top of the connection list and in a menu; a file favourite can name a connection to open with it.
- **Storage**: in the current favourites file (same configuration folder), with no password; the profile is referred to by name, not copied.

## 11. Connection host window

Requested on 2026-12-07: a separate exe, named **SQLane Hub** (decided on 2026-12-09), with the tree of connections on the left. Double-clicking a connection starts a SQLane on it, added as a tab; several connections (production, test…) thus stay open side by side and readable, without changing the core of SQLane. Replaces the Oracle client choice in SQLane first recorded under this number.

- **Why several processes**: SQLane, like SQLTools, has one connection per process (connection and state held by the application object, `OCI.DLL` loaded once and never unloaded). One SQLane per connection keeps the core as it is, isolates the connections (a hang or a crash only takes its own tab) and allows a different Oracle client per connection. Making it a component loaded in the host would instead require taking the connection out of the application: that is the deferred "multi-connection SQLane" work.
- **Folder tree** (decided on 2026-12-09): on the left, a real expandable tree, not a flat list; the profiles of `connections.xml` are arranged in it in a free tree of any depth (for example `Production/Billing/Customer A`). The path is a `Folder` attribute of each connection, in `connections.xml` itself, not a separate file pointing at the connections: a connection has no stable identifier (user@alias, duplicates allowed), and a second file would drift apart at the first rename. A `<Folders>` section keeps empty folders and their settings: a colour shown on the tab (red for production, for example), inherited by subfolders, and a default Oracle client for new connections. The host creates, renames and deletes folders and moves connections and folders by drag and drop; the Connect dialog of SQLane shows the same tree on the left of its list (done on 2026-12-09): choosing a folder lists its connections and those of its subfolders, with each folder marked with its colour, and a connection saved for the first time goes to the folder chosen. `Tag` stays a free label for the filter. SQLane must keep these elements when it rewrites the file.
- **Named Oracle clients** (decided on 2026-12-09): an `<OracleClients>` list defines each client once (`Name`, folder, `TNS_ADMIN`, `NLS_LANG`), like the `<program>` entries of `sqlt-launcher.xml`; each connection names it with a `Client` attribute and may override `NLS_LANG`. Changing client version is done in one place. Without a named client, SQLane starts with the Windows environment.
- **Start**: each SQLane starts with the variables of its connection (Oracle client folder in front of `PATH`, `TNS_ADMIN`, `NLS_LANG`), as `sqlt-launcher` did; the host replaced it in lot 5 (2026-12-09), with an import of its `sqlt-launcher.xml` into the named clients. Test button (lot 4b, decided on 2026-12-09): load the client in a separate process with the environment of the connection, read its version and reach the listener of each target without opening a session, so no password is needed.
- **On the SQLane side**: a `/profile=<name>` option that opens a saved profile. `/connect=` already exists but carries the password in clear on the command line, visible to other processes; the host never passes a password. Possibly, the environment in the title bar.
- **Driven tabs** (decided on 2026-12-09 after a prototype): each SQLane window stays top-level, owned by the host, frameless and fitted to its tab area; the current tab is shown, the others hidden. The prototype compared this variant with windows embedded in the host (cross-process `SetParent`) with two connected SQLane: embedded, SQLane loses its menu bar (a child window has none) and a modal dialog of one SQLane blocks the whole host, and so the other tabs; driven, menus, shortcuts and dialogs work and the host stays usable, even with a frozen SQLane (asynchronous positioning). Still to polish: the host title bar looks inactive while working in SQLane, and the SQLane window shows for a moment before being fitted.
- **Editing in the host** (decided on 2026-12-09 from a mockup): tree context menu (new folder, in-place rename, delete a folder, properties), drag and drop of connections and folders, properties of a folder (name, colour, default client) and of a connection (client, `NLS_LANG`), list of the Oracle clients. Deleting a folder moves its content one level up: the host never deletes a connection, which SQLane's Connect dialog does. **Sharing the file**: the host writes only the `Folder`, `Client` and `NlsLang` attributes of the connections and the `<Folders>` and `<OracleClients>` sections, reads the file again just before each change and writes it at once; SQLane, when it writes a connection back, keeps these three attributes as the file has them, so that a change made in the host while a Connect dialog is open is not lost. Delivered in two steps: editing (lot 4a), then the test button (lot 4b).
- **Replaced by item 13** (2026-12-10): the driven tabs give way to a session switcher; the Hub keeps the tree, the folders and the clients, and starts SQLane as an ordinary window.
- **SQLane alone unchanged**: without the host, SQLane works as today; `/profile=` is optional and the new elements of `connections.xml` are ignored where they are not used.

## 13. Session switcher

Requested on 2026-12-10: the aim of SQLane Hub is to find one's SQLane sessions again quickly; hosting them in tabs (item 11, driven tabs) is replaced by a switcher. Each SQLane goes back to being an ordinary window, and the Hub keeps what it does best: the tree of connections, the folders and their colours, the named Oracle clients, the search, and starting SQLane with the right client.

- **Why stop hosting**: the Hub takes the window of another process and owns it. Windows handles that badly (foreground, modal dialogs, focus, minimizing); Load DDL that sometimes did nothing in a hosted SQLane, without a message and not reproduced (2026-12-10), may come from it. An ordinary window removes this family of faults. What is lost: all the sessions in one window.
- **Open sessions list**: in the Hub, under the tree or in a pane on the right, one row per SQLane started by the Hub: connection, colour of its folder, and possibly the active script. Double-clicking a row brings that SQLane to the foreground, restored if minimized. Double-clicking a connection already open brings it forward instead of starting another, or offers both.
- **Global shortcut**: the Hub runs in the background, in the notification area, and registers a shortcut (Ctrl+Alt+S, to be confirmed) that opens, in the middle of the screen, a small window like Alt+Tab listing only the SQLane: arrows or a few letters typed to filter (`prod`, `scott`), Enter to switch, Escape to close. In the Hub rather than in a separate exe: the Hub knows the SQLane it started, with their connection and folder, where a separate program would have to guess them from window titles.
- **Title of SQLane**: a short title such as `scott@prod – script.sql`, so that the taskbar and Alt+Tab are readable even without the Hub.
- **Lots**: 1. stop hosting (SQLane started as an ordinary window, tabs removed; done on 2026-12-10, the Hub reduced to the search box and the tree, closing it leaving the SQLane open); 2. open sessions list (done on 2026-12-10, under the tree, every SQLane running listed, those started without the Hub too); 3. global shortcut and switcher (done on 2026-12-10: Ctrl+Alt+S, decided by the user, the close button hiding the Hub in the notification area, one Hub at a time); 4. title of SQLane (done on 2026-12-10: the connection, then the document, the version left to Help > About). The activity log (2026-12-10) stays.

## Third-party libraries

None of the changes above requires a replacement. Three have value of their own:

| Component | Replacement | Value |
|---|---|---|
| `Cryptography` (AES and SHA-1 from 2002) | Windows CNG or DPAPI | Done with defect no. 1 (DPAPI, CNG, migration): the library is now only used to read the old format; to be removed once the migration is no longer needed |
| `ColourPickerXP` | Removal | Done (`9b06f0d`) together with the classic "Fonts and Colors" page, its only user: removes the only restrictive licence clause (commercial use subject to permission) |
| `CrimsonEditor`, `FileGlob`, `glob.c` | Removal | Not compiled, even originally; first check that no file includes them |

To keep: boost (about 330 calls to `boost::regex` in the editor, search and error loading; `std::regex` is slower and handles Unicode less well), libxlsxwriter, zlib, tinyxml, PropTree (44 files) and the interface controls. The possible secondary replacements (`XPTheme`, `MemDC`, `ModulVer`, `base64`) only bring less third-party code to maintain.

## Deferred changes

- **Other databases**: Oracle is present far beyond `OCI8` (dictionary, PL/SQL parsers, SQL*Plus commands, execution plan, types, `TO_CHAR` formats). Adding PostgreSQL requires a connection abstraction layer, plus a dictionary and a parser per dialect. DBeaver already covers that ground.
- **Qt interface, Windows and Linux**: MFC is everywhere (editor, grid, panes, dialogs), so this means rewriting the interface. Qt's licence (LGPL or GPL) is compatible, and Oracle Instant Client exists on Linux. The current work prepares for it: every file moved to strict already compiles without MFC and on Linux.
- If these two changes are carried out together, the result is a new tool built on the SQLTools core, which would deserve its own name.
