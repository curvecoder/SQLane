# Inventaire des fichiers modifiés depuis SQLTools 2.5 build 5

> Fichier généré par `tools/Export-ChangeInventory.ps1` : ne pas le modifier à la main, le régénérer.

- Sources d'origine : commit `526881c` (import tel que reçu de SQLTools 2.5 build 5, © 1997-2015 Aleksey Kochetov).
- Version décrite : commit `0cd1f05` du 2026-11-25.
- Le pourquoi de chaque changement est dans [changes-from-original.md](changes-from-original.md).

## Méthode

Chaque fichier est comparé à sa version d'origine ligne à ligne, en ignorant les différences de blancs et les changements limités à des lignes vides. « Conservé » est la part des lignes d'origine encore présentes. Un fichier déplacé apparaît comme supprimé puis ajouté.

- **Corrigé ou complété** : au moins 90 % des lignes d'origine conservées.
- **Partiellement réécrit** : de 50 % à 90 % conservées.
- **Largement réécrit** : moins de 50 % conservées.
- **Forme seule** : seuls les blancs ou les fins de ligne diffèrent.
- **Binaire ou UTF-16, non mesuré** : images, et fichiers de ressources `.rc` enregistrés en UTF-16, que git compare comme des binaires.

Limite : une ligne reformatée (coupée autrement, renommée) compte comme supprimée puis ajoutée. Un fichier passé au formateur `clang-format` peut donc paraître plus réécrit que sa logique ne l'est ; la catégorie mesure le texte, pas le comportement.

## Synthèse

| Zone | Intact | Forme seule (blancs, fins de ligne) | Corrigé ou complété | Partiellement réécrit | Largement réécrit | Binaire ou UTF-16, non mesuré | Ajouté | Supprimé |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Bibliothèques tierces (SQLTools/ThirdParty) | 1256 | 0 | 3 | 0 | 0 | 0 | 0 | 0 |
| Application (SQLTools) | 649 | 0 | 61 | 18 | 14 | 5 | 19 | 5 |
| Lanceur (sqlt-launcher) | 4 | 0 | 0 | 1 | 0 | 1 | 3 | 0 |
| Aide de référence SQL (sqlqkref) | 152 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| Tests | 0 | 0 | 0 | 0 | 0 | 0 | 29 | 0 |
| Documentation | 0 | 0 | 0 | 0 | 0 | 0 | 2 | 0 |
| Outillage et harnais qualité | 9 | 0 | 1 | 0 | 0 | 0 | 14 | 0 |

## Détail par zone

### Bibliothèques tierces (SQLTools/ThirdParty)

| Fichier | Catégorie | Lignes d'origine | Conservé | Ajoutées | Supprimées |
|---|---|---:|---:|---:|---:|
| `SQLTools/ThirdParty/PropTree/PropTree.cpp` | Corrigé ou complété | 1281 | 100 % | 7 | 2 |
| `SQLTools/ThirdParty/PropTree/PropTreeItem.cpp` | Corrigé ou complété | 691 | 99 % | 11 | 6 |
| `SQLTools/ThirdParty/PropTree/PropTreeList.cpp` | Corrigé ou complété | 807 | 100 % | 8 | 3 |

### Application (SQLTools)

