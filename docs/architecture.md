# SQLane architecture

This page explains how SQLane is put together: its modules, how work is split between threads, how query results are held in memory, how stored passwords are protected, and how the code is checked. It describes the code as it is; the reasons behind the changes made since SQLTools 2.5 are in [changes-from-original.md](changes-from-original.md).

## Two builds of one code base

SQLane is a C++17 MFC application. The same sources are built in two ways:

- **The application.** `SQLTools/SQLTools.vcxproj`, built by MSBuild with Visual Studio 2026 (toolset v145), produces `SQLane.exe`, the help file `SQLane.chm`. The solution also builds `SQLaneHub/SQLaneHub.vcxproj`, which produces `SQLaneHub.exe`, the window that starts one SQLane per connection in its tabs; it shares the connection model of `SQLTools/ConnectData/` with the tested core.
- **The tested core.** `CMakeLists.txt` builds the files that do not depend on MFC, listed in `quality/strict-files.txt`, under strict warnings (`/W4 /permissive-` with MSVC, `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow` with GCC and Clang), and runs the doctest tests of `tests/` on them. On Linux, it also builds the editor's sources (`quality/strict-editor-files.txt` and the legacy files they need), with the Win32 calls they make answered by `compat/winapi`.

A file joins the strict list when it has been cleaned and covered by tests; from then on, any warning in it fails the build.

```mermaid
flowchart LR
    src[SQLTools sources] --> msbuild[MSBuild - SQLTools.vcxproj]
    src --> cmake[CMake - strict files]
    msbuild --> exe[SQLane.exe + SQLane.chm]
    hub[SQLaneHub sources] --> msbuild2[MSBuild - SQLaneHub.vcxproj]
    msbuild2 --> hexe[SQLaneHub.exe]
    src --> msbuild2
    cmake --> tests[doctest tests - Windows and Linux]
```

## Modules

The folders under `SQLTools/` keep the layout of SQLTools 2.5.

| Folder | Role |
|---|---|
| `App` | Application object, main frame, start-up and first-run setup |
| `SQLWorksheet` | The SQL worksheet: script execution, result grids, explain plan, autocompletion |
| `OpenEditor` | The text editor: storage, undo, selection, search, syntax highlighting, settings |
| `OpenGrid` | The grid control and the value tables behind result grids |
| `OCI8` | Thin C++ wrapper over the Oracle Call Interface (connection, statements, cursors, data types) |
| `SqlValues` | Storage and formatting of fetched values (`SqlArena`, `ValueDict`, `SqlNumber`, `SqlFormat`) |
| `MetaDictionary` | Loaders for the Oracle data dictionary, used for DDL generation |
| `DatabaseBrowser`, `ExtractSchema`, `TableTransformer`, `Grep` | Object browser, schema DDL export, table transformation, search in database source |
| `ConnectData` | Connection profiles and their protected secrets |
| `Threading` | The background task queue and its thread |
| `Platform` | Operating-system services: configuration folders, files, exceptions, clipboard |
| `Settings`, `Dialogs`, `Controls`, `PropTreeCtrl` | Settings model, dialogs, shared controls |
| `ThirdParty` | Libraries by other authors (Boost, TinyXML, PropTree and others), see [NOTICE.md](../NOTICE.md) |

## Threads

SQLane has one user-interface thread and one background thread for database work.

- The background thread (`Threading/Thread.cpp`) owns its own `OciConnect` and waits on a request queue (`BkgdRequestQueue`). Each request is a `Threading::Task`: the thread calls `DoInBackground(connection)`, records any error on the task, and moves the task to a result queue (`BkgdResultQueue`).
- A message-only window (`Threading/MessageOnlyWindow.cpp`) tells the user-interface thread that results are waiting. The application then calls `ReturnInForeground()` on each finished task, or `ReturnErrorInForeground()` and an error dialog when the task failed. A task's results are therefore always applied to windows on the user-interface thread.
- Between requests, the background thread keeps the connection alive and reports a lost connection.
- Because there is a single database thread, database requests run one at a time, in the order they were queued. Tasks carry an owner and a group id, so a window can check whether it still has requests queued, and remove a group of requests it no longer needs.

