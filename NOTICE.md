# Notice: modified version of SQLTools

*Version française : [NOTICE.fr.md](NOTICE.fr.md).*

This repository contains a **modified, unofficial version** of SQLTools, distributed under the name **SQLane**. The author of the original program has not produced, reviewed or endorsed it. Please do not report defects of this version to him.

## Original program

| | |
|---|---|
| Program | SQLTools 2.5 build 5, a development tool for Oracle |
| Author | Aleksey Kochetov |
| Copyright | © 1997-2026 Aleksey Kochetov (`SQLTools/VersionInfo.rh`) |
| Website given in the sources | www.sqltools.net |
| Licence | GNU General Public License version 3 (`SQLTools/License.txt`); the file headers allow "version 2 or any later version" |
| Reference sources | imported as received, without any change, in commit `526881c` (2026-11-21) |

The original copyright and licence headers are kept in every file.

## Modifications

- Author of the modifications: curvecoder, from 2026-11-21.
- The modified version is distributed under the same licence, GPL version 3. Its full text is in [LICENSE](LICENSE), a copy of `SQLTools/License.txt`.
- [docs/changes-from-original.md](docs/changes-from-original.md) (in French) explains the changes: fixed defects, rewritten or removed code, visible changes, state of the third-party libraries.
- [docs/changes-inventory.md](docs/changes-inventory.md) lists every added, deleted or modified file, with the share of its original lines that was kept. It is produced from the Git history by `tools/Export-ChangeInventory.ps1`.
- The full Git history, from commit `526881c`, shows every change line by line with its date.

## Third-party components

The original program includes libraries by other authors, under `SQLTools/ThirdParty`. Each one remains under its own licence, given in its files. Only `ColourPickerXP` was removed, together with the only page that still used it: its licence forbade commercial use without its author's permission, which the GPL does not allow. Only `PropTree` was modified, with a modification notice added below its copyright as its licence requires. Each component is detailed in [docs/changes-from-original.md](docs/changes-from-original.md#bibliothèques-tierces).

Added in this version:

| Component | Author | Licence | Use |
|---|---|---|---|
| Fluent UI System Icons | Microsoft | MIT (`SQLTools/res/FluentSystemIcons-LICENSE.txt`) | Toolbar images, built into the executable |
| doctest 2.5.3 | Viktor Kirilov | MIT | Unit tests only, downloaded when the tests are built, not in the executable |
| jscpd 5.4.2 | Andrey Kucherenko | MIT | Code duplication measurement, development tool only |

## No warranty

Like the original program, this version is distributed **without any warranty**, to the extent permitted by applicable law (sections 15 and 16 of GPL version 3).