| Fichier | Catégorie | Lignes d'origine | Conservé | Ajoutées | Supprimées |
|---|---|---:|---:|---:|---:|
| `SQLTools/App/ConnectionBar.cpp` | Corrigé ou complété | 102 | 99 % | 2 | 1 |
| `SQLTools/App/FlatVisualStyle.cpp` | Ajouté |  |  | 302 | 0 |
| `SQLTools/App/FlatVisualStyle.h` | Ajouté |  |  | 63 | 0 |
| `SQLTools/App/MainFrm.cpp` | Corrigé ou complété | 927 | 99 % | 45 | 11 |
| `SQLTools/App/MainFrm.h` | Corrigé ou complété | 181 | 100 % | 2 | 0 |
| `SQLTools/App/ToolbarImageList.cpp` | Ajouté |  |  | 68 | 0 |
| `SQLTools/App/ToolbarImageList.h` | Ajouté |  |  | 44 | 0 |
| `SQLTools/AutomatedTesting/handlers/ScriptSplitterHandler.cpp` | Corrigé ou complété | 138 | 99 % | 2 | 2 |
| `SQLTools/Common/AlternativeQuote.cpp` | Ajouté |  |  | 56 | 0 |
| `SQLTools/Common/AlternativeQuote.h` | Ajouté |  |  | 39 | 0 |
| `SQLTools/Common/ExceptionHelper.cpp` | Corrigé ou complété | 365 | 100 % | 1 | 1 |
| `SQLTools/Common/ExceptionHelper.h` | Corrigé ou complété | 140 | 94 % | 21 | 8 |
| `SQLTools/Common/Fastmap.h` | Corrigé ou complété | 191 | 100 % | 1 | 0 |
| `SQLTools/Common/JsonWriter.cpp` | Largement réécrit | 376 | 48 % | 290 | 195 |
| `SQLTools/Common/JsonWriter.h` | Partiellement réécrit | 102 | 79 % | 17 | 21 |
| `SQLTools/Common/ListCtrlDataProvider.cpp` | Corrigé ou complété | 459 | 99 % | 9 | 5 |
| `SQLTools/Common/ManagedListCtrlFilterDlg.cpp` | Corrigé ou complété | 236 | 99 % | 4 | 2 |
| `SQLTools/Common/ManagedListCtrlFilterDlg.rc` | Corrigé ou complété | 94 | 99 % | 1 | 1 |
| `SQLTools/Common/MyUtf.h` | Partiellement réécrit | 33 | 82 % | 8 | 6 |
| `SQLTools/Common/NVector.h` | Corrigé ou complété | 113 | 95 % | 18 | 6 |
| `SQLTools/Common/OEString.h` | Corrigé ou complété | 482 | 99 % | 7 | 3 |
| `SQLTools/Common/PlSqlParser.cpp` | Supprimé | 271 | 0 % | 0 | 271 |
| `SQLTools/Common/PlSqlParser.h` | Corrigé ou complété | 387 | 91 % | 1 | 34 |
| `SQLTools/Common/PlSqlParserEx.cpp` | Corrigé ou complété | 891 | 100 % | 3 | 2 |
| `SQLTools/Common/QuickArray.h` | Corrigé ou complété | 377 | 99 % | 4 | 3 |
| `SQLTools/Common/ScaledImageList.cpp` | Ajouté |  |  | 120 | 0 |
| `SQLTools/Common/ScaledImageList.h` | Ajouté |  |  | 26 | 0 |
| `SQLTools/Common/ScreenScale.cpp` | Ajouté |  |  | 33 | 0 |
| `SQLTools/Common/ScreenScale.h` | Ajouté |  |  | 29 | 0 |
| `SQLTools/Common/SEException.h` | Corrigé ou complété | 38 | 95 % | 1 | 2 |
| `SQLTools/Common/SqlArena.cpp` | Partiellement réécrit | 163 | 56 % | 86 | 71 |
| `SQLTools/Common/SqlArena.h` | Partiellement réécrit | 93 | 59 % | 46 | 38 |
| `SQLTools/Common/SqlFormat.cpp` | Largement réécrit | 629 | 32 % | 967 | 427 |
| `SQLTools/Common/SqlFormat.h` | Partiellement réécrit | 117 | 60 % | 78 | 47 |
| `SQLTools/Common/SqlNumber.cpp` | Largement réécrit | 231 | 39 % | 185 | 141 |
| `SQLTools/Common/SqlNumber.h` | Partiellement réécrit | 64 | 59 % | 24 | 26 |
| `SQLTools/Common/SqlValue.cpp` | Largement réécrit | 587 | 30 % | 391 | 413 |
| `SQLTools/Common/SqlValue.h` | Partiellement réécrit | 195 | 59 % | 100 | 79 |
| `SQLTools/Common/StrHelpers.cpp` | Corrigé ou complété | 522 | 93 % | 1 | 34 |
| `SQLTools/Common/StrHelpers.h` | Partiellement réécrit | 126 | 80 % | 8 | 25 |
| `SQLTools/Common/ValueDict.cpp` | Largement réécrit | 314 | 33 % | 193 | 211 |
| `SQLTools/Common/ValueDict.h` | Partiellement réécrit | 110 | 56 % | 61 | 48 |
| `SQLTools/DatabaseBrowser/DbBrowserList.cpp` | Corrigé ou complété | 704 | 100 % | 3 | 2 |
| `SQLTools/DatabaseBrowser/DbSourceWnd.cpp` | Corrigé ou complété | 1069 | 100 % | 2 | 1 |
| `SQLTools/DatabaseBrowser/ObjectTree_Builder_3.cpp` | Corrigé ou complété | 282 | 96 % | 11 | 11 |
| `SQLTools/DatabaseBrowser/TreeViewer.cpp` | Corrigé ou complété | 1855 | 100 % | 2 | 1 |
| `SQLTools/Help/HTMLDefines.h` | Corrigé ou complété | 800 | 100 % | 1 | 0 |
| `SQLTools/MetaDictionary/MetaObjects.cpp` | Corrigé ou complété | 3219 | 99 % | 21 | 21 |
| `SQLTools/OCI8/ACursor.cpp` | Corrigé ou complété | 306 | 100 % | 12 | 0 |
| `SQLTools/OCI8/ACursor.h` | Corrigé ou complété | 173 | 100 % | 12 | 0 |
| `SQLTools/OCI8/Conversions.cpp` | Supprimé | 91 | 0 % | 0 | 91 |
| `SQLTools/OCI8/Conversions.h` | Supprimé | 50 | 0 % | 0 | 50 |
| `SQLTools/OCI8/Datatypes.cpp` | Corrigé ou complété | 2367 | 100 % | 1 | 2 |
| `SQLTools/OpenEditor/CodeOutlineWnd.cpp` | Corrigé ou complété | 1001 | 100 % | 2 | 1 |
| `SQLTools/OpenEditor/OEAutocompleteCtrl.cpp` | Corrigé ou complété | 711 | 98 % | 17 | 14 |
| `SQLTools/OpenEditor/OEHelpers.h` | Corrigé ou complété | 864 | 100 % | 5 | 1 |
| `SQLTools/OpenEditor/OEPlsSqlSyntax.cpp` | Corrigé ou complété | 1895 | 100 % | 1 | 1 |
| `SQLTools/OpenEditor/OEPlsSqlSyntaxImpl.h` | Corrigé ou complété | 795 | 99 % | 4 | 4 |
| `SQLTools/OpenEditor/OEView.h` | Corrigé ou complété | 903 | 99 % | 6 | 5 |
| `SQLTools/OpenEditor/OEView_1.cpp` | Corrigé ou complété | 5138 | 100 % | 3 | 3 |
| `SQLTools/OpenEditor/OEView_2.cpp` | Corrigé ou complété | 1848 | 99 % | 28 | 24 |
| `SQLTools/OpenEditor/OpenEditorInc.rc` | Corrigé ou complété | 1298 | 99 % | 18 | 18 |
| `SQLTools/OpenGrid/CalcLines.h` | Partiellement réécrit | 53 | 62 % | 41 | 20 |
| `SQLTools/OpenGrid/GridManagerRuler.cpp` | Corrigé ou complété | 664 | 100 % | 2 | 1 |
| `SQLTools/OpenGrid/GridRowIdEdit.cpp` | Partiellement réécrit | 476 | 50 % | 400 | 238 |
| `SQLTools/OpenGrid/GridRowIdEdit.h` | Partiellement réécrit | 90 | 82 % | 27 | 16 |
| `SQLTools/OpenGrid/GridSourceBase.cpp` | Corrigé ou complété | 1201 | 99 % | 18 | 12 |
| `SQLTools/OpenGrid/GridSourceExportXlsx.cpp` | Corrigé ou complété | 499 | 99 % | 4 | 4 |
| `SQLTools/OpenGrid/OciSource.cpp` | Corrigé ou complété | 1823 | 100 % | 14 | 5 |
| `SQLTools/OpenGrid/OciSource.h` | Corrigé ou complété | 244 | 100 % | 3 | 0 |
| `SQLTools/OpenGrid/PopupViewer.cpp` | Corrigé ou complété | 660 | 100 % | 17 | 2 |
| `SQLTools/OpenGrid/PopupViewer.h` | Corrigé ou complété | 107 | 100 % | 1 | 0 |
| `SQLTools/OpenGrid/StringTable.cpp` | Largement réécrit | 123 | 42 % | 62 | 71 |
| `SQLTools/OpenGrid/StringTable.h` | Largement réécrit | 107 | 39 % | 57 | 65 |
| `SQLTools/OpenGrid/ValueTable.cpp` | Partiellement réécrit | 691 | 58 % | 244 | 290 |
| `SQLTools/OpenGrid/ValueTable.h` | Partiellement réécrit | 251 | 63 % | 110 | 93 |
| `SQLTools/OpenGrid/XlsxCellMap.cpp` | Largement réécrit | 291 | 38 % | 172 | 179 |
| `SQLTools/OpenGrid/XlsxCellMap.h` | Partiellement réécrit | 92 | 60 % | 31 | 37 |
| `SQLTools/OracleClient.props` | Ajouté |  |  | 19 | 0 |
| `SQLTools/res/BookletToolbar.bmp` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/BookletToolbar24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/ConnectToolbar.bmp` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/ConnectToolbar24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/FileToolbar.bmp` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/FileToolbar24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/FluentSystemIcons-LICENSE.txt` | Ajouté |  |  | 25 | 0 |
| `SQLTools/res/GridPopupToolbar.bmp` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/GridPopupToolbar24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/SqlToolbar.bmp` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/SqlToolbar24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/sqltools.manifest` | Corrigé ou complété | 37 | 100 % | 10 | 0 |
| `SQLTools/resource1.h` | Corrigé ou complété | 566 | 100 % | 8 | 2 |
| `SQLTools/SQLTools.rc` | Corrigé ou complété | 1648 | 99 % | 105 | 16 |
| `SQLTools/SQLTools.sln` | Corrigé ou complété | 30 | 100 % | 10 | 0 |
| `SQLTools/SQLTools.vcxproj` | Corrigé ou complété | 1738 | 99 % | 54 | 11 |
| `SQLTools/SQLTools.vcxproj.filters` | Corrigé ou complété | 2643 | 99 % | 36 | 15 |
| `SQLTools/SQLWorksheet/BindParser.cpp` | Supprimé | 218 | 0 % | 0 | 218 |
| `SQLTools/SQLWorksheet/BindParser.h` | Supprimé | 35 | 0 % | 0 | 35 |
| `SQLTools/SQLWorksheet/BindSource.h` | Corrigé ou complété | 69 | 99 % | 0 | 1 |
| `SQLTools/SQLWorksheet/Booklet.cpp` | Corrigé ou complété | 525 | 100 % | 6 | 2 |
| `SQLTools/SQLWorksheet/Booklet.h` | Corrigé ou complété | 91 | 100 % | 1 | 0 |
| `SQLTools/SQLWorksheet/CommandParser.cpp` | Largement réécrit | 753 | 27 % | 498 | 553 |
| `SQLTools/SQLWorksheet/CommandParser.h` | Largement réécrit | 151 | 38 % | 125 | 93 |
| `SQLTools/SQLWorksheet/CommandPerformerImpl.cpp` | Corrigé ou complété | 541 | 99 % | 7 | 7 |
| `SQLTools/SQLWorksheet/CommandPerformerImpl.h` | Corrigé ou complété | 167 | 98 % | 3 | 3 |
| `SQLTools/SQLWorksheet/ExecuteTask.cpp` | Corrigé ou complété | 175 | 99 % | 1 | 1 |
| `SQLTools/SQLWorksheet/ExplainPlanSource.cpp` | Corrigé ou complété | 472 | 100 % | 2 | 1 |
| `SQLTools/SQLWorksheet/OutputView.cpp` | Corrigé ou complété | 391 | 100 % | 2 | 1 |
| `SQLTools/SQLWorksheet/PlSqlAnalyser.cpp` | Largement réécrit | 414 | 23 % | 299 | 319 |
| `SQLTools/SQLWorksheet/PlSqlAnalyser.h` | Largement réécrit | 73 | 41 % | 85 | 43 |
| `SQLTools/SQLWorksheet/PlsSqlParser.cpp` | Largement réécrit | 317 | 29 % | 194 | 226 |
| `SQLTools/SQLWorksheet/PlsSqlParser.h` | Partiellement réécrit | 312 | 79 % | 84 | 67 |
| `SQLTools/SQLWorksheet/ScriptAnalyser.cpp` | Largement réécrit | 329 | 16 % | 197 | 275 |
| `SQLTools/SQLWorksheet/ScriptAnalyser.h` | Partiellement réécrit | 53 | 66 % | 38 | 18 |
| `SQLTools/SQLWorksheet/SqlPlusLaunch.cpp` | Ajouté |  |  | 121 | 0 |
| `SQLTools/SQLWorksheet/SqlPlusLaunch.h` | Ajouté |  |  | 56 | 0 |
| `SQLTools/SQLWorksheet/SQLWorksheetDoc.cpp` | Corrigé ou complété | 2130 | 100 % | 5 | 5 |
| `SQLTools/SQLWorksheet/SQLWorksheetDoc3.cpp` | Corrigé ou complété | 225 | 92 % | 86 | 18 |
| `SQLTools/SQLWorksheet/SQLWorksheetDoc4.cpp` | Partiellement réécrit | 819 | 87 % | 104 | 104 |
| `SQLTools/SQLWorksheet/StatView.cpp` | Corrigé ou complété | 432 | 100 % | 2 | 1 |
| `SQLTools/StdAfx.h` | Corrigé ou complété | 228 | 100 % | 1 | 0 |
| `SQLTools/Utilities/Grep/GrepView.cpp` | Corrigé ou complété | 428 | 100 % | 2 | 1 |

### Lanceur (sqlt-launcher)

| Fichier | Catégorie | Lignes d'origine | Conservé | Ajoutées | Supprimées |
|---|---|---:|---:|---:|---:|
| `sqlt-launcher/LaunchPlan.cpp` | Ajouté |  |  | 73 | 0 |
| `sqlt-launcher/LaunchPlan.h` | Ajouté |  |  | 49 | 0 |
| `sqlt-launcher/sqlt-launcher.cpp` | Partiellement réécrit | 914 | 88 % | 89 | 108 |
| `sqlt-launcher/sqlt-launcher.rc` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `sqlt-launcher/sqlt-launcher.vcxproj` | Ajouté |  |  | 115 | 0 |

### Tests

| Fichier | Catégorie | Lignes d'origine | Conservé | Ajoutées | Supprimées |
|---|---|---:|---:|---:|---:|
| `tests/AlternativeQuoteTests.cpp` | Ajouté |  |  | 46 | 0 |
| `tests/CMakeLists.txt` | Ajouté |  |  | 40 | 0 |
| `tests/CommandParserTests.cpp` | Ajouté |  |  | 787 | 0 |
| `tests/GridRowIdEditTests.cpp` | Ajouté |  |  | 328 | 0 |
| `tests/JsonWriterTests.cpp` | Ajouté |  |  | 329 | 0 |
| `tests/LaunchPlanTests.cpp` | Ajouté |  |  | 108 | 0 |
| `tests/oracle/Export-ToCharCorpus.ps1` | Ajouté |  |  | 306 | 0 |
| `tests/oracle/ToCharDate.tsv` | Ajouté |  |  | 882 | 0 |
| `tests/oracle/ToCharNumber.tsv` | Ajouté |  |  | 4714 | 0 |
| `tests/oracle/ToCharTimestamp.tsv` | Ajouté |  |  | 72 | 0 |
| `tests/oracle/ToCharTimestampTz.tsv` | Ajouté |  |  | 82 | 0 |
| `tests/oracle/UiDemoSchema.sql` | Ajouté |  |  | 207 | 0 |
| `tests/PlSqlAnalyserTests.cpp` | Ajouté |  |  | 330 | 0 |
| `tests/PlsSqlParserTests.cpp` | Ajouté |  |  | 404 | 0 |
| `tests/ScriptAnalyserTests.cpp` | Ajouté |  |  | 270 | 0 |
| `tests/SqlArenaTests.cpp` | Ajouté |  |  | 256 | 0 |
| `tests/SqlFormatTests.cpp` | Ajouté |  |  | 739 | 0 |
| `tests/SqlNumberTests.cpp` | Ajouté |  |  | 277 | 0 |
| `tests/SqlPlusLaunchTests.cpp` | Ajouté |  |  | 105 | 0 |
| `tests/SqlValueTests.cpp` | Ajouté |  |  | 809 | 0 |
| `tests/StringTableTests.cpp` | Ajouté |  |  | 317 | 0 |
| `tests/TestMain.cpp` | Ajouté |  |  | 2 | 0 |
| `tests/ToCharCorpusTests.cpp` | Ajouté |  |  | 268 | 0 |
| `tests/ValueDictTests.cpp` | Ajouté |  |  | 434 | 0 |
| `tests/ValueTableFixture.h` | Ajouté |  |  | 74 | 0 |
| `tests/ValueTableInternTests.cpp` | Ajouté |  |  | 211 | 0 |
| `tests/ValueTableSortTests.cpp` | Ajouté |  |  | 215 | 0 |
| `tests/ValueTableTests.cpp` | Ajouté |  |  | 707 | 0 |
| `tests/XlsxCellMapTests.cpp` | Ajouté |  |  | 326 | 0 |

### Documentation

| Fichier | Catégorie | Lignes d'origine | Conservé | Ajoutées | Supprimées |
|---|---|---:|---:|---:|---:|
| `docs/changes-from-original.md` | Ajouté |  |  | 173 | 0 |
| `docs/progress.md` | Ajouté |  |  | 207 | 0 |

### Outillage et harnais qualité

| Fichier | Catégorie | Lignes d'origine | Conservé | Ajoutées | Supprimées |
|---|---|---:|---:|---:|---:|
| `.clang-format` | Ajouté |  |  | 21 | 0 |
| `.clang-tidy` | Ajouté |  |  | 42 | 0 |
| `.editorconfig` | Ajouté |  |  | 28 | 0 |
| `.gitattributes` | Ajouté |  |  | 14 | 0 |
| `.gitignore` | Corrigé ou complété | 48 | 100 % | 3 | 0 |
| `CMakeLists.txt` | Ajouté |  |  | 49 | 0 |
| `CMakePresets.json` | Ajouté |  |  | 57 | 0 |
| `NOTICE.md` | Ajouté |  |  | 40 | 0 |
| `package.json` | Ajouté |  |  | 6 | 0 |
| `package-lock.json` | Ajouté |  |  | 162 | 0 |
| `quality/strict-files.txt` | Ajouté |  |  | 39 | 0 |
| `sonar-project.properties` | Ajouté |  |  | 8 | 0 |
| `tools/Export-ChangeInventory.ps1` | Ajouté |  |  | 265 | 0 |
| `tools/toolbar_icons.py` | Ajouté |  |  | 224 | 0 |
| `verify.ps1` | Ajouté |  |  | 265 | 0 |
