# SQLane user guide

This guide covers installing SQLane, its first launch, where it keeps its settings, starting it with a chosen Oracle client, and building it from source. Each window and command of the program is described in the built-in help: press `F1`, or open `SQLane.chm` next to `SQLane.exe`.

## Install

### Requirements

- Windows 10 or 11, 64-bit.
- A 64-bit Oracle client. SQLane does not include one. Any of these works:
  - [Oracle Instant Client](https://www.oracle.com/database/technologies/instant-client.html) (Basic or Basic Light package), unpacked in a folder;
  - a full Oracle client or database installation, 64-bit.

SQLane starts without an Oracle client and loads `OCI.DLL` when it opens its first connection. If that connection has an Oracle client, chosen in SQLane Hub (described below), or else its folder a default client, SQLane loads it, whether the Hub started it or you did; otherwise it takes the 64-bit `OCI.DLL` of the folders in `PATH`. When there is none, the connection fails with a message saying that `OCI.DLL` was not found: give the connection an Oracle client in SQLane Hub, or add the client folder to `PATH`. A SQLane keeps the client it loaded until it closes: for a connection of another client, it offers to open it in a new SQLane.

### From the release archive

SQLane is portable: there is no installer and nothing to register.

1. Download `SQLane_<version>_x64.zip` from the [Releases page](https://github.com/curvecoder/SQLane/releases), along with `SHA256SUMS.txt`.
2. Check the archive (optional):

   ```powershell
   Get-FileHash .\SQLane_1.4.0_x64.zip -Algorithm SHA256
   ```

   The hash must match the line for the archive in `SHA256SUMS.txt`.
3. Unpack the archive anywhere, for example under your user folder.
4. Run `SQLane.exe`.

The archive contains:

| File | Content |
|---|---|
| `SQLane.exe` | The program |
| `SQLane.chm` | The help, opened by `F1` |
| `sqlqkref.chm` | SQL quick reference |
| `License.txt` | GNU General Public License version 3 |
| `README.md`, `NOTICE.md` | Presentation, attribution and licences |
| `History.txt` | Release history |
| `SQLaneHub.exe` | SQLane Hub, which starts SQLane with a chosen Oracle client |

To remove SQLane, delete its folder, then the settings folder and registry key listed below if you do not want to keep them.

## First launch

### Where the settings go

On its first launch, SQLane asks where to create its configuration files:

- **User profile folder (recommended)**: `%APPDATA%\SQLane`. Each Windows user has their own settings.
- **Program folder**: a `SharedDataU` folder next to `SQLane.exe`. The settings travel with the program, for example on a USB drive. The folder must be writable, so do not choose this option for a copy under `C:\Program Files`.

The window layout is kept in the registry, under `HKEY_CURRENT_USER\Software\SQLane`.

SQLane never reads or writes the settings of SQLTools after this first launch, so both programs can be used side by side.

### Activity log

SQLane and SQLane Hub write what they do in a `Logs` folder next to `SQLane.exe`: one file a day for each program, such as `SQLane-2026-12-10.log` and `SQLaneHub-2026-12-10.log`. A line holds the time, the process and thread numbers, the level (`INFO`, `WARN`, `ERROR`) and the event: start and exit, connections, Oracle errors, failed tasks, the steps of Load DDL, and in the Hub the SQLane it starts and hosts. Passwords are never written. Each program removes its files older than seven days when it starts. Send the file of the day when you report a problem.

### Importing SQLTools settings

When SQLTools 2.5 settings are found on the computer, SQLane offers to import them: connections, history, key map and window layout. The SQLTools files are only read. Anything that could not be copied is listed, and SQLane uses its defaults for it.

### Stored passwords and the master password

SQLane can save the passwords of your connection profiles (check box **Save passwords** in **Connect Settings**, opened from **Settings...** in the context menu of the Connect dialog's connection list).

- If you leave the master password empty, saved passwords are protected by your Windows account. You never have to type anything, but the passwords cannot be read from another Windows account or on another computer.
- If you set a master password, SQLane asks for it the first time you open the Connect dialog in a session. The connection file can then be moved to another computer and opened with that password.

Connection files written by SQLTools are converted when they are first opened; a copy of the original file is kept as `connections.xml.v1`, so SQLTools can still use it. The [architecture page](architecture.md#security) explains how the passwords are encrypted.

## Start SQLane with a chosen Oracle client

`SQLaneHub.exe`, in the folder of `SQLane.exe`, starts SQLane with the Oracle client of your choice, without changing the system `PATH`. This is useful when several Oracle clients are installed, or when the client is not on `PATH` at all. Each connection opens in its own SQLane, in a window of its own, as if started alone; closing the Hub leaves them open.

1. Start `SQLaneHub.exe`. It lists the connections saved in the Connect dialog of SQLane, read from the same `connections.xml`. If the file does not exist yet, start SQLane once to create it.
2. Organise the connections in folders: **New Folder...**, **Rename** and **Delete Folder** in the **Edit** menu or the context menu of the tree, and drag a connection or a folder onto another folder to move it, or choose the folder in **Move To** of the context menu, which lists every folder, also those a search hides. Deleting a folder moves what it holds one level up; it deletes no connection. The box above the tree (`Ctrl+F`) shows only the connections whose name or folder holds what you type; `Down` or `Enter` goes to the connections found, `Escape` shows them all again. In **Properties...** (`Alt+Enter`), a folder has a colour, shown on its icon, and a default Oracle client. A subfolder with no colour or client of its own inherits those of its parent. The Connect dialog of SQLane shows the same folders on the left of its list: choose one to list only its connections; a connection saved there for the first time goes to that folder.
3. Declare the Oracle clients in **Oracle Clients...**. Each has a name and:

   | Field | Meaning |
   |---|---|
   | OCI.DLL folder | Folder of the Oracle client, put in front of `PATH` for that SQLane |
   | `ORACLE_HOME` | For a full Oracle client |
   | `TNS_ADMIN` | Folder of `tnsnames.ora` and `sqlnet.ora` |
   | `NLS_LANG` | For example `AMERICAN_AMERICA.AL32UTF8` |

   A field left empty keeps the value of the Windows environment. The variables are set for the SQLane started by the Hub only. **Test** loads `OCI.DLL` from the folder and asks the listener of each connection that uses the client whether it answers, without opening a session, so no password is needed. Nothing is written to `connections.xml` before you click **OK**.
4. In **Properties...** of a connection, choose its folder, which moves it there on **OK**, its Oracle client and, if needed, an `NLS_LANG` that takes precedence over the one of the client. **Test** checks that connection. A connection with no Oracle client runs with the Windows environment as it is. The user, the alias and the password remain in the Connect dialog of SQLane.
5. Double-click a connection, or press `Enter`, to start SQLane on it. If it is already open, the Hub asks whether to open another SQLane on it; **No** brings the open one to the foreground.
6. **Open sessions**, under the tree, lists every SQLane running, also those started without the Hub, each by the connection it is on. Double-click one, or press `Enter`, to bring it to the foreground.
7. From any program, press `Ctrl+Alt+S` to open the session switcher: type a few letters of a connection (`prod`, `scott`), move with `Up` and `Down`, press `Enter` to bring that SQLane forward, or `Escape` to close. **File > Switch Session** opens it too.

The close button of the Hub hides it in the notification area, so that `Ctrl+Alt+S` keeps working; click its icon to show the Hub again, or use **Exit** in its menu, or **File > Exit**, to end it. Starting `SQLaneHub.exe` again shows the Hub already running.

### Import the clients of sqlt-launcher

SQLane Hub replaces sqlt-launcher, which is no longer part of the archive. To keep the clients you declared in its `sqlt-launcher.xml`, click **Import...** in the **Oracle Clients** window and pick that file. Each `<program>` becomes an Oracle client with its `name`, `oracle_bin_path`, `oracle_home`, `tns_admin` and `nls_lang`; its `executable` is not kept, because the Hub starts the `SQLane.exe` beside it. A client whose name is already in the list is left as it is. A message names the clients imported and those skipped. Then assign the clients to your connections or folders.

## Network use and isolated computers

SQLane opens no network connection of its own: the only connections it makes are the Oracle connections you open. The only other address in the program is a web link in the About box. It therefore works on a computer without internet access, as long as the Oracle databases are reachable. It checks for no updates and sends no usage data.

## Deployment

SQLane is an interactive desktop program. It has no service or headless mode, so it is not meant to run as a Windows service or under a scheduler. For several users on one computer, unpack it once in a folder they can all read and keep the default **User profile folder** choice, so that each user gets their own settings.

## Keyboard shortcuts

The help describes the editor's shortcuts: press `F1` and search for "Keyboard shortcuts". The key map is chosen in **Tools > Settings**, under **Keymap layout**: `Default`, `Default(MS)` or `Custom`. The `Custom` layout reads `custom.keymap`, which you edit in the settings folder (**Tools > Open Settings Folder**). A few shortcuts of the default layout:

| Shortcut | Command |
|---|---|
| `F1` | Help |
| `F5` | Execute the script |
| `Ctrl+Enter` or `F10` | Execute the current statement |
| `F9` | Explain plan |
| `Shift+F10` | Context menu of the focused window |

## Build from source

### Prerequisites

- Visual Studio 2026 with the **Desktop development with C++** workload, toolset v145, and the **C++ MFC for latest v145 build tools (x86 & x64)** component.
- The SDK of an Oracle Instant Client (the `sdk` folder of the "SDK" package), pointed to by the `SQLTOOLS_OCI_SDK` environment variable.
- HTML Help Workshop (`hhc.exe` on `PATH`), to build the help file.

### Build the application

1. Set `SQLTOOLS_OCI_SDK`, for example:

   ```powershell
   [Environment]::SetEnvironmentVariable('SQLTOOLS_OCI_SDK', 'C:\Apps\instantclient_23_x64\sdk', 'User')
   ```

2. Open `SQLTools\SQLTools.sln` and build **Release | x64**. The program, its help and SQLane Hub are written to `_output_\Release.x64\`.
3. To build the release archive, run `__Package\do_x64.bat` from the `__Package` folder. It names the archive after the version of the built `SQLane.exe`. Before writing it, `tools\Test-PackageTraces.ps1` reads every file to publish and stops the script when one holds the parent folder of the repository, the profile folder of the user or a line of the optional file `%USERPROFILE%\.tidhold\release-private-terms.txt`, a list of private terms kept outside the repository.

### Build and test the core

The part of the code that does not depend on MFC is built and tested with CMake 3.25 or later, through the presets of `CMakePresets.json`:

| Preset | Platform |
|---|---|
| `windows-msvc` | Windows, MSVC |
| `windows-coverage` | Windows, clang-cl, with coverage |
| `linux-gcc`, `linux-clang` | Linux |
| `linux-asan` | Linux, with AddressSanitizer and UndefinedBehaviorSanitizer |
| `linux-coverage` | Linux, with coverage |

```powershell
cmake --preset windows-msvc
cmake --build --preset windows-msvc
ctest --preset windows-msvc
```

### Run the full checks

`verify.ps1` runs formatting, build, tests, coverage, duplication, static analysis and SonarQube; the [architecture page](architecture.md#quality-checks) lists its steps. On Windows:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File ./verify.ps1
```

On Linux, or from Windows through WSL:

```powershell
pwsh -NoProfile -File ./verify.ps1 -Preset linux-coverage -SkipSonar
```

`-SkipApplication`, `-SkipStaticAnalysis` and `-SkipSonar` leave out the corresponding steps. The SonarQube step needs a server and a token (`SONAR_HOST_URL`, `SONAR_TOKEN`); without a token it is skipped and reported as not run.
