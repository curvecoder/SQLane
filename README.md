<p align="center">
  <img src="assets/sqlane.png" alt="SQLane logo" width="128" height="128">
</p>

<h1 align="center">SQLane</h1>

<p align="center">
  A Windows desktop tool for Oracle database developers and DBAs.<br>
  Modified, unofficial version of <strong>SQLTools 2.5</strong> by Aleksey Kochetov.
</p>

<p align="center">
  <a href="https://ko-fi.com/cedriclabs"><img src="https://ko-fi.com/img/githubbutton_sm.svg" alt="Support SQLane on Ko-fi"></a>
</p>

*Version française : [README.fr.md](README.fr.md).*

## A fork of SQLTools

SQLane is based on SQLTools 2.5 build 5, a free Oracle development tool written by Aleksey Kochetov and released under the GNU General Public License. It is **not** an official release: the original author has not produced, reviewed or endorsed it, so please report SQLane problems on [this repository's issues page](https://github.com/curvecoder/SQLane/issues), not to him.

The original sources were imported unchanged (commit `526881c`), and every change since then is in the Git history. [NOTICE.md](NOTICE.md) gives the attribution and licence details. [docs/changes-from-original.md](docs/changes-from-original.md) explains every change: fixed defects, rewritten and removed code, visible changes, and the state of each third-party library.

SQLane keeps its own settings (`%APPDATA%\SQLane` and `HKCU\Software\SQLane`), so it can run side by side with SQLTools. On first launch it offers to import the SQLTools settings, which it only reads.

## What changed compared with SQLTools 2.5

- **Defects fixed.** Each fix starts with a test that reproduces the defect. Examples: grid edits written to the wrong column when the `SELECT` used an alias, numbers formatted unlike Oracle's `TO_CHAR`, and the password visible on the command line of "Execute in SQL*Plus".
- **Stored passwords.** They are protected by your Windows account (DPAPI) when no master password is set. With a master password, the key is derived with PBKDF2-HMAC-SHA256 and values are encrypted with AES-256-GCM. See [docs/architecture.md](docs/architecture.md#security).
- **Interface.** Flat theme, redrawn 32-bit toolbar icons (Fluent UI System Icons), Segoe UI dialogs, and scaling to the DPI of the primary screen.
- **SQLane Hub.** `SQLaneHub.exe` arranges the saved connections in a tree of coloured folders and opens each one in its own SQLane, in a tab, with the Oracle client chosen for it (`PATH`, `TNS_ADMIN`, `NLS_LANG`). It replaces `sqlt-launcher`. See the [user guide](docs/user-guide.md).
- **Markdown export.** Copy or export a result grid or an explain plan as a GitHub Flavored Markdown table.
- **Tested core.** The parts of the code that do not depend on MFC are built with CMake, under strict warnings, and covered by unit tests on Windows and Linux.

The full list of changes, with the commit of each one, is in [docs/changes-from-original.md](docs/changes-from-original.md); [docs/changes-inventory.md](docs/changes-inventory.md) lists every file touched.

## Requirements

- Windows 10 or 11, 64-bit.
- A 64-bit Oracle client, such as [Oracle Instant Client](https://www.oracle.com/database/technologies/instant-client.html). SQLane does not include one. It starts without one, and loads the Oracle client of a connection when it opens it: the one chosen in SQLane Hub, or else the `OCI.DLL` found on `PATH`.

## Installation

SQLane is portable: there is no installer.

1. Download `SQLane_<version>_x64.zip` from the [Releases page](https://github.com/curvecoder/SQLane/releases).
2. Unpack it anywhere, for example in your user folder or on a USB drive.
3. Run `SQLane.exe`.

The [user guide](docs/user-guide.md) describes the first launch, where settings are kept, and how to build SQLane from source.

## Documentation

- [User guide](docs/user-guide.md): installation, first launch, settings, building from source.
- [Architecture](docs/architecture.md): modules, threading, memory, security, quality checks.
- The built-in help (`F1`, or `SQLane.chm` next to the executable) describes every window and command.

## Support & Sponsoring

SQLane is free. If it saves you time, you can support its maintenance on Ko-fi:

<a href="https://ko-fi.com/cedriclabs"><img src="https://ko-fi.com/img/githubbutton_sm.svg" alt="Support SQLane on Ko-fi"></a>

Bug reports and feature requests are welcome on the [issues page](https://github.com/curvecoder/SQLane/issues/new/choose).

## Licence

SQLane is distributed under the [GNU General Public License version 3](LICENSE), like SQLTools. It comes with **no warranty**, to the extent permitted by applicable law. The third-party libraries under `SQLTools/ThirdParty` keep their own licences; see [NOTICE.md](NOTICE.md).

## Acknowledgements

SQLane exists because Aleksey Kochetov wrote SQLTools and published its sources. Thanks also to the SQLTools contributors named in the program's About box, and to the authors of the libraries it uses.