```mermaid
sequenceDiagram
    participant UI as UI thread
    participant RQ as Request queue
    participant BG as Background thread
    participant DB as Oracle
    participant SQ as Result queue
    UI->>RQ: Push(task)
    RQ->>BG: Pop
    BG->>DB: DoInBackground(connection)
    DB-->>BG: rows or error
    BG->>SQ: Push(task)
    BG-->>UI: notify through the message-only window
    UI->>SQ: Pop
    UI->>UI: ReturnInForeground()
```

## Memory

Result grids can hold many rows, so their values are not stored one `std::string` per cell.

- **One arena per grid.** `SqlValues::SqlArena` reserves one contiguous region of address space and commits it block by block as rows arrive. Each cell is a 32-bit offset into that region. Clearing the grid frees the whole region at once.
- **Repeated values stored once.** `SqlValues::ValueDict` is a per-column intern table: when a fetched value equals one already stored in the same column, the cell points at the existing payload and the new bytes are handed back to the arena. Each column is sampled as its first rows arrive, and a column whose values are mostly distinct stops being probed.
- **One writer per arena.** Rows are fetched by background tasks in portions, into a scratch arena of their own. The user-interface thread copies each payload into the grid's arena (`ValueTable::AdoptCell`), so the grid's arena only ever has one writer.
- **Display text on demand.** The text shown in a cell can be rendered while fetching or only when the cell is drawn; either way it is stored next to the value in the same arena.

## Performance

- Long operations (queries, fetches, object lookups) run on the background thread, so the window keeps responding while they run.
- Rows are fetched in chunks of up to 1,000, so the first rows of a large result are shown without waiting for the last ones.
- The arena and the intern table above keep memory use, and the number of allocations, proportional to the distinct data rather than to the number of cells.

## Security

### Stored passwords

`connections.xml` holds the passwords of connection profiles. The decision and the alternatives that were rejected are recorded in [ADR 0001](adr/0001-protection-des-secrets-de-connexion.md) (in French).

- **Without a master password**, each secret is protected by Windows DPAPI (`CryptProtectData`) under the current Windows account. Nothing has to be typed, and a copy of the file on another computer or under another account does not reveal the passwords.
- **With a master password**, the key is derived with PBKDF2-HMAC-SHA256 at 600,000 iterations from a random salt kept in the file, and each value is encrypted with AES-256-GCM and a random nonce. A wrong password or a modified byte is rejected. The file can be moved to another computer and opened with the password.
- Each value carries the prefix of its protection (`sqlt2-dpapi:` or `sqlt2-key:`). Files written by SQLTools 2.5 are converted on first use, and a copy of the old file is kept as `connections.xml.v1`.
- The choice of protection and the file format are handled by `SecretKeyring`, which is tested on every platform; the Windows ciphers (`DpapiCipher`, `MasterKeyCipher`) are tested on Windows.

### Other measures

- "Execute in SQL*Plus" no longer puts the password on the SQL*Plus command line, where other processes could read it.
- SQLane opens no network connection of its own other than the Oracle connections the user makes. The only other address in the program is a web link in the About box.

## Quality checks

`verify.ps1` runs the same checks on Windows and on Linux:

1. Tools: finds CMake, the compilers, clang-format, clang-tidy, cppcheck, Node and the SonarQube scanner.
2. Formatting (clang-format) of the strict files, and a search for empty `catch` blocks in the whole code base.
3. CMake configuration with warnings as errors.
4. Build of the core and, on Windows, of the application (MSBuild, Release x64).
5. Tests (CTest), then line and branch coverage of the strict files (gcovr) and code duplication (jscpd). Coverage is measured on Linux (GCC) and, on Windows, by a second build of the core with the clang-cl of Visual Studio, which also measures the files compiled only on Windows (DPAPI and BCrypt ciphers, memory arena). gcovr is installed with `python -m pip install gcovr`.
6. Static analysis with clang-tidy and cppcheck.
7. SonarQube analysis and its Quality Gate.

The pipeline fails when coverage of the strict files falls below 85 % of lines or 70 % of branches, or when duplication exceeds 2 %. SonarQube Community Build does not analyse C++, so these thresholds are enforced by `verify.ps1` itself.
