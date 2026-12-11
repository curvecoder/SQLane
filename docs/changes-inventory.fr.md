# Inventaire des fichiers modifiés depuis SQLTools 2.5 build 5

> Fichier généré par `tools/Export-ChangeInventory.ps1` : ne pas le modifier à la main, le régénérer. English version: [changes-inventory.md](changes-inventory.md).

- Sources d'origine : commit `526881c` (import tel que reçu de SQLTools 2.5 build 5, © 1997-2015 Aleksey Kochetov).
- Version décrite : commit `c42c619` du 2026-12-11.
- Le pourquoi de chaque changement est dans [changes-from-original.fr.md](changes-from-original.fr.md).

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
| Bibliothèques tierces (SQLTools/ThirdParty) | 1252 | 0 | 5 | 0 | 0 | 0 | 15 | 2 |
| Application (SQLTools) | 199 | 0 | 259 | 39 | 35 | 25 | 494 | 195 |
| Lanceur (sqlt-launcher) | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 6 |
| Aide de référence SQL (sqlqkref) | 152 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| Tests | 0 | 0 | 0 | 0 | 0 | 0 | 136 | 0 |
| Documentation | 0 | 0 | 0 | 0 | 0 | 0 | 10 | 0 |
| Outillage et harnais qualité | 5 | 0 | 1 | 0 | 0 | 0 | 87 | 4 |

## Détail par zone

### Bibliothèques tierces (SQLTools/ThirdParty)

| Fichier | Catégorie | Lignes d'origine | Conservé | Ajoutées | Supprimées |
|---|---|---:|---:|---:|---:|
| `SQLTools/ThirdParty/ColourPickerXP/ColourPickerXP.cpp` | Supprimé | 2226 | 0 % | 0 | 2226 |
| `SQLTools/ThirdParty/ColourPickerXP/ColourPickerXP.h` | Supprimé | 555 | 0 % | 0 | 555 |
| `SQLTools/ThirdParty/CTreePropSheet/TreePropSheet.h` | Corrigé ou complété | 496 | 100 % | 1 | 1 |
| `SQLTools/ThirdParty/FileWatch/FileWatch.cpp` | Corrigé ou complété | 383 | 99 % | 5 | 5 |
| `SQLTools/ThirdParty/md4c/entity.c` | Ajouté |  |  | 2185 | 0 |
| `SQLTools/ThirdParty/md4c/entity.h` | Ajouté |  |  | 43 | 0 |
| `SQLTools/ThirdParty/md4c/LICENSE.md` | Ajouté |  |  | 22 | 0 |
| `SQLTools/ThirdParty/md4c/md4c.c` | Ajouté |  |  | 7385 | 0 |
| `SQLTools/ThirdParty/md4c/md4c.h` | Ajouté |  |  | 495 | 0 |
| `SQLTools/ThirdParty/md4c/md4c-html.c` | Ajouté |  |  | 658 | 0 |
| `SQLTools/ThirdParty/md4c/md4c-html.h` | Ajouté |  |  | 68 | 0 |
| `SQLTools/ThirdParty/mermaid/LICENSE` | Ajouté |  |  | 21 | 0 |
| `SQLTools/ThirdParty/mermaid/mermaid.min.js` | Ajouté |  |  | 4329 | 0 |
| `SQLTools/ThirdParty/PropTree/PropTree.cpp` | Corrigé ou complété | 1281 | 100 % | 7 | 2 |
| `SQLTools/ThirdParty/PropTree/PropTreeItem.cpp` | Corrigé ou complété | 691 | 99 % | 11 | 6 |
| `SQLTools/ThirdParty/PropTree/PropTreeList.cpp` | Corrigé ou complété | 807 | 100 % | 8 | 3 |
| `SQLTools/ThirdParty/WebView2/include/WebView2.h` | Ajouté |  |  | 69222 | 0 |
| `SQLTools/ThirdParty/WebView2/include/WebView2EnvironmentOptions.h` | Ajouté |  |  | 450 | 0 |
| `SQLTools/ThirdParty/WebView2/LICENSE.txt` | Ajouté |  |  | 27 | 0 |
| `SQLTools/ThirdParty/WebView2/NOTICE.txt` | Ajouté |  |  | 85 | 0 |
| `SQLTools/ThirdParty/WebView2/x64/WebView2Loader.dll` | Ajouté |  |  | 0 | 0 |
| `SQLTools/ThirdParty/WebView2/x86/WebView2Loader.dll` | Ajouté |  |  | 0 | 0 |

### Application (SQLTools)

| Fichier | Catégorie | Lignes d'origine | Conservé | Ajoutées | Supprimées |
|---|---|---:|---:|---:|---:|
| `SQLTools/App/ActiveIconStyle.cpp` | Ajouté |  |  | 73 | 0 |
| `SQLTools/App/ActiveIconStyle.h` | Ajouté |  |  | 36 | 0 |
| `SQLTools/App/CommandLineParser.cpp` | Corrigé ou complété | 327 | 98 % | 34 | 8 |
| `SQLTools/App/CommandLineParser.h` | Corrigé ou complété | 81 | 98 % | 8 | 2 |
| `SQLTools/App/ConnectionBar.cpp` | Corrigé ou complété | 102 | 99 % | 2 | 1 |
| `SQLTools/App/ConnectionBar.h` | Corrigé ou complété | 51 | 98 % | 1 | 1 |
| `SQLTools/App/ConnectionButton.cpp` | Corrigé ou complété | 126 | 100 % | 2 | 0 |
| `SQLTools/App/ConnectionButton.h` | Corrigé ou complété | 51 | 98 % | 1 | 1 |
| `SQLTools/App/ConnectionTasks.cpp` | Corrigé ou complété | 761 | 97 % | 28 | 21 |
| `SQLTools/App/DbObjectNameFormatter.cpp` | Ajouté |  |  | 113 | 0 |
| `SQLTools/App/DbObjectNameFormatter.h` | Ajouté |  |  | 29 | 0 |
| `SQLTools/App/FlatBorderRenderer.cpp` | Ajouté |  |  | 182 | 0 |
| `SQLTools/App/FlatBorderRenderer.h` | Ajouté |  |  | 38 | 0 |
| `SQLTools/App/FlatVisualStyle.cpp` | Ajouté |  |  | 499 | 0 |
| `SQLTools/App/FlatVisualStyle.h` | Ajouté |  |  | 89 | 0 |
| `SQLTools/App/IconStyle.cpp` | Ajouté |  |  | 68 | 0 |
| `SQLTools/App/IconStyle.h` | Ajouté |  |  | 70 | 0 |
| `SQLTools/App/MainFrm.cpp` | Corrigé ou complété | 927 | 96 % | 94 | 34 |
| `SQLTools/App/MainFrm.h` | Corrigé ou complété | 181 | 99 % | 7 | 2 |
| `SQLTools/App/OpenFilesWnd.cpp` | Corrigé ou complété | 252 | 98 % | 3 | 4 |
| `SQLTools/App/OpenFilesWnd.h` | Corrigé ou complété | 60 | 98 % | 1 | 1 |
| `SQLTools/App/OracleClientLoader.cpp` | Ajouté |  |  | 171 | 0 |
| `SQLTools/App/OracleClientLoader.h` | Ajouté |  |  | 51 | 0 |
| `SQLTools/App/RoundedOutline.cpp` | Ajouté |  |  | 66 | 0 |
| `SQLTools/App/RoundedOutline.h` | Ajouté |  |  | 56 | 0 |
| `SQLTools/App/SessionCache.cpp` | Corrigé ou complété | 662 | 99 % | 4 | 4 |
| `SQLTools/App/SessionCache.h` | Corrigé ou complété | 83 | 98 % | 2 | 2 |
| `SQLTools/App/SQLTools.cpp` | Corrigé ou complété | 1052 | 91 % | 186 | 99 |
| `SQLTools/App/SQLTools.h` | Corrigé ou complété | 233 | 99 % | 18 | 3 |
| `SQLTools/App/SQLTools_2.cpp` | Partiellement réécrit | 572 | 57 % | 250 | 244 |
| `SQLTools/App/SQLTools_3.cpp` | Corrigé ou complété | 469 | 97 % | 146 | 12 |
| `SQLTools/App/SQLTools_4.cpp` | Corrigé ou complété | 318 | 97 % | 34 | 11 |
| `SQLTools/App/SQLUtilities.cpp` | Supprimé | 113 | 0 % | 0 | 113 |
| `SQLTools/App/SQLUtilities.h` | Supprimé | 29 | 0 % | 0 | 29 |
| `SQLTools/App/ToolbarImageList.cpp` | Ajouté |  |  | 110 | 0 |
| `SQLTools/App/ToolbarImageList.h` | Ajouté |  |  | 55 | 0 |
| `SQLTools/AutomatedTesting/handlers/ColumnAutocompleteHandler.cpp` | Corrigé ou complété | 193 | 90 % | 19 | 19 |
| `SQLTools/AutomatedTesting/handlers/EditorScriptHandler.cpp` | Corrigé ou complété | 3765 | 98 % | 161 | 79 |
| `SQLTools/AutomatedTesting/handlers/ScriptSplitterHandler.cpp` | Corrigé ou complété | 138 | 96 % | 6 | 6 |
| `SQLTools/AutomatedTesting/handlers/SqlFormatterHandler.cpp` | Corrigé ou complété | 503 | 98 % | 14 | 8 |
| `SQLTools/AutomatedTesting/TestController.cpp` | Corrigé ou complété | 126 | 94 % | 8 | 8 |
| `SQLTools/Common/AppGlobal.cpp` | Supprimé | 91 | 0 % | 0 | 91 |
| `SQLTools/Common/AppGlobal.h` | Supprimé | 47 | 0 % | 0 | 47 |
| `SQLTools/Common/AppUtilities.cpp` | Supprimé | 499 | 0 % | 0 | 499 |
| `SQLTools/Common/AppUtilities.h` | Supprimé | 69 | 0 % | 0 | 69 |
| `SQLTools/Common/clock64.cpp` | Supprimé | 36 | 0 % | 0 | 36 |
| `SQLTools/Common/clock64.h` | Supprimé | 24 | 0 % | 0 | 24 |
| `SQLTools/Common/ConfigFilesLocator.cpp` | Supprimé | 212 | 0 % | 0 | 212 |
| `SQLTools/Common/ConfigFilesLocator.h` | Supprimé | 53 | 0 % | 0 | 53 |
| `SQLTools/Common/CustomShellContextMenu.cpp` | Supprimé | 362 | 0 % | 0 | 362 |
| `SQLTools/Common/CustomShellContextMenu.h` | Supprimé | 40 | 0 % | 0 | 40 |
| `SQLTools/Common/DirSelectDlg.cpp` | Supprimé | 206 | 0 % | 0 | 206 |
| `SQLTools/Common/DirSelectDlg.dlg` | Supprimé | 45 | 0 % | 0 | 45 |
| `SQLTools/Common/DirSelectDlg.h` | Supprimé | 68 | 0 % | 0 | 68 |
| `SQLTools/Common/DlgDataExt.cpp` | Supprimé | 168 | 0 % | 0 | 168 |
| `SQLTools/Common/DlgDataExt.h` | Supprimé | 30 | 0 % | 0 | 30 |
| `SQLTools/Common/DockableContainer.cpp` | Supprimé | 67 | 0 % | 0 | 67 |
| `SQLTools/Common/DockableContainer.h` | Supprimé | 54 | 0 % | 0 | 54 |
| `SQLTools/Common/EditWithSelPos.cpp` | Supprimé | 87 | 0 % | 0 | 87 |
| `SQLTools/Common/EditWithSelPos.h` | Supprimé | 39 | 0 % | 0 | 39 |
| `SQLTools/Common/ErrorDlg.cpp` | Supprimé | 188 | 0 % | 0 | 188 |
| `SQLTools/Common/ErrorDlg.h` | Supprimé | 46 | 0 % | 0 | 46 |
| `SQLTools/Common/ExceptionHelper.cpp` | Supprimé | 365 | 0 % | 0 | 365 |
| `SQLTools/Common/ExceptionHelper.h` | Supprimé | 140 | 0 % | 0 | 140 |
| `SQLTools/Common/FakeRClick.cpp` | Supprimé | 38 | 0 % | 0 | 38 |
| `SQLTools/Common/FakeRClick.h` | Supprimé | 31 | 0 % | 0 | 31 |
| `SQLTools/Common/Fastmap.h` | Supprimé | 191 | 0 % | 0 | 191 |
| `SQLTools/Common/FileExplorerWnd.cpp` | Supprimé | 933 | 0 % | 0 | 933 |
| `SQLTools/Common/FileExplorerWnd.h` | Supprimé | 121 | 0 % | 0 | 121 |
| `SQLTools/Common/FileExplorerWnd2.cpp` | Supprimé | 365 | 0 % | 0 | 365 |
| `SQLTools/Common/FilenameTemplate.cpp` | Supprimé | 67 | 0 % | 0 | 67 |
| `SQLTools/Common/FilenameTemplate.h` | Supprimé | 49 | 0 % | 0 | 49 |
| `SQLTools/Common/FixedArray.h` | Supprimé | 92 | 0 % | 0 | 92 |
| `SQLTools/Common/GlobalMutex.cpp` | Supprimé | 38 | 0 % | 0 | 38 |
| `SQLTools/Common/GlobalMutex.h` | Supprimé | 25 | 0 % | 0 | 25 |
| `SQLTools/Common/GUICommandDictionary.cpp` | Supprimé | 658 | 0 % | 0 | 658 |
| `SQLTools/Common/GUICommandDictionary.h` | Supprimé | 61 | 0 % | 0 | 61 |
| `SQLTools/Common/InputDlg.cpp` | Supprimé | 43 | 0 % | 0 | 43 |
| `SQLTools/Common/InputDlg.h` | Supprimé | 62 | 0 % | 0 | 62 |
| `SQLTools/Common/JsonWriter.cpp` | Supprimé | 376 | 0 % | 0 | 376 |
| `SQLTools/Common/JsonWriter.h` | Supprimé | 102 | 0 % | 0 | 102 |
| `SQLTools/Common/LabelWithWaitBar.cpp` | Supprimé | 171 | 0 % | 0 | 171 |
| `SQLTools/Common/LabelWithWaitBar.h` | Supprimé | 67 | 0 % | 0 | 67 |
| `SQLTools/Common/ListCtrlDataProvider.cpp` | Supprimé | 459 | 0 % | 0 | 459 |
| `SQLTools/Common/ListCtrlDataProvider.h` | Supprimé | 208 | 0 % | 0 | 208 |
| `SQLTools/Common/ManagedListCtrl.cpp` | Supprimé | 107 | 0 % | 0 | 107 |
| `SQLTools/Common/ManagedListCtrl.h` | Supprimé | 90 | 0 % | 0 | 90 |
| `SQLTools/Common/ManagedListCtrlFilterDlg.cpp` | Supprimé | 236 | 0 % | 0 | 236 |
| `SQLTools/Common/ManagedListCtrlFilterDlg.h` | Supprimé | 72 | 0 % | 0 | 72 |
| `SQLTools/Common/ManagedListCtrlFilterDlg.rc` | Supprimé | 94 | 0 % | 0 | 94 |
| `SQLTools/Common/ManagedListCtrlFilterDlg.rh` | Supprimé | 24 | 0 % | 0 | 24 |
| `SQLTools/Common/ManagedListCtrlFilterDlg-1.bmp` | Supprimé |  |  | 0 | 0 |
| `SQLTools/Common/MemoryMappedFile.cpp` | Supprimé | 157 | 0 % | 0 | 157 |
| `SQLTools/Common/MemoryMappedFile.h` | Supprimé | 65 | 0 % | 0 | 65 |
| `SQLTools/Common/MyUtf.cpp` | Supprimé | 117 | 0 % | 0 | 117 |
| `SQLTools/Common/MyUtf.h` | Supprimé | 33 | 0 % | 0 | 33 |
| `SQLTools/Common/NVector.h` | Supprimé | 113 | 0 % | 0 | 113 |
| `SQLTools/Common/OEString.cpp` | Supprimé | 32 | 0 % | 0 | 32 |
| `SQLTools/Common/OEString.h` | Supprimé | 482 | 0 % | 0 | 482 |
| `SQLTools/Common/OETabCtrl.cpp` | Supprimé | 395 | 0 % | 0 | 395 |
| `SQLTools/Common/OETabCtrl.h` | Supprimé | 59 | 0 % | 0 | 59 |
| `SQLTools/Common/OsException.cpp` | Supprimé | 77 | 0 % | 0 | 77 |
| `SQLTools/Common/OsException.h` | Supprimé | 39 | 0 % | 0 | 39 |
| `SQLTools/Common/OsInfo.cpp` | Supprimé | 209 | 0 % | 0 | 209 |
| `SQLTools/Common/OsInfo.h` | Supprimé | 29 | 0 % | 0 | 29 |
| `SQLTools/Common/PlSqlParser.cpp` | Supprimé | 271 | 0 % | 0 | 271 |
| `SQLTools/Common/PlSqlParser.h` | Supprimé | 387 | 0 % | 0 | 387 |
| `SQLTools/Common/PlSqlParserEx.cpp` | Supprimé | 891 | 0 % | 0 | 891 |
| `SQLTools/Common/PlSqlParserEx.h` | Supprimé | 125 | 0 % | 0 | 125 |
| `SQLTools/Common/Properties.h` | Supprimé | 186 | 0 % | 0 | 186 |
| `SQLTools/Common/PropertySheetMem.cpp` | Supprimé | 922 | 0 % | 0 | 922 |
| `SQLTools/Common/PropertySheetMem.h` | Supprimé | 267 | 0 % | 0 | 267 |
| `SQLTools/Common/PropTreeItemComboOnSelect.cpp` | Supprimé | 54 | 0 % | 0 | 54 |
| `SQLTools/Common/PropTreeItemComboOnSelect.h` | Supprimé | 74 | 0 % | 0 | 74 |
| `SQLTools/Common/PropTreeItemFolder.cpp` | Supprimé | 110 | 0 % | 0 | 110 |
| `SQLTools/Common/PropTreeItemFolder.h` | Supprimé | 137 | 0 % | 0 | 137 |
| `SQLTools/Common/PropTreePage.cpp` | Supprimé | 537 | 0 % | 0 | 537 |
| `SQLTools/Common/PropTreePage.h` | Supprimé | 237 | 0 % | 0 | 237 |
| `SQLTools/Common/PropTreePage.rc` | Supprimé | 90 | 0 % | 0 | 90 |
| `SQLTools/Common/PropTreePage.rh` | Supprimé | 18 | 0 % | 0 | 18 |
| `SQLTools/Common/PropTreePageHelpers.h` | Supprimé | 204 | 0 % | 0 | 204 |
| `SQLTools/Common/PropTreeSearchBar.cpp` | Supprimé | 1025 | 0 % | 0 | 1025 |
| `SQLTools/Common/PropTreeSearchBar.h` | Supprimé | 305 | 0 % | 0 | 305 |
| `SQLTools/Common/QuickArray.cpp` | Supprimé | 204 | 0 % | 0 | 204 |
| `SQLTools/Common/QuickArray.h` | Supprimé | 377 | 0 % | 0 | 377 |
| `SQLTools/Common/RecArray.cpp` | Supprimé | 185 | 0 % | 0 | 185 |
| `SQLTools/Common/RecArray.h` | Supprimé | 117 | 0 % | 0 | 117 |
| `SQLTools/Common/RecentFilesListCtrl.cpp` | Supprimé | 156 | 0 % | 0 | 156 |
| `SQLTools/Common/RecentFilesListCtrl.h` | Supprimé | 134 | 0 % | 0 | 134 |
| `SQLTools/Common/RecentFileWnd.cpp` | Supprimé | 317 | 0 % | 0 | 317 |
| `SQLTools/Common/RecentFileWnd.h` | Supprimé | 53 | 0 % | 0 | 53 |
| `SQLTools/Common/SEException.cpp` | Supprimé | 101 | 0 % | 0 | 101 |
| `SQLTools/Common/SEException.h` | Supprimé | 38 | 0 % | 0 | 38 |
| `SQLTools/Common/SimpleDragDataSource.cpp` | Supprimé | 104 | 0 % | 0 | 104 |
| `SQLTools/Common/SimpleDragDataSource.h` | Supprimé | 48 | 0 % | 0 | 48 |
| `SQLTools/Common/SnippetListWnd.cpp` | Supprimé | 1826 | 0 % | 0 | 1826 |
| `SQLTools/Common/SnippetListWnd.h` | Supprimé | 337 | 0 % | 0 | 337 |
| `SQLTools/Common/SqlArena.cpp` | Supprimé | 163 | 0 % | 0 | 163 |
| `SQLTools/Common/SqlArena.h` | Supprimé | 93 | 0 % | 0 | 93 |
| `SQLTools/Common/SqlFormat.cpp` | Supprimé | 629 | 0 % | 0 | 629 |
| `SQLTools/Common/SqlFormat.h` | Supprimé | 117 | 0 % | 0 | 117 |
| `SQLTools/Common/SqlNumber.cpp` | Supprimé | 231 | 0 % | 0 | 231 |
| `SQLTools/Common/SqlNumber.h` | Supprimé | 64 | 0 % | 0 | 64 |
| `SQLTools/Common/SqlValue.cpp` | Supprimé | 587 | 0 % | 0 | 587 |
| `SQLTools/Common/SqlValue.h` | Supprimé | 195 | 0 % | 0 | 195 |
| `SQLTools/Common/StackTracer.cpp` | Supprimé | 193 | 0 % | 0 | 193 |
| `SQLTools/Common/StackTracer.h` | Supprimé | 31 | 0 % | 0 | 31 |
| `SQLTools/Common/StrHelpers.cpp` | Supprimé | 522 | 0 % | 0 | 522 |
| `SQLTools/Common/StrHelpers.h` | Supprimé | 126 | 0 % | 0 | 126 |
| `SQLTools/Common/TempFilesManager.cpp` | Supprimé | 93 | 0 % | 0 | 93 |
| `SQLTools/Common/TempFilesManager.h` | Supprimé | 38 | 0 % | 0 | 38 |
| `SQLTools/Common/TiXmlUtils.cpp` | Supprimé | 53 | 0 % | 0 | 53 |
| `SQLTools/Common/TiXmlUtils.h` | Supprimé | 26 | 0 % | 0 | 26 |
| `SQLTools/Common/ValueDict.cpp` | Supprimé | 314 | 0 % | 0 | 314 |
| `SQLTools/Common/ValueDict.h` | Supprimé | 110 | 0 % | 0 | 110 |
| `SQLTools/Common/VisualAttributes.cpp` | Supprimé | 205 | 0 % | 0 | 205 |
| `SQLTools/Common/VisualAttributes.h` | Supprimé | 184 | 0 % | 0 | 184 |
| `SQLTools/Common/VisualAttributesPage.cpp` | Supprimé | 480 | 0 % | 0 | 480 |
| `SQLTools/Common/VisualAttributesPage.h` | Supprimé | 93 | 0 % | 0 | 93 |
| `SQLTools/Common/WorkbookMDIFrame.cpp` | Supprimé | 582 | 0 % | 0 | 582 |
| `SQLTools/Common/WorkbookMDIFrame.h` | Supprimé | 107 | 0 % | 0 | 107 |
| `SQLTools/Common/XmlStreamerBase.cpp` | Supprimé | 219 | 0 % | 0 | 219 |
| `SQLTools/Common/XmlStreamerBase.h` | Supprimé | 105 | 0 % | 0 | 105 |
| `SQLTools/ConnectData/Base64Text.cpp` | Ajouté |  |  | 122 | 0 |
| `SQLTools/ConnectData/Base64Text.h` | Ajouté |  |  | 38 | 0 |
| `SQLTools/ConnectData/ClientSelection.cpp` | Ajouté |  |  | 41 | 0 |
| `SQLTools/ConnectData/ClientSelection.h` | Ajouté |  |  | 61 | 0 |
| `SQLTools/ConnectData/ConnectData.cpp` | Corrigé ou complété | 270 | 93 % | 185 | 20 |
| `SQLTools/ConnectData/ConnectData.h` | Corrigé ou complété | 152 | 96 % | 52 | 6 |
| `SQLTools/ConnectData/ConnectData2.cpp` | Partiellement réécrit | 126 | 63 % | 3 | 46 |
| `SQLTools/ConnectData/ConnectData3.cpp` | Supprimé | 184 | 0 % | 0 | 184 |
| `SQLTools/ConnectData/ConnectDataXmlStreamer.cpp` | Partiellement réécrit | 119 | 76 % | 111 | 29 |
| `SQLTools/ConnectData/ConnectDataXmlStreamer.h` | Corrigé ou complété | 34 | 97 % | 2 | 1 |
| `SQLTools/ConnectData/ConnectionElements.cpp` | Ajouté |  |  | 44 | 0 |
| `SQLTools/ConnectData/ConnectionElements.h` | Ajouté |  |  | 46 | 0 |
| `SQLTools/ConnectData/ConnectionFolders.cpp` | Ajouté |  |  | 339 | 0 |
| `SQLTools/ConnectData/ConnectionFolders.h` | Ajouté |  |  | 186 | 0 |
| `SQLTools/ConnectData/DpapiCipher.cpp` | Ajouté |  |  | 138 | 0 |
| `SQLTools/ConnectData/DpapiCipher.h` | Ajouté |  |  | 40 | 0 |
| `SQLTools/ConnectData/HubCatalog.cpp` | Ajouté |  |  | 292 | 0 |
| `SQLTools/ConnectData/HubCatalog.h` | Ajouté |  |  | 134 | 0 |
| `SQLTools/ConnectData/HubCatalogEdits.cpp` | Ajouté |  |  | 428 | 0 |
| `SQLTools/ConnectData/HubCatalogEdits.h` | Ajouté |  |  | 118 | 0 |
| `SQLTools/ConnectData/HubProbe.cpp` | Ajouté |  |  | 285 | 0 |
| `SQLTools/ConnectData/HubProbe.h` | Ajouté |  |  | 100 | 0 |
| `SQLTools/ConnectData/LaunchEnvironment.cpp` | Ajouté |  |  | 164 | 0 |
| `SQLTools/ConnectData/LaunchEnvironment.h` | Ajouté |  |  | 67 | 0 |
| `SQLTools/ConnectData/LauncherImport.cpp` | Ajouté |  |  | 124 | 0 |
| `SQLTools/ConnectData/LauncherImport.h` | Ajouté |  |  | 68 | 0 |
| `SQLTools/ConnectData/MasterKeyCipher.cpp` | Ajouté |  |  | 255 | 0 |
| `SQLTools/ConnectData/MasterKeyCipher.h` | Ajouté |  |  | 62 | 0 |
| `SQLTools/ConnectData/PasswordPrompt.cpp` | Ajouté |  |  | 45 | 0 |
| `SQLTools/ConnectData/PasswordPrompt.h` | Ajouté |  |  | 41 | 0 |
| `SQLTools/ConnectData/ProfileReference.cpp` | Ajouté |  |  | 132 | 0 |
| `SQLTools/ConnectData/ProfileReference.h` | Ajouté |  |  | 69 | 0 |
| `SQLTools/ConnectData/ProtectedValue.h` | Ajouté |  |  | 77 | 0 |
| `SQLTools/ConnectData/SecretCipher.h` | Ajouté |  |  | 56 | 0 |
| `SQLTools/ConnectData/SecretKeyring.cpp` | Ajouté |  |  | 119 | 0 |
| `SQLTools/ConnectData/SecretKeyring.h` | Ajouté |  |  | 121 | 0 |
| `SQLTools/Containers/Fastmap.h` | Ajouté |  |  | 189 | 0 |
| `SQLTools/Containers/FixedArray.h` | Ajouté |  |  | 92 | 0 |
| `SQLTools/Containers/NVector.h` | Ajouté |  |  | 125 | 0 |
| `SQLTools/Containers/QuickArray.h` | Ajouté |  |  | 171 | 0 |
| `SQLTools/Controls/ComboHistory.cpp` | Ajouté |  |  | 112 | 0 |
| `SQLTools/Controls/ComboHistory.h` | Ajouté |  |  | 32 | 0 |
| `SQLTools/Controls/CustomShellContextMenu.cpp` | Ajouté |  |  | 362 | 0 |
| `SQLTools/Controls/CustomShellContextMenu.h` | Ajouté |  |  | 40 | 0 |
| `SQLTools/Controls/DirSelectDlg.cpp` | Ajouté |  |  | 150 | 0 |
| `SQLTools/Controls/DirSelectDlg.h` | Ajouté |  |  | 46 | 0 |
| `SQLTools/Controls/DlgDataExt.cpp` | Ajouté |  |  | 168 | 0 |
| `SQLTools/Controls/DlgDataExt.h` | Ajouté |  |  | 30 | 0 |
| `SQLTools/Controls/DockableContainer.cpp` | Ajouté |  |  | 67 | 0 |
| `SQLTools/Controls/DockableContainer.h` | Ajouté |  |  | 54 | 0 |
| `SQLTools/Controls/EditWithSelPos.cpp` | Ajouté |  |  | 87 | 0 |
| `SQLTools/Controls/EditWithSelPos.h` | Ajouté |  |  | 39 | 0 |
| `SQLTools/Controls/ErrorDlg.cpp` | Ajouté |  |  | 188 | 0 |
| `SQLTools/Controls/ErrorDlg.h` | Ajouté |  |  | 46 | 0 |
| `SQLTools/Controls/FakeRClick.cpp` | Ajouté |  |  | 38 | 0 |
| `SQLTools/Controls/FakeRClick.h` | Ajouté |  |  | 31 | 0 |
| `SQLTools/Controls/FileExplorerWnd.cpp` | Ajouté |  |  | 936 | 0 |
| `SQLTools/Controls/FileExplorerWnd.h` | Ajouté |  |  | 121 | 0 |
| `SQLTools/Controls/FileExplorerWnd2.cpp` | Ajouté |  |  | 366 | 0 |
| `SQLTools/Controls/FolderTreeImages.cpp` | Ajouté |  |  | 114 | 0 |
| `SQLTools/Controls/FolderTreeImages.h` | Ajouté |  |  | 54 | 0 |
| `SQLTools/Controls/InputDlg.cpp` | Ajouté |  |  | 43 | 0 |
| `SQLTools/Controls/InputDlg.h` | Ajouté |  |  | 62 | 0 |
| `SQLTools/Controls/LabelWithWaitBar.cpp` | Ajouté |  |  | 172 | 0 |
| `SQLTools/Controls/LabelWithWaitBar.h` | Ajouté |  |  | 70 | 0 |
| `SQLTools/Controls/ListCtrlDataProvider.cpp` | Ajouté |  |  | 463 | 0 |
| `SQLTools/Controls/ListCtrlDataProvider.h` | Ajouté |  |  | 208 | 0 |
| `SQLTools/Controls/ManagedListCtrl.cpp` | Ajouté |  |  | 107 | 0 |
| `SQLTools/Controls/ManagedListCtrl.h` | Ajouté |  |  | 90 | 0 |
| `SQLTools/Controls/ManagedListCtrlFilterDlg.cpp` | Ajouté |  |  | 238 | 0 |
| `SQLTools/Controls/ManagedListCtrlFilterDlg.h` | Ajouté |  |  | 72 | 0 |
| `SQLTools/Controls/ManagedListCtrlFilterDlg.rc` | Ajouté |  |  | 94 | 0 |
| `SQLTools/Controls/ManagedListCtrlFilterDlg.rh` | Ajouté |  |  | 24 | 0 |
| `SQLTools/Controls/ManagedListCtrlFilterDlg-1.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/Controls/OETabCtrl.cpp` | Ajouté |  |  | 395 | 0 |
| `SQLTools/Controls/OETabCtrl.h` | Ajouté |  |  | 59 | 0 |
| `SQLTools/Controls/PropertySheetMem.cpp` | Ajouté |  |  | 922 | 0 |
| `SQLTools/Controls/PropertySheetMem.h` | Ajouté |  |  | 267 | 0 |
| `SQLTools/Controls/PropTreeItemComboOnSelect.cpp` | Ajouté |  |  | 54 | 0 |
| `SQLTools/Controls/PropTreeItemComboOnSelect.h` | Ajouté |  |  | 74 | 0 |
| `SQLTools/Controls/PropTreeItemFolder.cpp` | Ajouté |  |  | 110 | 0 |
| `SQLTools/Controls/PropTreeItemFolder.h` | Ajouté |  |  | 137 | 0 |
| `SQLTools/Controls/PropTreePage.cpp` | Ajouté |  |  | 537 | 0 |
| `SQLTools/Controls/PropTreePage.h` | Ajouté |  |  | 237 | 0 |
| `SQLTools/Controls/PropTreePage.rc` | Ajouté |  |  | 90 | 0 |
| `SQLTools/Controls/PropTreePage.rh` | Ajouté |  |  | 18 | 0 |
| `SQLTools/Controls/PropTreeRows.h` | Ajouté |  |  | 204 | 0 |
| `SQLTools/Controls/PropTreeSearchBar.cpp` | Ajouté |  |  | 1025 | 0 |
| `SQLTools/Controls/PropTreeSearchBar.h` | Ajouté |  |  | 305 | 0 |
| `SQLTools/Controls/RecentFilesListCtrl.cpp` | Ajouté |  |  | 156 | 0 |
| `SQLTools/Controls/RecentFilesListCtrl.h` | Ajouté |  |  | 134 | 0 |
| `SQLTools/Controls/RecentFileWnd.cpp` | Ajouté |  |  | 321 | 0 |
| `SQLTools/Controls/RecentFileWnd.h` | Ajouté |  |  | 53 | 0 |
| `SQLTools/Controls/ScaledImageList.cpp` | Ajouté |  |  | 173 | 0 |
| `SQLTools/Controls/ScaledImageList.h` | Ajouté |  |  | 30 | 0 |
| `SQLTools/Controls/ScreenScale.cpp` | Ajouté |  |  | 33 | 0 |
| `SQLTools/Controls/ScreenScale.h` | Ajouté |  |  | 29 | 0 |
| `SQLTools/Controls/ScrollThumbGeometry.cpp` | Ajouté |  |  | 65 | 0 |
| `SQLTools/Controls/ScrollThumbGeometry.h` | Ajouté |  |  | 52 | 0 |
| `SQLTools/Controls/SimpleDragDataSource.cpp` | Ajouté |  |  | 104 | 0 |
| `SQLTools/Controls/SimpleDragDataSource.h` | Ajouté |  |  | 48 | 0 |
| `SQLTools/Controls/SnippetListWnd.cpp` | Ajouté |  |  | 1826 | 0 |
| `SQLTools/Controls/SnippetListWnd.h` | Ajouté |  |  | 337 | 0 |
| `SQLTools/Controls/VisualAttributes.cpp` | Ajouté |  |  | 205 | 0 |
| `SQLTools/Controls/VisualAttributes.h` | Ajouté |  |  | 185 | 0 |
| `SQLTools/Controls/WorkbookMDIFrame.cpp` | Ajouté |  |  | 581 | 0 |
| `SQLTools/Controls/WorkbookMDIFrame.h` | Ajouté |  |  | 107 | 0 |
| `SQLTools/DatabaseBrowser/CompilationErrorsDlg.cpp` | Ajouté |  |  | 161 | 0 |
| `SQLTools/DatabaseBrowser/CompilationErrorsDlg.h` | Ajouté |  |  | 62 | 0 |
| `SQLTools/DatabaseBrowser/DBBrowserClusterList.cpp` | Corrigé ou complété | 150 | 99 % | 2 | 2 |
| `SQLTools/DatabaseBrowser/DBBrowserClusterList.h` | Corrigé ou complété | 175 | 98 % | 3 | 3 |
| `SQLTools/DatabaseBrowser/DBBrowserCodeList.cpp` | Corrigé ou complété | 243 | 97 % | 6 | 7 |
| `SQLTools/DatabaseBrowser/DBBrowserCodeList.h` | Corrigé ou complété | 242 | 99 % | 3 | 3 |
| `SQLTools/DatabaseBrowser/DBBrowserConstraintList.cpp` | Corrigé ou complété | 349 | 97 % | 11 | 10 |
| `SQLTools/DatabaseBrowser/DBBrowserConstraintList.h` | Corrigé ou complété | 346 | 99 % | 3 | 3 |
| `SQLTools/DatabaseBrowser/DBBrowserDbLinkList.cpp` | Corrigé ou complété | 130 | 96 % | 5 | 5 |
| `SQLTools/DatabaseBrowser/DBBrowserDbLinkList.h` | Corrigé ou complété | 129 | 98 % | 3 | 3 |
| `SQLTools/DatabaseBrowser/DBBrowserGranteeList.cpp` | Corrigé ou complété | 116 | 99 % | 1 | 1 |
| `SQLTools/DatabaseBrowser/DBBrowserGranteeList.h` | Corrigé ou complété | 117 | 97 % | 3 | 3 |
| `SQLTools/DatabaseBrowser/DBBrowserIndexList.cpp` | Corrigé ou complété | 241 | 97 % | 8 | 8 |
| `SQLTools/DatabaseBrowser/DBBrowserIndexList.h` | Corrigé ou complété | 180 | 98 % | 3 | 3 |
| `SQLTools/DatabaseBrowser/DBBrowserInvalidObjectList.cpp` | Corrigé ou complété | 320 | 98 % | 6 | 7 |
| `SQLTools/DatabaseBrowser/DBBrowserInvalidObjectList.h` | Corrigé ou complété | 155 | 98 % | 3 | 3 |
| `SQLTools/DatabaseBrowser/DbBrowserList.cpp` | Corrigé ou complété | 704 | 96 % | 115 | 29 |
| `SQLTools/DatabaseBrowser/DbBrowserList.h` | Corrigé ou complété | 168 | 98 % | 12 | 4 |
| `SQLTools/DatabaseBrowser/DBBrowserRecyclebinList.cpp` | Corrigé ou complété | 476 | 97 % | 13 | 12 |
| `SQLTools/DatabaseBrowser/DBBrowserRecyclebinList.h` | Corrigé ou complété | 181 | 98 % | 3 | 3 |
| `SQLTools/DatabaseBrowser/DBBrowserSequenceList.cpp` | Corrigé ou complété | 147 | 99 % | 2 | 2 |
| `SQLTools/DatabaseBrowser/DBBrowserSequenceList.h` | Corrigé ou complété | 174 | 98 % | 3 | 3 |
| `SQLTools/DatabaseBrowser/DBBrowserSynonymList.cpp` | Corrigé ou complété | 357 | 98 % | 8 | 8 |
| `SQLTools/DatabaseBrowser/DBBrowserSynonymList.h` | Corrigé ou complété | 145 | 98 % | 3 | 3 |
| `SQLTools/DatabaseBrowser/DBBrowserTableList.cpp` | Corrigé ou complété | 545 | 93 % | 36 | 40 |
| `SQLTools/DatabaseBrowser/DBBrowserTableList.h` | Corrigé ou complété | 180 | 98 % | 4 | 4 |
| `SQLTools/DatabaseBrowser/DBBrowserTriggerList.cpp` | Corrigé ou complété | 269 | 97 % | 8 | 8 |
| `SQLTools/DatabaseBrowser/DBBrowserTriggerList.h` | Corrigé ou complété | 174 | 98 % | 3 | 3 |
| `SQLTools/DatabaseBrowser/DBBrowserTypeList.cpp` | Corrigé ou complété | 262 | 97 % | 6 | 7 |
| `SQLTools/DatabaseBrowser/DBBrowserTypeList.h` | Corrigé ou complété | 194 | 98 % | 3 | 3 |
| `SQLTools/DatabaseBrowser/DBBrowserViewList.cpp` | Corrigé ou complété | 285 | 95 % | 14 | 13 |
| `SQLTools/DatabaseBrowser/DBBrowserViewList.h` | Corrigé ou complété | 142 | 98 % | 3 | 3 |
| `SQLTools/DatabaseBrowser/DbSourceWnd.cpp` | Corrigé ou complété | 1069 | 98 % | 21 | 20 |
| `SQLTools/DatabaseBrowser/DbSourceWnd.h` | Corrigé ou complété | 136 | 98 % | 3 | 3 |
| `SQLTools/DatabaseBrowser/DeleteTableDataDlg.cpp` | Supprimé | 75 | 0 % | 0 | 75 |
| `SQLTools/DatabaseBrowser/DeleteTableDataDlg.h` | Supprimé | 46 | 0 % | 0 | 46 |
| `SQLTools/DatabaseBrowser/FindObjectsTask.cpp` | Corrigé ou complété | 44 | 98 % | 1 | 1 |
| `SQLTools/DatabaseBrowser/ObjectTree_Builder.h` | Corrigé ou complété | 959 | 100 % | 2 | 2 |
| `SQLTools/DatabaseBrowser/ObjectTree_Builder_1.cpp` | Corrigé ou complété | 1058 | 99 % | 10 | 10 |
| `SQLTools/DatabaseBrowser/ObjectTree_Builder_2.cpp` | Corrigé ou complété | 1858 | 99 % | 21 | 20 |
| `SQLTools/DatabaseBrowser/ObjectTree_Builder_3.cpp` | Corrigé ou complété | 282 | 93 % | 20 | 20 |
| `SQLTools/DatabaseBrowser/ObjectViewerWnd.cpp` | Corrigé ou complété | 462 | 98 % | 10 | 11 |
| `SQLTools/DatabaseBrowser/TreeViewer.cpp` | Corrigé ou complété | 1855 | 98 % | 36 | 31 |
| `SQLTools/Diagram/DiagramReportTask.cpp` | Ajouté |  |  | 129 | 0 |
| `SQLTools/Diagram/DiagramReportTask.h` | Ajouté |  |  | 36 | 0 |
| `SQLTools/Diagram/DiagramReportWriter.cpp` | Ajouté |  |  | 246 | 0 |
| `SQLTools/Diagram/DiagramReportWriter.h` | Ajouté |  |  | 46 | 0 |
| `SQLTools/Diagram/SchemaDiagram.cpp` | Ajouté |  |  | 281 | 0 |
| `SQLTools/Diagram/SchemaDiagram.h` | Ajouté |  |  | 106 | 0 |
| `SQLTools/Dialogs/AboutDlg.cpp` | Corrigé ou complété | 134 | 96 % | 12 | 6 |
| `SQLTools/Dialogs/AdministrationPageTree.cpp` | Ajouté |  |  | 122 | 0 |
| `SQLTools/Dialogs/AdministrationPageTree.h` | Ajouté |  |  | 51 | 0 |
| `SQLTools/Dialogs/ConnectDlg.cpp` | Corrigé ou complété | 1163 | 94 % | 182 | 65 |
| `SQLTools/Dialogs/ConnectDlg.h` | Corrigé ou complété | 185 | 96 % | 33 | 8 |
| `SQLTools/Dialogs/ConnectFolderTree.cpp` | Ajouté |  |  | 73 | 0 |
| `SQLTools/Dialogs/ConnectFolderTree.h` | Ajouté |  |  | 49 | 0 |
| `SQLTools/Dialogs/ConnectSettingsDlg.cpp` | Corrigé ou complété | 74 | 99 % | 1 | 1 |
| `SQLTools/Dialogs/DDLPageTree.cpp` | Corrigé ou complété | 307 | 99 % | 3 | 3 |
| `SQLTools/Dialogs/DDLPageTree.h` | Corrigé ou complété | 81 | 98 % | 2 | 2 |
| `SQLTools/Dialogs/GridPageTree.cpp` | Corrigé ou complété | 973 | 94 % | 58 | 60 |
| `SQLTools/Dialogs/GridPageTree.h` | Corrigé ou complété | 138 | 98 % | 3 | 3 |
| `SQLTools/Dialogs/ObjectViewerPageTree.cpp` | Corrigé ou complété | 275 | 98 % | 5 | 5 |
| `SQLTools/Dialogs/ObjectViewerPageTree.h` | Corrigé ou complété | 73 | 97 % | 2 | 2 |
| `SQLTools/Dialogs/PropAutocompletePageTree.cpp` | Corrigé ou complété | 181 | 98 % | 4 | 4 |
| `SQLTools/Dialogs/PropAutocompletePageTree.h` | Corrigé ou complété | 64 | 97 % | 2 | 2 |
| `SQLTools/Dialogs/PropServerScriptPageTree.cpp` | Corrigé ou complété | 477 | 97 % | 14 | 13 |
| `SQLTools/Dialogs/PropServerScriptPageTree.h` | Corrigé ou complété | 91 | 98 % | 2 | 2 |
| `SQLTools/Dialogs/SchemaList.cpp` | Corrigé ou complété | 207 | 98 % | 4 | 4 |
| `SQLTools/ExtractSchema/ExtractDDLSettings.cpp` | Ajouté |  |  | 73 | 0 |
| `SQLTools/ExtractSchema/ExtractDDLSettings.h` | Ajouté |  |  | 83 | 0 |
| `SQLTools/ExtractSchema/ExtractDDLSettingsXmlStreamer.cpp` | Ajouté |  |  | 73 | 0 |
| `SQLTools/ExtractSchema/ExtractDDLSettingsXmlStreamer.h` | Ajouté |  |  | 46 | 0 |
| `SQLTools/ExtractSchema/ExtractSchemaDlg.cpp` | Ajouté |  |  | 178 | 0 |
| `SQLTools/ExtractSchema/ExtractSchemaDlg.h` | Ajouté |  |  | 50 | 0 |
| `SQLTools/ExtractSchema/ExtractSchemaFilterPage.cpp` | Ajouté |  |  | 50 | 0 |
| `SQLTools/ExtractSchema/ExtractSchemaFilterPage.h` | Ajouté |  |  | 37 | 0 |
| `SQLTools/ExtractSchema/ExtractSchemaMainPage.cpp` | Ajouté |  |  | 291 | 0 |
| `SQLTools/ExtractSchema/ExtractSchemaMainPage.h` | Ajouté |  |  | 70 | 0 |
| `SQLTools/ExtractSchema/ExtractSchemaOptionPage.cpp` | Ajouté |  |  | 86 | 0 |
| `SQLTools/ExtractSchema/ExtractSchemaOptionPage.h` | Ajouté |  |  | 44 | 0 |
| `SQLTools/ExtractSchema/ExtractSchemaPipeline.cpp` | Ajouté |  |  | 522 | 0 |
| `SQLTools/ExtractSchema/ExtractSchemaWriter.cpp` | Ajouté |  |  | 349 | 0 |
| `SQLTools/ExtractSchema/ExtractSchemaWriter.h` | Ajouté |  |  | 181 | 0 |
| `SQLTools/Grep/GrepDlg.cpp` | Ajouté |  |  | 577 | 0 |
| `SQLTools/Grep/GrepDlg.h` | Ajouté |  |  | 85 | 0 |
| `SQLTools/Grep/GrepImplementation.h` | Ajouté |  |  | 502 | 0 |
| `SQLTools/Grep/GrepImplementationInMemory.h` | Ajouté |  |  | 109 | 0 |
| `SQLTools/Grep/GrepThread.cpp` | Ajouté |  |  | 211 | 0 |
| `SQLTools/Grep/GrepThread.h` | Ajouté |  |  | 65 | 0 |
| `SQLTools/Grep/GrepView.cpp` | Ajouté |  |  | 430 | 0 |
| `SQLTools/Grep/GrepView.h` | Ajouté |  |  | 95 | 0 |
| `SQLTools/HealthCheck/AccountStatusCheck.cpp` | Ajouté |  |  | 95 | 0 |
| `SQLTools/HealthCheck/AccountStatusCheck.h` | Ajouté |  |  | 49 | 0 |
| `SQLTools/HealthCheck/CheckRunner.cpp` | Ajouté |  |  | 93 | 0 |
| `SQLTools/HealthCheck/CheckRunner.h` | Ajouté |  |  | 65 | 0 |
| `SQLTools/HealthCheck/DatabaseIdentity.cpp` | Ajouté |  |  | 60 | 0 |
| `SQLTools/HealthCheck/DatabaseIdentity.h` | Ajouté |  |  | 31 | 0 |
| `SQLTools/HealthCheck/Finding.h` | Ajouté |  |  | 82 | 0 |
| `SQLTools/HealthCheck/HealthReportTask.cpp` | Ajouté |  |  | 108 | 0 |
| `SQLTools/HealthCheck/HealthReportTask.h` | Ajouté |  |  | 34 | 0 |
| `SQLTools/HealthCheck/HealthReportWriter.cpp` | Ajouté |  |  | 373 | 0 |
| `SQLTools/HealthCheck/HealthReportWriter.h` | Ajouté |  |  | 58 | 0 |
| `SQLTools/HealthCheck/InvalidObjectsCheck.cpp` | Ajouté |  |  | 94 | 0 |
| `SQLTools/HealthCheck/InvalidObjectsCheck.h` | Ajouté |  |  | 49 | 0 |
| `SQLTools/HealthCheck/NameMasker.cpp` | Ajouté |  |  | 55 | 0 |
| `SQLTools/HealthCheck/NameMasker.h` | Ajouté |  |  | 46 | 0 |
| `SQLTools/HealthCheck/QuickChecks.cpp` | Ajouté |  |  | 44 | 0 |
| `SQLTools/HealthCheck/QuickChecks.h` | Ajouté |  |  | 34 | 0 |
| `SQLTools/HealthCheck/ReportDocument.cpp` | Ajouté |  |  | 250 | 0 |
| `SQLTools/HealthCheck/ReportDocument.h` | Ajouté |  |  | 70 | 0 |
| `SQLTools/HealthCheck/ReportLocation.cpp` | Ajouté |  |  | 90 | 0 |
| `SQLTools/HealthCheck/ReportLocation.h` | Ajouté |  |  | 40 | 0 |
| `SQLTools/HealthCheck/ScriptTitleWriter.cpp` | Ajouté |  |  | 42 | 0 |
| `SQLTools/HealthCheck/ScriptTitleWriter.h` | Ajouté |  |  | 33 | 0 |
| `SQLTools/HealthCheck/TablespaceUsageCheck.cpp` | Ajouté |  |  | 88 | 0 |
| `SQLTools/HealthCheck/TablespaceUsageCheck.h` | Ajouté |  |  | 50 | 0 |
| `SQLTools/HealthCheck/Thresholds.h` | Ajouté |  |  | 69 | 0 |
| `SQLTools/HealthCheck/UnusableIndexesCheck.cpp` | Ajouté |  |  | 105 | 0 |
| `SQLTools/HealthCheck/UnusableIndexesCheck.h` | Ajouté |  |  | 49 | 0 |
| `SQLTools/HealthCheck/UserSchemaFilter.cpp` | Ajouté |  |  | 35 | 0 |
| `SQLTools/HealthCheck/UserSchemaFilter.h` | Ajouté |  |  | 33 | 0 |
| `SQLTools/Help/about.htm` | Corrigé ou complété | 53 | 91 % | 12 | 5 |
| `SQLTools/Help/autocomplete.htm` | Corrigé ou complété | 204 | 94 % | 13 | 13 |
| `SQLTools/Help/autosave.htm` | Corrigé ou complété | 29 | 93 % | 2 | 2 |
| `SQLTools/Help/code_outline.htm` | Corrigé ou complété | 176 | 99 % | 1 | 1 |
| `SQLTools/Help/command_line.htm` | Corrigé ou complété | 30 | 90 % | 5 | 3 |
| `SQLTools/Help/connect_dialog.htm` | Corrigé ou complété | 90 | 99 % | 1 | 1 |
| `SQLTools/Help/connect_dialog_settings.htm` | Partiellement réécrit | 59 | 90 % | 8 | 6 |
| `SQLTools/Help/datagrid.htm` | Corrigé ou complété | 227 | 100 % | 10 | 1 |
| `SQLTools/Help/editor_features.htm` | Corrigé ou complété | 808 | 100 % | 1 | 1 |
| `SQLTools/Help/HTMLDefines.h` | Corrigé ou complété | 800 | 99 % | 18 | 8 |
| `SQLTools/Help/hub.htm` | Ajouté |  |  | 101 | 0 |
| `SQLTools/Help/Images/sqlt-launcher.jpg` | Supprimé |  |  | 0 | 0 |
| `SQLTools/Help/Images/sqlt-launcher_editor.jpg` | Supprimé |  |  | 0 | 0 |
| `SQLTools/Help/init_setup.htm` | Partiellement réécrit | 81 | 85 % | 23 | 12 |
| `SQLTools/Help/init_setup_x64.htm` | Partiellement réécrit | 80 | 85 % | 23 | 12 |
| `SQLTools/Help/internal_settings.htm` | Corrigé ou complété | 61 | 97 % | 2 | 2 |
| `SQLTools/Help/launcher.htm` | Supprimé | 90 | 0 % | 0 | 90 |
| `SQLTools/Help/license.htm` | Corrigé ou complété | 495 | 100 % | 1 | 1 |
| `SQLTools/Help/menu_file.htm` | Corrigé ou complété | 122 | 99 % | 1 | 1 |
| `SQLTools/Help/object_viewer.htm` | Corrigé ou complété | 175 | 97 % | 5 | 5 |
| `SQLTools/Help/objects_list.htm` | Corrigé ou complété | 110 | 98 % | 2 | 2 |
| `SQLTools/Help/oracle_instant_client.htm` | Partiellement réécrit | 28 | 89 % | 3 | 3 |
| `SQLTools/Help/regular_expressions.htm` | Corrigé ou complété | 291 | 99 % | 3 | 3 |
| `SQLTools/Help/script_commands.htm` | Corrigé ou complété | 521 | 99 % | 3 | 3 |
| `SQLTools/Help/snippets_pane.htm` | Corrigé ou complété | 337 | 99 % | 3 | 3 |
| `SQLTools/Help/sqltools.hhc` | Corrigé ou complété | 126 | 98 % | 3 | 3 |
| `SQLTools/Help/sqltools.hhp` | Corrigé ou complété | 237 | 99 % | 2 | 2 |
| `SQLTools/Help/sqltools_help.html` | Corrigé ou complété | 62 | 94 % | 4 | 4 |
| `SQLTools/Help/templates.htm` | Corrigé ou complété | 311 | 98 % | 5 | 5 |
| `SQLTools/Help/whatsnew18.htm` | Corrigé ou complété | 33 | 97 % | 1 | 1 |
| `SQLTools/Help/working_with_svn.htm` | Corrigé ou complété | 26 | 92 % | 2 | 2 |
| `SQLTools/Markdown/MarkdownPage.cpp` | Ajouté |  |  | 134 | 0 |
| `SQLTools/Markdown/MarkdownPage.h` | Ajouté |  |  | 41 | 0 |
| `SQLTools/Markdown/MarkdownPreviewWnd.cpp` | Ajouté |  |  | 762 | 0 |
| `SQLTools/Markdown/MarkdownPreviewWnd.h` | Ajouté |  |  | 139 | 0 |
| `SQLTools/Markdown/PreviewTabPlacement.cpp` | Ajouté |  |  | 36 | 0 |
| `SQLTools/Markdown/PreviewTabPlacement.h` | Ajouté |  |  | 35 | 0 |
| `SQLTools/MetaDictionary/Config.h` | Supprimé | 4 | 0 % | 0 | 4 |
| `SQLTools/MetaDictionary/DdlText.cpp` | Ajouté |  |  | 272 | 0 |
| `SQLTools/MetaDictionary/DdlText.h` | Ajouté |  |  | 77 | 0 |
| `SQLTools/MetaDictionary/DictionarySession.cpp` | Ajouté |  |  | 50 | 0 |
| `SQLTools/MetaDictionary/DictionarySession.h` | Ajouté |  |  | 145 | 0 |
| `SQLTools/MetaDictionary/Loader.cpp` | Largement réécrit | 371 | 25 % | 267 | 279 |
| `SQLTools/MetaDictionary/Loader.h` | Largement réécrit | 140 | 29 % | 97 | 99 |
| `SQLTools/MetaDictionary/Loader_Cluster.cpp` | Largement réécrit | 280 | 40 % | 136 | 167 |
| `SQLTools/MetaDictionary/Loader_Constraint.cpp` | Partiellement réécrit | 361 | 50 % | 187 | 179 |
| `SQLTools/MetaDictionary/Loader_DBLink.cpp` | Partiellement réécrit | 91 | 55 % | 35 | 41 |
| `SQLTools/MetaDictionary/Loader_Grant.cpp` | Largement réécrit | 158 | 42 % | 87 | 91 |
| `SQLTools/MetaDictionary/Loader_Index.cpp` | Largement réécrit | 967 | 39 % | 501 | 586 |
| `SQLTools/MetaDictionary/Loader_PLSCode.cpp` | Largement réécrit | 243 | 36 % | 170 | 156 |
| `SQLTools/MetaDictionary/Loader_Sequence.cpp` | Partiellement réécrit | 178 | 52 % | 81 | 86 |
| `SQLTools/MetaDictionary/Loader_Snapshot.cpp` | Supprimé | 122 | 0 % | 0 | 122 |
| `SQLTools/MetaDictionary/Loader_SnapshotLog.cpp` | Largement réécrit | 122 | 48 % | 62 | 64 |
| `SQLTools/MetaDictionary/Loader_Synonym.cpp` | Partiellement réécrit | 80 | 54 % | 30 | 37 |
| `SQLTools/MetaDictionary/Loader_Table.cpp` | Largement réécrit | 1057 | 37 % | 574 | 662 |
| `SQLTools/MetaDictionary/Loader_Trigger.cpp` | Largement réécrit | 185 | 34 % | 122 | 122 |
| `SQLTools/MetaDictionary/Loader_View.cpp` | Largement réécrit | 202 | 39 % | 101 | 123 |
| `SQLTools/MetaDictionary/LongTextReader.h` | Ajouté |  |  | 67 | 0 |
| `SQLTools/MetaDictionary/MetaCluster.cpp` | Ajouté |  |  | 120 | 0 |
| `SQLTools/MetaDictionary/MetaCluster.h` | Ajouté |  |  | 64 | 0 |
| `SQLTools/MetaDictionary/MetaColumn.cpp` | Ajouté |  |  | 97 | 0 |
| `SQLTools/MetaDictionary/MetaColumn.h` | Ajouté |  |  | 68 | 0 |
| `SQLTools/MetaDictionary/MetaConstraint.cpp` | Ajouté |  |  | 259 | 0 |
| `SQLTools/MetaDictionary/MetaConstraint.h` | Ajouté |  |  | 73 | 0 |
| `SQLTools/MetaDictionary/MetaDictionary.cpp` | Largement réécrit | 616 | 9 % | 92 | 561 |
| `SQLTools/MetaDictionary/MetaDictionary.h` | Largement réécrit | 429 | 13 % | 288 | 372 |
| `SQLTools/MetaDictionary/MetaGrant.cpp` | Ajouté |  |  | 181 | 0 |
| `SQLTools/MetaDictionary/MetaGrant.h` | Ajouté |  |  | 103 | 0 |
| `SQLTools/MetaDictionary/MetaIndex.cpp` | Ajouté |  |  | 411 | 0 |
| `SQLTools/MetaDictionary/MetaIndex.h` | Ajouté |  |  | 135 | 0 |
| `SQLTools/MetaDictionary/MetaObjects.cpp` | Supprimé | 3219 | 0 % | 0 | 3219 |
| `SQLTools/MetaDictionary/MetaObjects.h` | Largement réécrit | 953 | 3 % | 17 | 927 |
| `SQLTools/MetaDictionary/MetaPlsCode.cpp` | Ajouté |  |  | 173 | 0 |
| `SQLTools/MetaDictionary/MetaPlsCode.h` | Ajouté |  |  | 112 | 0 |
| `SQLTools/MetaDictionary/MetaSequence.cpp` | Ajouté |  |  | 120 | 0 |
| `SQLTools/MetaDictionary/MetaSequence.h` | Ajouté |  |  | 57 | 0 |
| `SQLTools/MetaDictionary/MetaSettings.cpp` | Ajouté |  |  | 131 | 0 |
| `SQLTools/MetaDictionary/MetaSettings.h` | Largement réécrit | 82 | 39 % | 58 | 50 |
| `SQLTools/MetaDictionary/MetaSnapshotLog.cpp` | Ajouté |  |  | 57 | 0 |
| `SQLTools/MetaDictionary/MetaSnapshotLog.h` | Ajouté |  |  | 40 | 0 |
| `SQLTools/MetaDictionary/MetaStorage.cpp` | Ajouté |  |  | 297 | 0 |
| `SQLTools/MetaDictionary/MetaStorage.h` | Ajouté |  |  | 229 | 0 |
| `SQLTools/MetaDictionary/MetaSynonym.cpp` | Ajouté |  |  | 123 | 0 |
| `SQLTools/MetaDictionary/MetaSynonym.h` | Ajouté |  |  | 61 | 0 |
| `SQLTools/MetaDictionary/MetaTable.cpp` | Ajouté |  |  | 625 | 0 |
| `SQLTools/MetaDictionary/MetaTable.h` | Ajouté |  |  | 127 | 0 |
| `SQLTools/MetaDictionary/MetaTrigger.cpp` | Ajouté |  |  | 257 | 0 |
| `SQLTools/MetaDictionary/MetaTrigger.h` | Ajouté |  |  | 60 | 0 |
| `SQLTools/MetaDictionary/MetaView.cpp` | Ajouté |  |  | 214 | 0 |
| `SQLTools/MetaDictionary/MetaView.h` | Ajouté |  |  | 65 | 0 |
| `SQLTools/MetaDictionary/OciDictionarySession.cpp` | Ajouté |  |  | 121 | 0 |
| `SQLTools/MetaDictionary/OciDictionarySession.h` | Ajouté |  |  | 50 | 0 |
| `SQLTools/MetaDictionary/PartitionReader.cpp` | Ajouté |  |  | 126 | 0 |
| `SQLTools/MetaDictionary/PartitionReader.h` | Ajouté |  |  | 90 | 0 |
| `SQLTools/MetaDictionary/TextOutput.cpp` | Largement réécrit | 536 | 28 % | 195 | 384 |
| `SQLTools/MetaDictionary/TextOutput.h` | Largement réécrit | 211 | 26 % | 88 | 157 |
| `SQLTools/MetaDictionary/VersionedColumns.h` | Ajouté |  |  | 49 | 0 |
| `SQLTools/OCI8/ACursor.cpp` | Corrigé ou complété | 306 | 99 % | 15 | 3 |
| `SQLTools/OCI8/ACursor.h` | Corrigé ou complété | 173 | 97 % | 17 | 5 |
| `SQLTools/OCI8/BCursor.cpp` | Corrigé ou complété | 218 | 100 % | 1 | 1 |
| `SQLTools/OCI8/Connect.cpp` | Corrigé ou complété | 1080 | 98 % | 125 | 25 |
| `SQLTools/OCI8/Connect.h` | Corrigé ou complété | 352 | 93 % | 9 | 24 |
| `SQLTools/OCI8/Conversions.cpp` | Supprimé | 91 | 0 % | 0 | 91 |
| `SQLTools/OCI8/Conversions.h` | Supprimé | 50 | 0 % | 0 | 50 |
| `SQLTools/OCI8/Datatypes.cpp` | Corrigé ou complété | 2367 | 96 % | 142 | 101 |
| `SQLTools/OCI8/Datatypes.h` | Corrigé ou complété | 745 | 97 % | 31 | 24 |
| `SQLTools/OCI8/default_oci_handler.cpp` | Corrigé ou complété | 76 | 93 % | 5 | 5 |
| `SQLTools/OCI8/ServerVersion.h` | Ajouté |  |  | 45 | 0 |
| `SQLTools/OCI8/Statement.cpp` | Corrigé ou complété | 323 | 99 % | 2 | 2 |
| `SQLTools/OpenEditor/BlockMode.h` | Ajouté |  |  | 34 | 0 |
| `SQLTools/OpenEditor/CodeFragmentAligner.cpp` | Ajouté |  |  | 78 | 0 |
| `SQLTools/OpenEditor/CodeFragmentAligner.h` | Ajouté |  |  | 46 | 0 |
| `SQLTools/OpenEditor/CodeOutlineWnd.cpp` | Corrigé ou complété | 1001 | 98 % | 23 | 22 |
| `SQLTools/OpenEditor/CodeOutlineWnd.h` | Corrigé ou complété | 106 | 98 % | 6 | 2 |
| `SQLTools/OpenEditor/DelimitersMap.cpp` | Ajouté |  |  | 61 | 0 |
| `SQLTools/OpenEditor/DelimitersMap.h` | Ajouté |  |  | 48 | 0 |
| `SQLTools/OpenEditor/EditContextBase.h` | Ajouté |  |  | 43 | 0 |
| `SQLTools/OpenEditor/FavoritesList.cpp` | Corrigé ou complété | 256 | 96 % | 9 | 9 |
| `SQLTools/OpenEditor/IndentType.h` | Ajouté |  |  | 36 | 0 |
| `SQLTools/OpenEditor/LineId.h` | Ajouté |  |  | 43 | 0 |
| `SQLTools/OpenEditor/LineSorter.cpp` | Ajouté |  |  | 135 | 0 |
| `SQLTools/OpenEditor/LineSorter.h` | Ajouté |  |  | 72 | 0 |
| `SQLTools/OpenEditor/LineSplitter.cpp` | Ajouté |  |  | 45 | 0 |
| `SQLTools/OpenEditor/LineSplitter.h` | Ajouté |  |  | 48 | 0 |
| `SQLTools/OpenEditor/LineStatusMap.h` | Ajouté |  |  | 127 | 0 |
| `SQLTools/OpenEditor/LineTokenizer.cpp` | Ajouté |  |  | 157 | 0 |
| `SQLTools/OpenEditor/LineTokenizer.h` | Ajouté |  |  | 71 | 0 |
| `SQLTools/OpenEditor/LineTransforms.cpp` | Ajouté |  |  | 158 | 0 |
| `SQLTools/OpenEditor/LineTransforms.h` | Ajouté |  |  | 50 | 0 |
| `SQLTools/OpenEditor/MultilineQuotesScanner.cpp` | Ajouté |  |  | 576 | 0 |
| `SQLTools/OpenEditor/MultilineQuotesScanner.h` | Ajouté |  |  | 192 | 0 |
| `SQLTools/OpenEditor/OEAutocompleteCtrl.cpp` | Corrigé ou complété | 711 | 97 % | 28 | 24 |
| `SQLTools/OpenEditor/OEAutocompleteCtrl.h` | Corrigé ou complété | 75 | 100 % | 1 | 0 |
| `SQLTools/OpenEditor/OEBackupPageTree.cpp` | Corrigé ou complété | 529 | 94 % | 34 | 34 |
| `SQLTools/OpenEditor/OEBackupPageTree.h` | Corrigé ou complété | 157 | 92 % | 12 | 12 |
| `SQLTools/OpenEditor/OEBlockPageTree.cpp` | Partiellement réécrit | 211 | 90 % | 22 | 22 |
| `SQLTools/OpenEditor/OEBlockPageTree.h` | Corrigé ou complété | 128 | 94 % | 8 | 8 |
| `SQLTools/OpenEditor/OEClassPageTree.cpp` | Partiellement réécrit | 454 | 89 % | 49 | 49 |
| `SQLTools/OpenEditor/OEClassPageTree.h` | Corrigé ou complété | 183 | 92 % | 14 | 14 |
| `SQLTools/OpenEditor/OECommonLanguageSupport.cpp` | Supprimé | 360 | 0 % | 0 | 360 |
| `SQLTools/OpenEditor/OECommonLanguageSupport.h` | Supprimé | 55 | 0 % | 0 | 55 |
| `SQLTools/OpenEditor/OEContext.h` | Partiellement réécrit | 727 | 51 % | 387 | 354 |
| `SQLTools/OpenEditor/OEContext_1.cpp` | Partiellement réécrit | 210 | 53 % | 74 | 98 |
| `SQLTools/OpenEditor/OEContext_2.cpp` | Largement réécrit | 743 | 29 % | 304 | 528 |
| `SQLTools/OpenEditor/OEContext_3.cpp` | Supprimé | 2274 | 0 % | 0 | 2274 |
| `SQLTools/OpenEditor/OEContext_4.cpp` | Largement réécrit | 255 | 24 % | 40 | 194 |
| `SQLTools/OpenEditor/OEContext_5.cpp` | Largement réécrit | 557 | 34 % | 170 | 370 |
| `SQLTools/OpenEditor/OEContextBlocks.cpp` | Ajouté |  |  | 394 | 0 |
| `SQLTools/OpenEditor/OEContextBulk.cpp` | Ajouté |  |  | 461 | 0 |
| `SQLTools/OpenEditor/OEContextColumns.cpp` | Ajouté |  |  | 306 | 0 |
| `SQLTools/OpenEditor/OEContextIndent.cpp` | Ajouté |  |  | 447 | 0 |
| `SQLTools/OpenEditor/OEContextSelection.cpp` | Ajouté |  |  | 194 | 0 |
| `SQLTools/OpenEditor/OEContextTyping.cpp` | Ajouté |  |  | 244 | 0 |
| `SQLTools/OpenEditor/OEDocManager.cpp` | Corrigé ou complété | 623 | 95 % | 29 | 29 |
| `SQLTools/OpenEditor/OEDocManager.h` | Corrigé ou complété | 113 | 96 % | 4 | 4 |
| `SQLTools/OpenEditor/OEDocument.cpp` | Corrigé ou complété | 2389 | 94 % | 186 | 147 |
| `SQLTools/OpenEditor/OEDocument.h` | Corrigé ou complété | 422 | 93 % | 31 | 30 |
| `SQLTools/OpenEditor/OEEditingPageTree.cpp` | Corrigé ou complété | 299 | 91 % | 28 | 28 |
| `SQLTools/OpenEditor/OEEditingPageTree.h` | Corrigé ou complété | 88 | 93 % | 6 | 6 |
| `SQLTools/OpenEditor/OEFileExplorerPageTree.cpp` | Ajouté |  |  | 388 | 0 |
| `SQLTools/OpenEditor/OEFileExplorerPageTree.h` | Ajouté |  |  | 149 | 0 |
| `SQLTools/OpenEditor/OEFileManagerPageTree.cpp` | Supprimé | 388 | 0 % | 0 | 388 |
| `SQLTools/OpenEditor/OEFileManagerPageTree.h` | Supprimé | 149 | 0 % | 0 | 149 |
| `SQLTools/OpenEditor/OEFilesWorkspacePageTree.cpp` | Corrigé ou complété | 309 | 92 % | 25 | 25 |
| `SQLTools/OpenEditor/OEFilesWorkspacePageTree.h` | Corrigé ou complété | 143 | 95 % | 7 | 7 |
| `SQLTools/OpenEditor/OEFindReplaceDlg.cpp` | Corrigé ou complété | 1888 | 98 % | 34 | 34 |
| `SQLTools/OpenEditor/OEFindReplaceDlg.h` | Corrigé ou complété | 236 | 99 % | 7 | 2 |
| `SQLTools/OpenEditor/OEFolding.cpp` | Corrigé ou complété | 2481 | 100 % | 6 | 6 |
| `SQLTools/OpenEditor/OEFolding.h` | Corrigé ou complété | 592 | 99 % | 5 | 4 |
| `SQLTools/OpenEditor/OEGeneralPageTree.cpp` | Corrigé ou complété | 533 | 91 % | 108 | 47 |
| `SQLTools/OpenEditor/OEGeneralPageTree.h` | Corrigé ou complété | 153 | 93 % | 22 | 10 |
| `SQLTools/OpenEditor/OEHelpers.h` | Supprimé | 864 | 0 % | 0 | 864 |
| `SQLTools/OpenEditor/OEHelpers_1.cpp` | Supprimé | 199 | 0 % | 0 | 199 |
| `SQLTools/OpenEditor/OEHelpers_2.cpp` | Supprimé | 522 | 0 % | 0 | 522 |
| `SQLTools/OpenEditor/OEHelpers_3.cpp` | Supprimé | 631 | 0 % | 0 | 631 |
| `SQLTools/OpenEditor/OEHighlighter.cpp` | Corrigé ou complété | 615 | 94 % | 33 | 39 |
| `SQLTools/OpenEditor/OEHighlighter.h` | Corrigé ou complété | 341 | 94 % | 25 | 22 |
| `SQLTools/OpenEditor/OEHighlighter_1.cpp` | Corrigé ou complété | 353 | 96 % | 16 | 15 |
| `SQLTools/OpenEditor/OEHighlighter_2.cpp` | Corrigé ou complété | 171 | 96 % | 7 | 7 |
| `SQLTools/OpenEditor/OEInsertNumberDlg.cpp` | Corrigé ou complété | 62 | 98 % | 1 | 1 |
| `SQLTools/OpenEditor/OELanguage.h` | Corrigé ou complété | 175 | 97 % | 7 | 5 |
| `SQLTools/OpenEditor/OELanguageManager.cpp` | Supprimé | 74 | 0 % | 0 | 74 |
| `SQLTools/OpenEditor/OELanguageManager.h` | Supprimé | 60 | 0 % | 0 | 60 |
| `SQLTools/OpenEditor/OELanguageSupport.h` | Corrigé ou complété | 150 | 98 % | 4 | 3 |
| `SQLTools/OpenEditor/OELanguageSupportFactory.cpp` | Ajouté |  |  | 69 | 0 |
| `SQLTools/OpenEditor/OELanguageSupportFactory.h` | Ajouté |  |  | 64 | 0 |
| `SQLTools/OpenEditor/OELanguageXmlStreamer.cpp` | Corrigé ou complété | 511 | 96 % | 18 | 19 |
| `SQLTools/OpenEditor/OENewFileDlg.cpp` | Corrigé ou complété | 190 | 95 % | 10 | 10 |
| `SQLTools/OpenEditor/OENewFileDlg.h` | Corrigé ou complété | 49 | 98 % | 1 | 1 |
| `SQLTools/OpenEditor/OEPairMatchLanguageSupport.cpp` | Ajouté |  |  | 348 | 0 |
| `SQLTools/OpenEditor/OEPairMatchLanguageSupport.h` | Ajouté |  |  | 55 | 0 |
| `SQLTools/OpenEditor/OEPlsSqlFormatter.h` | Corrigé ou complété | 850 | 99 % | 11 | 11 |
| `SQLTools/OpenEditor/OEPlsSqlFormatterBlocks.cpp` | Corrigé ou complété | 438 | 100 % | 1 | 1 |
| `SQLTools/OpenEditor/OEPlsSqlFormatterCommon.cpp` | Supprimé | 764 | 0 % | 0 | 764 |
| `SQLTools/OpenEditor/OEPlsSqlFormatterCommon.h` | Supprimé | 1527 | 0 % | 0 | 1527 |
| `SQLTools/OpenEditor/OEPlsSqlFormatterDecls.cpp` | Corrigé ou complété | 1533 | 100 % | 2 | 1 |
| `SQLTools/OpenEditor/OEPlsSqlFormatterDecls.h` | Corrigé ou complété | 164 | 99 % | 1 | 1 |
| `SQLTools/OpenEditor/OEPlsSqlFormatterExpr.h` | Corrigé ou complété | 185 | 98 % | 3 | 3 |
| `SQLTools/OpenEditor/OEPlsSqlFormatterSqlSide.cpp` | Corrigé ou complété | 4592 | 100 % | 3 | 2 |
| `SQLTools/OpenEditor/OEPlsSqlFormatterStmts.cpp` | Corrigé ou complété | 4250 | 100 % | 4 | 4 |
| `SQLTools/OpenEditor/OEPlsSqlFormatterStmts.h` | Corrigé ou complété | 52 | 98 % | 1 | 1 |
| `SQLTools/OpenEditor/OEPlsSqlFormatterTree.cpp` | Corrigé ou complété | 2146 | 100 % | 1 | 1 |
| `SQLTools/OpenEditor/OEPlsSqlFormatterUnits.h` | Corrigé ou complété | 59 | 98 % | 1 | 1 |
| `SQLTools/OpenEditor/OEPlsSqlFormatWriter.cpp` | Ajouté |  |  | 764 | 0 |
| `SQLTools/OpenEditor/OEPlsSqlFormatWriter.h` | Ajouté |  |  | 1527 | 0 |
| `SQLTools/OpenEditor/OEPlsSqlOutlinePageTree.cpp` | Partiellement réécrit | 153 | 90 % | 16 | 16 |
| `SQLTools/OpenEditor/OEPlsSqlOutlinePageTree.h` | Partiellement réécrit | 57 | 89 % | 6 | 6 |
| `SQLTools/OpenEditor/OEPlsSqlParser.cpp` | Corrigé ou complété | 606 | 98 % | 14 | 14 |
| `SQLTools/OpenEditor/OEPlsSqlParser.h` | Corrigé ou complété | 52 | 90 % | 5 | 5 |
| `SQLTools/OpenEditor/OEPlsSqlSupport.cpp` | Corrigé ou complété | 514 | 98 % | 11 | 11 |
| `SQLTools/OpenEditor/OEPlsSqlSupport.h` | Corrigé ou complété | 216 | 99 % | 3 | 3 |
| `SQLTools/OpenEditor/OEPlsSqlSyntax.cpp` | Corrigé ou complété | 1895 | 98 % | 33 | 33 |
| `SQLTools/OpenEditor/OEPlsSqlSyntax.h` | Corrigé ou complété | 288 | 98 % | 11 | 5 |
| `SQLTools/OpenEditor/OEPlsSqlSyntaxImpl.cpp` | Corrigé ou complété | 1787 | 100 % | 3 | 4 |
| `SQLTools/OpenEditor/OEPlsSqlSyntaxImpl.h` | Corrigé ou complété | 795 | 97 % | 26 | 26 |
| `SQLTools/OpenEditor/OEPlsSqlSyntaxImpl.inl` | Corrigé ou complété | 323 | 98 % | 8 | 7 |
| `SQLTools/OpenEditor/OEPlsSqlSyntaxImpl2.cpp` | Corrigé ou complété | 345 | 99 % | 2 | 3 |
| `SQLTools/OpenEditor/OEPlsSqlSyntaxImpl2.h` | Corrigé ou complété | 47 | 96 % | 2 | 2 |
| `SQLTools/OpenEditor/OEPrintPageSetup.cpp` | Corrigé ou complété | 121 | 94 % | 7 | 7 |
| `SQLTools/OpenEditor/OEPrintPageSetup.h` | Corrigé ou complété | 64 | 95 % | 3 | 3 |
| `SQLTools/OpenEditor/OEPropPage.cpp` | Partiellement réécrit | 192 | 89 % | 21 | 21 |
| `SQLTools/OpenEditor/OEPropPage.h` | Corrigé ou complété | 71 | 96 % | 3 | 3 |
| `SQLTools/OpenEditor/OEPropTreePageHelpers.h` | Supprimé | 51 | 0 % | 0 | 51 |
| `SQLTools/OpenEditor/OESettings.cpp` | Largement réécrit | 616 | 23 % | 455 | 474 |
| `SQLTools/OpenEditor/OESettings.h` | Largement réécrit | 671 | 15 % | 579 | 570 |
| `SQLTools/OpenEditor/OESettingsXmlStreamer.cpp` | Corrigé ou complété | 458 | 93 % | 34 | 34 |
| `SQLTools/OpenEditor/OESettingsXmlStreamer.h` | Corrigé ou complété | 60 | 93 % | 4 | 4 |
| `SQLTools/OpenEditor/OESmartIndent.cpp` | Corrigé ou complété | 652 | 99 % | 19 | 7 |
| `SQLTools/OpenEditor/OESmartIndent.h` | Corrigé ou complété | 79 | 95 % | 10 | 4 |
| `SQLTools/OpenEditor/OESnippetsWnd.cpp` | Corrigé ou complété | 1120 | 98 % | 26 | 26 |
| `SQLTools/OpenEditor/OESnippetsWnd.h` | Corrigé ou complété | 168 | 96 % | 6 | 6 |
| `SQLTools/OpenEditor/OESortDlg.cpp` | Corrigé ou complété | 72 | 99 % | 1 | 1 |
| `SQLTools/OpenEditor/OESplitLinesDlg.cpp` | Corrigé ou complété | 128 | 98 % | 1 | 2 |
| `SQLTools/OpenEditor/OESqlFormatPageTree.cpp` | Partiellement réécrit | 405 | 87 % | 53 | 53 |
| `SQLTools/OpenEditor/OESqlFormatPageTree.h` | Corrigé ou complété | 89 | 93 % | 6 | 6 |
| `SQLTools/OpenEditor/OEStorage.cpp` | Largement réécrit | 1583 | 14 % | 239 | 1363 |
| `SQLTools/OpenEditor/OEStorage.h` | Largement réécrit | 580 | 25 % | 241 | 437 |
| `SQLTools/OpenEditor/OEStorageBookmarks.cpp` | Ajouté |  |  | 209 | 0 |
| `SQLTools/OpenEditor/OEStorageEdit.cpp` | Ajouté |  |  | 566 | 0 |
| `SQLTools/OpenEditor/OEStorageText.cpp` | Ajouté |  |  | 334 | 0 |
| `SQLTools/OpenEditor/OETemplates.cpp` | Corrigé ou complété | 244 | 100 % | 17 | 1 |
| `SQLTools/OpenEditor/OETemplates.h` | Corrigé ou complété | 196 | 96 % | 8 | 7 |
| `SQLTools/OpenEditor/OETemplatesDlg.cpp` | Corrigé ou complété | 302 | 98 % | 6 | 6 |
| `SQLTools/OpenEditor/OETemplatesDlg.h` | Corrigé ou complété | 78 | 96 % | 3 | 3 |
| `SQLTools/OpenEditor/OETemplatesPage.cpp` | Corrigé ou complété | 318 | 96 % | 13 | 13 |
| `SQLTools/OpenEditor/OETemplatesPage.h` | Corrigé ou complété | 152 | 96 % | 6 | 6 |
| `SQLTools/OpenEditor/OETemplateXmlStreamer.cpp` | Corrigé ou complété | 299 | 94 % | 19 | 19 |
| `SQLTools/OpenEditor/OETemplateXmlStreamer.h` | Corrigé ou complété | 47 | 94 % | 3 | 3 |
| `SQLTools/OpenEditor/OEUndo.cpp` | Largement réécrit | 749 | 38 % | 410 | 468 |
| `SQLTools/OpenEditor/OEUndo.h` | Largement réécrit | 477 | 29 % | 226 | 340 |
| `SQLTools/OpenEditor/OEView.h` | Corrigé ou complété | 903 | 99 % | 8 | 5 |
| `SQLTools/OpenEditor/OEView_1.cpp` | Corrigé ou complété | 5138 | 97 % | 144 | 129 |
| `SQLTools/OpenEditor/OEView_2.cpp` | Corrigé ou complété | 1848 | 96 % | 78 | 70 |
| `SQLTools/OpenEditor/OEView_3.cpp` | Corrigé ou complété | 1035 | 99 % | 7 | 7 |
| `SQLTools/OpenEditor/OEView_4.cpp` | Corrigé ou complété | 475 | 95 % | 23 | 23 |
| `SQLTools/OpenEditor/OEView_5.cpp` | Corrigé ou complété | 820 | 98 % | 23 | 19 |
| `SQLTools/OpenEditor/OEView_6.cpp` | Corrigé ou complété | 427 | 94 % | 30 | 27 |
| `SQLTools/OpenEditor/OEView_7.cpp` | Corrigé ou complété | 959 | 97 % | 31 | 27 |
| `SQLTools/OpenEditor/OEViewPaintAccessories.cpp` | Corrigé ou complété | 276 | 99 % | 20 | 4 |
| `SQLTools/OpenEditor/OEViewPaintAccessories.h` | Corrigé ou complété | 109 | 99 % | 13 | 1 |
| `SQLTools/OpenEditor/OEWorkspaceManager.cpp` | Supprimé | 1813 | 0 % | 0 | 1813 |
| `SQLTools/OpenEditor/OEWorkspaceManager.h` | Supprimé | 107 | 0 % | 0 | 107 |
| `SQLTools/OpenEditor/OEWorkspaceStore.cpp` | Ajouté |  |  | 1812 | 0 |
| `SQLTools/OpenEditor/OEWorkspaceStore.h` | Ajouté |  |  | 107 | 0 |
| `SQLTools/OpenEditor/OpenEditorInc.rc` | Corrigé ou complété | 1298 | 94 % | 26 | 76 |
| `SQLTools/OpenEditor/OpenEditorInc.rh` | Corrigé ou complété | 585 | 97 % | 4 | 15 |
| `SQLTools/OpenEditor/OutlineProducts.h` | Ajouté |  |  | 225 | 0 |
| `SQLTools/OpenEditor/Position.h` | Ajouté |  |  | 41 | 0 |
| `SQLTools/OpenEditor/RandomBookmark.h` | Ajouté |  |  | 109 | 0 |
| `SQLTools/OpenEditor/RecentFileList.cpp` | Corrigé ou complété | 952 | 97 % | 25 | 29 |
| `SQLTools/OpenEditor/res/code_outline.bmp` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/OpenEditor/res/code_outline_mono.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/OpenEditor/res/code_outline_strong.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/OpenEditor/Searcher.cpp` | Ajouté |  |  | 582 | 0 |
| `SQLTools/OpenEditor/Searcher.h` | Ajouté |  |  | 160 | 0 |
| `SQLTools/OpenEditor/SequenceId.h` | Ajouté |  |  | 79 | 0 |
| `SQLTools/OpenEditor/Square.h` | Ajouté |  |  | 77 | 0 |
| `SQLTools/OpenEditor/StorageString.h` | Ajouté |  |  | 81 | 0 |
| `SQLTools/OpenEditor/TabColumns.cpp` | Ajouté |  |  | 194 | 0 |
| `SQLTools/OpenEditor/TabColumns.h` | Ajouté |  |  | 82 | 0 |
| `SQLTools/OpenEditor/VisualAttributesPageTree.cpp` | Corrigé ou complété | 1193 | 97 % | 39 | 39 |
| `SQLTools/OpenEditor/VisualAttributesPageTree.h` | Corrigé ou complété | 290 | 94 % | 17 | 18 |
| `SQLTools/OpenEditor/WordBounds.cpp` | Ajouté |  |  | 169 | 0 |
| `SQLTools/OpenEditor/WordBounds.h` | Ajouté |  |  | 80 | 0 |
| `SQLTools/OpenGrid/AGridController.h` | Ajouté |  |  | 175 | 0 |
| `SQLTools/OpenGrid/AGridManager.h` | Supprimé | 175 | 0 % | 0 | 175 |
| `SQLTools/OpenGrid/AGridSource.cpp` | Partiellement réécrit | 156 | 87 % | 21 | 21 |
| `SQLTools/OpenGrid/AGridSource.h` | Corrigé ou complété | 199 | 95 % | 14 | 10 |
| `SQLTools/OpenGrid/CalcLines.h` | Partiellement réécrit | 53 | 62 % | 41 | 20 |
| `SQLTools/OpenGrid/GridController.h` | Ajouté |  |  | 735 | 0 |
| `SQLTools/OpenGrid/GridControllerEdit.cpp` | Ajouté |  |  | 501 | 0 |
| `SQLTools/OpenGrid/GridControllerHitTest.cpp` | Ajouté |  |  | 107 | 0 |
| `SQLTools/OpenGrid/GridControllerNav.cpp` | Ajouté |  |  | 513 | 0 |
| `SQLTools/OpenGrid/GridControllerPaint.cpp` | Ajouté |  |  | 529 | 0 |
| `SQLTools/OpenGrid/GridControllerResize.cpp` | Ajouté |  |  | 208 | 0 |
| `SQLTools/OpenGrid/GridControllerRuler.cpp` | Ajouté |  |  | 665 | 0 |
| `SQLTools/OpenGrid/GridManager.h` | Supprimé | 731 | 0 % | 0 | 731 |
| `SQLTools/OpenGrid/GridManagerEdit.cpp` | Supprimé | 497 | 0 % | 0 | 497 |
| `SQLTools/OpenGrid/GridManagerHitTest.cpp` | Supprimé | 107 | 0 % | 0 | 107 |
| `SQLTools/OpenGrid/GridManagerNav.cpp` | Supprimé | 513 | 0 % | 0 | 513 |
| `SQLTools/OpenGrid/GridManagerPaint.cpp` | Supprimé | 505 | 0 % | 0 | 505 |
| `SQLTools/OpenGrid/GridManagerResize.cpp` | Supprimé | 208 | 0 % | 0 | 208 |
| `SQLTools/OpenGrid/GridManagerRuler.cpp` | Supprimé | 664 | 0 % | 0 | 664 |
| `SQLTools/OpenGrid/GridRowIdEdit.cpp` | Largement réécrit | 476 | 50 % | 510 | 239 |
| `SQLTools/OpenGrid/GridRowIdEdit.h` | Partiellement réécrit | 90 | 83 % | 36 | 15 |
| `SQLTools/OpenGrid/GridSourceBase.cpp` | Corrigé ou complété | 1201 | 96 % | 53 | 45 |
| `SQLTools/OpenGrid/GridSourceBase.h` | Corrigé ou complété | 401 | 97 % | 12 | 12 |
| `SQLTools/OpenGrid/GridSourceExport.cpp` | Corrigé ou complété | 1501 | 96 % | 120 | 55 |
| `SQLTools/OpenGrid/GridSourceExportXlsx.cpp` | Corrigé ou complété | 499 | 98 % | 12 | 12 |
| `SQLTools/OpenGrid/GridTextFormat.h` | Corrigé ou complété | 37 | 97 % | 3 | 1 |
| `SQLTools/OpenGrid/GridView.cpp` | Corrigé ou complété | 1803 | 93 % | 144 | 127 |
| `SQLTools/OpenGrid/GridView.h` | Corrigé ou complété | 339 | 94 % | 26 | 22 |
| `SQLTools/OpenGrid/GridViewPaintAccessories.cpp` | Corrigé ou complété | 69 | 99 % | 1 | 1 |
| `SQLTools/OpenGrid/GridViewPaintAccessories.h` | Corrigé ou complété | 47 | 96 % | 2 | 2 |
| `SQLTools/OpenGrid/GridWnd.cpp` | Corrigé ou complété | 1469 | 94 % | 103 | 91 |
| `SQLTools/OpenGrid/GridWnd.h` | Corrigé ou complété | 271 | 92 % | 22 | 21 |
| `SQLTools/OpenGrid/OciGridView.cpp` | Partiellement réécrit | 663 | 88 % | 86 | 79 |
| `SQLTools/OpenGrid/OciGridView.h` | Corrigé ou complété | 102 | 99 % | 4 | 1 |
| `SQLTools/OpenGrid/OciSource.cpp` | Corrigé ou complété | 1823 | 97 % | 118 | 60 |
| `SQLTools/OpenGrid/OciSource.h` | Corrigé ou complété | 244 | 99 % | 10 | 2 |
| `SQLTools/OpenGrid/PopupViewer.cpp` | Corrigé ou complété | 660 | 99 % | 24 | 9 |
| `SQLTools/OpenGrid/PopupViewer.h` | Corrigé ou complété | 107 | 99 % | 2 | 1 |
| `SQLTools/OpenGrid/StringTable.cpp` | Largement réécrit | 123 | 42 % | 62 | 71 |
| `SQLTools/OpenGrid/StringTable.h` | Largement réécrit | 107 | 39 % | 57 | 65 |
| `SQLTools/OpenGrid/ValueTable.cpp` | Partiellement réécrit | 691 | 58 % | 247 | 293 |
| `SQLTools/OpenGrid/ValueTable.h` | Partiellement réécrit | 251 | 61 % | 117 | 98 |
| `SQLTools/OpenGrid/XlsxCellMap.cpp` | Largement réécrit | 291 | 38 % | 172 | 179 |
| `SQLTools/OpenGrid/XlsxCellMap.h` | Partiellement réécrit | 92 | 59 % | 32 | 38 |
| `SQLTools/OracleClient.props` | Ajouté |  |  | 19 | 0 |
| `SQLTools/Platform/ActivityLog.cpp` | Ajouté |  |  | 282 | 0 |
| `SQLTools/Platform/ActivityLog.h` | Ajouté |  |  | 144 | 0 |
| `SQLTools/Platform/ActivityLogFolder.cpp` | Ajouté |  |  | 200 | 0 |
| `SQLTools/Platform/ActivityLogFolder.h` | Ajouté |  |  | 42 | 0 |
| `SQLTools/Platform/AppGlobal.cpp` | Ajouté |  |  | 92 | 0 |
| `SQLTools/Platform/AppGlobal.h` | Ajouté |  |  | 46 | 0 |
| `SQLTools/Platform/ClipboardTransfer.cpp` | Ajouté |  |  | 152 | 0 |
| `SQLTools/Platform/ClipboardTransfer.h` | Ajouté |  |  | 40 | 0 |
| `SQLTools/Platform/clock64.cpp` | Ajouté |  |  | 36 | 0 |
| `SQLTools/Platform/clock64.h` | Ajouté |  |  | 24 | 0 |
| `SQLTools/Platform/ConfigFilesLocator.cpp` | Ajouté |  |  | 249 | 0 |
| `SQLTools/Platform/ConfigFilesLocator.h` | Ajouté |  |  | 61 | 0 |
| `SQLTools/Platform/ExceptionHandling.cpp` | Ajouté |  |  | 374 | 0 |
| `SQLTools/Platform/ExceptionHandling.h` | Ajouté |  |  | 157 | 0 |
| `SQLTools/Platform/FileSystemAccess.cpp` | Ajouté |  |  | 287 | 0 |
| `SQLTools/Platform/FileSystemAccess.h` | Ajouté |  |  | 46 | 0 |
| `SQLTools/Platform/GlobalMutex.cpp` | Ajouté |  |  | 38 | 0 |
| `SQLTools/Platform/GlobalMutex.h` | Ajouté |  |  | 25 | 0 |
| `SQLTools/Platform/GUICommandDictionary.cpp` | Ajouté |  |  | 657 | 0 |
| `SQLTools/Platform/GUICommandDictionary.h` | Ajouté |  |  | 61 | 0 |
| `SQLTools/Platform/MemoryMappedFile.cpp` | Ajouté |  |  | 162 | 0 |
| `SQLTools/Platform/MemoryMappedFile.h` | Ajouté |  |  | 65 | 0 |
| `SQLTools/Platform/OsException.cpp` | Ajouté |  |  | 77 | 0 |
| `SQLTools/Platform/OsException.h` | Ajouté |  |  | 39 | 0 |
| `SQLTools/Platform/OsInfo.cpp` | Ajouté |  |  | 209 | 0 |
| `SQLTools/Platform/OsInfo.h` | Ajouté |  |  | 29 | 0 |
| `SQLTools/Platform/Properties.h` | Ajouté |  |  | 186 | 0 |
| `SQLTools/Platform/SEException.cpp` | Ajouté |  |  | 101 | 0 |
| `SQLTools/Platform/SEException.h` | Ajouté |  |  | 37 | 0 |
| `SQLTools/Platform/StackTracer.cpp` | Ajouté |  |  | 193 | 0 |
| `SQLTools/Platform/StackTracer.h` | Ajouté |  |  | 31 | 0 |
| `SQLTools/Platform/TempFileTracker.cpp` | Ajouté |  |  | 93 | 0 |
| `SQLTools/Platform/TempFileTracker.h` | Ajouté |  |  | 38 | 0 |
| `SQLTools/Platform/XmlDocumentFile.cpp` | Ajouté |  |  | 53 | 0 |
| `SQLTools/Platform/XmlDocumentFile.h` | Ajouté |  |  | 26 | 0 |
| `SQLTools/Platform/XmlStreamerBase.cpp` | Ajouté |  |  | 219 | 0 |
| `SQLTools/Platform/XmlStreamerBase.h` | Ajouté |  |  | 105 | 0 |
| `SQLTools/PlsSql/PlSqlIdentifier.h` | Ajouté |  |  | 70 | 0 |
| `SQLTools/PlsSql/PlSqlParser.h` | Ajouté |  |  | 351 | 0 |
| `SQLTools/PlsSql/PlSqlParserEx.cpp` | Ajouté |  |  | 800 | 0 |
| `SQLTools/PlsSql/PlSqlParserEx.h` | Ajouté |  |  | 118 | 0 |
| `SQLTools/PropTreeCtrl/PropTreeCtrl.cpp` | Corrigé ou complété | 65 | 97 % | 2 | 2 |
| `SQLTools/PropTreeCtrl/PropTreeCtrl2.cpp` | Partiellement réécrit | 127 | 87 % | 17 | 17 |
| `SQLTools/ReportScope/ReportScope.cpp` | Ajouté |  |  | 367 | 0 |
| `SQLTools/ReportScope/ReportScope.h` | Ajouté |  |  | 130 | 0 |
| `SQLTools/ReportScope/ReportScopeDlg.cpp` | Ajouté |  |  | 506 | 0 |
| `SQLTools/ReportScope/ReportScopeDlg.h` | Ajouté |  |  | 35 | 0 |
| `SQLTools/ReportScope/ScopePreview.cpp` | Ajouté |  |  | 165 | 0 |
| `SQLTools/ReportScope/ScopePreview.h` | Ajouté |  |  | 63 | 0 |
| `SQLTools/ReportScope/ScopeTarget.cpp` | Ajouté |  |  | 224 | 0 |
| `SQLTools/ReportScope/ScopeTarget.h` | Ajouté |  |  | 70 | 0 |
| `SQLTools/res/as_list_btn.ico` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/as_list_btn_mono.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/as_list_btn_strong.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/as_report_btn.ico` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/as_report_btn_mono.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/as_report_btn_strong.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/BookletToolbar.bmp` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/BookletToolbar24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/BookletToolbarMono.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/BookletToolbarMono24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/BookletToolbarStrong.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/BookletToolbarStrong24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/CodeOutline.ico` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/CodeOutlineMono.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/CodeOutlineStrong.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/connect.bmp` | Supprimé |  |  | 0 | 0 |
| `SQLTools/res/ConnectToolbar.bmp` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/ConnectToolbar24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/ConnectToolbarMono.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/ConnectToolbarMono24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/ConnectToolbarStrong.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/ConnectToolbarStrong24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/db_obj_list.bmp` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/db_obj_list_mono.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/db_obj_list_strong.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/db_obj_state_list.bmp` | Supprimé |  |  | 0 | 0 |
| `SQLTools/res/db_obj_state_list_v2.bmp` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/db_obj_state_list_v2_mono.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/db_obj_state_list_v2_strong.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/FileToolbar.bmp` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/FileToolbar24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/FileToolbarMono.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/FileToolbarMono24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/FileToolbarStrong.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/FileToolbarStrong24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/filter.ico` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/filter_mono.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/filter_strong.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/find_files_list.bmp` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/find_files_list_mono.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/find_files_list_strong.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/FindInFiles.ico` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/FindInFilesMono.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/FindInFilesStrong.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/FluentSystemIcons-LICENSE.txt` | Ajouté |  |  | 25 | 0 |
| `SQLTools/res/GridPopupToolbar.bmp` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/GridPopupToolbar24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/GridPopupToolbarMono.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/GridPopupToolbarMono24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/GridPopupToolbarStrong.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/GridPopupToolbarStrong24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/InstallSQLTools14.ico` | Supprimé |  |  | 0 | 0 |
| `SQLTools/res/Invalid_btn.ico` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/Invalid_btn_mono.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/Invalid_btn_strong.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/ObjectList.ico` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/ObjectListMono.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/ObjectListStrong.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/ObjectViewer.ico` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/ObjectViewerMono.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/ObjectViewerStrong.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/OpenFiles.ico` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/OpenFilesMono.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/OpenFilesStrong.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/pane_list.bmp` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/pane_list_mono.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/pane_list_strong.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/properties.ico` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/properties_mono.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/properties_strong.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/refresh.ico` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/refresh_mono.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/refresh_strong.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/settings.ico` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/settings_mono.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/settings_strong.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/Snippets.ico` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/SnippetsMono.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/SnippetsStrong.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/sql_gen_list.bmp` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/sql_gen_list_mono.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/sql_gen_list_strong.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/SQLane.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/SQLane128.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/SqlToolbar.bmp` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/SqlToolbar24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/SqlToolbarMono.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/SqlToolbarMono24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/SqlToolbarStrong.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/SqlToolbarStrong24.bmp` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/sqltools.manifest` | Corrigé ou complété | 37 | 97 % | 11 | 1 |
| `SQLTools/res/SQLTools256s.bmp` | Supprimé |  |  | 0 | 0 |
| `SQLTools/res/SQLToolsMainFrame.ico` | Supprimé |  |  | 0 | 0 |
| `SQLTools/res/Uninstall.ico` | Supprimé |  |  | 0 | 0 |
| `SQLTools/res/UninstallSQLTools14.ico` | Supprimé |  |  | 0 | 0 |
| `SQLTools/res/valid_btn.ico` | Binaire ou UTF-16, non mesuré |  |  | 0 | 0 |
| `SQLTools/res/valid_btn_mono.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/valid_btn_strong.ico` | Ajouté |  |  | 0 | 0 |
| `SQLTools/res/VersionInfo.rc` | Partiellement réécrit | 39 | 87 % | 5 | 5 |
| `SQLTools/resource1.h` | Corrigé ou complété | 566 | 95 % | 107 | 27 |
| `SQLTools/SchemaTools/CompilationErrors.cpp` | Ajouté |  |  | 109 | 0 |
| `SQLTools/SchemaTools/CompilationErrors.h` | Ajouté |  |  | 66 | 0 |
| `SQLTools/SchemaTools/ForeignKeyIndexScriptTask.cpp` | Ajouté |  |  | 80 | 0 |
| `SQLTools/SchemaTools/ForeignKeyIndexScriptTask.h` | Ajouté |  |  | 30 | 0 |
| `SQLTools/SchemaTools/ForeignKeyIndexScriptWriter.cpp` | Ajouté |  |  | 84 | 0 |
| `SQLTools/SchemaTools/ForeignKeyIndexScriptWriter.h` | Ajouté |  |  | 35 | 0 |
| `SQLTools/SchemaTools/InvalidObjects.cpp` | Ajouté |  |  | 225 | 0 |
| `SQLTools/SchemaTools/InvalidObjects.h` | Ajouté |  |  | 71 | 0 |
| `SQLTools/SchemaTools/RecompileScriptTask.cpp` | Ajouté |  |  | 79 | 0 |
| `SQLTools/SchemaTools/RecompileScriptTask.h` | Ajouté |  |  | 31 | 0 |
| `SQLTools/SchemaTools/UnindexedForeignKeys.cpp` | Ajouté |  |  | 161 | 0 |
| `SQLTools/SchemaTools/UnindexedForeignKeys.h` | Ajouté |  |  | 56 | 0 |
| `SQLTools/SessionTools/BlockingSessions.cpp` | Ajouté |  |  | 227 | 0 |
| `SQLTools/SessionTools/BlockingSessions.h` | Ajouté |  |  | 60 | 0 |
| `SQLTools/SessionTools/SessionFormatter.cpp` | Ajouté |  |  | 75 | 0 |
| `SQLTools/SessionTools/SessionFormatter.h` | Ajouté |  |  | 40 | 0 |
| `SQLTools/SessionTools/SessionScriptTasks.cpp` | Ajouté |  |  | 100 | 0 |
| `SQLTools/SessionTools/SessionScriptTasks.h` | Ajouté |  |  | 31 | 0 |
| `SQLTools/SessionTools/UserSessions.cpp` | Ajouté |  |  | 155 | 0 |
| `SQLTools/SessionTools/UserSessions.h` | Ajouté |  |  | 62 | 0 |
| `SQLTools/Settings/SQLToolsSettings.cpp` | Corrigé ou complété | 212 | 100 % | 8 | 0 |
| `SQLTools/Settings/SQLToolsSettings.h` | Corrigé ou complété | 209 | 99 % | 21 | 3 |
| `SQLTools/Settings/SQLToolsSettingsXmlStreamer.cpp` | Corrigé ou complété | 163 | 99 % | 2 | 2 |
| `SQLTools/Settings/SQLToolsSettingsXmlStreamer.h` | Corrigé ou complété | 46 | 98 % | 1 | 1 |
| `SQLTools/SpaceTools/ReclaimableSpace.cpp` | Ajouté |  |  | 258 | 0 |
| `SQLTools/SpaceTools/ReclaimableSpace.h` | Ajouté |  |  | 126 | 0 |
| `SQLTools/SpaceTools/ReclaimScriptTask.cpp` | Ajouté |  |  | 97 | 0 |
| `SQLTools/SpaceTools/ReclaimScriptTask.h` | Ajouté |  |  | 31 | 0 |
| `SQLTools/SpaceTools/ReclaimScriptWriter.cpp` | Ajouté |  |  | 190 | 0 |
| `SQLTools/SpaceTools/ReclaimScriptWriter.h` | Ajouté |  |  | 35 | 0 |
| `SQLTools/SpaceTools/SpaceUsage.cpp` | Ajouté |  |  | 172 | 0 |
| `SQLTools/SpaceTools/SpaceUsage.h` | Ajouté |  |  | 86 | 0 |
| `SQLTools/SpaceTools/SpaceUsageReportTask.cpp` | Ajouté |  |  | 86 | 0 |
| `SQLTools/SpaceTools/SpaceUsageReportTask.h` | Ajouté |  |  | 34 | 0 |
| `SQLTools/SpaceTools/SpaceUsageReportWriter.cpp` | Ajouté |  |  | 185 | 0 |
| `SQLTools/SpaceTools/SpaceUsageReportWriter.h` | Ajouté |  |  | 34 | 0 |
| `SQLTools/SpaceTools/TablespaceScript.cpp` | Ajouté |  |  | 318 | 0 |
| `SQLTools/SpaceTools/TablespaceScript.h` | Ajouté |  |  | 73 | 0 |
| `SQLTools/SpaceTools/TablespaceScriptTask.cpp` | Ajouté |  |  | 79 | 0 |
| `SQLTools/SpaceTools/TablespaceScriptTask.h` | Ajouté |  |  | 31 | 0 |
| `SQLTools/SQLTools.rc` | Corrigé ou complété | 1648 | 92 % | 345 | 129 |
| `SQLTools/SQLTools.reg` | Partiellement réécrit | 17 | 88 % | 2 | 2 |
| `SQLTools/SQLTools.sln` | Corrigé ou complété | 30 | 100 % | 10 | 0 |
| `SQLTools/SQLTools.vcxproj` | Partiellement réécrit | 1738 | 86 % | 941 | 245 |
| `SQLTools/SQLTools.vcxproj.filters` | Partiellement réécrit | 2643 | 86 % | 1067 | 363 |
| `SQLTools/SqlToolsProxy/SqlToolsProxy.cpp` | Corrigé ou complété | 517 | 100 % | 1 | 1 |
| `SQLTools/SqlToolsProxy/SqlToolsProxy.vcxproj` | Corrigé ou complété | 241 | 98 % | 4 | 4 |
| `SQLTools/SqlValues/DisplayFormatting.cpp` | Ajouté |  |  | 151 | 0 |
| `SQLTools/SqlValues/DisplayFormatting.h` | Ajouté |  |  | 41 | 0 |
| `SQLTools/SqlValues/SqlArena.cpp` | Ajouté |  |  | 178 | 0 |
| `SQLTools/SqlValues/SqlArena.h` | Ajouté |  |  | 101 | 0 |
| `SQLTools/SqlValues/SqlFormat.cpp` | Ajouté |  |  | 1172 | 0 |
| `SQLTools/SqlValues/SqlFormat.h` | Ajouté |  |  | 148 | 0 |
| `SQLTools/SqlValues/SqlNumber.cpp` | Ajouté |  |  | 275 | 0 |
| `SQLTools/SqlValues/SqlNumber.h` | Ajouté |  |  | 62 | 0 |
| `SQLTools/SqlValues/SqlValue.cpp` | Ajouté |  |  | 565 | 0 |
| `SQLTools/SqlValues/SqlValue.h` | Ajouté |  |  | 216 | 0 |
| `SQLTools/SqlValues/TimeZoneOffsetParser.cpp` | Ajouté |  |  | 77 | 0 |
| `SQLTools/SqlValues/TimeZoneOffsetParser.h` | Ajouté |  |  | 42 | 0 |
| `SQLTools/SqlValues/ValueDict.cpp` | Ajouté |  |  | 296 | 0 |
| `SQLTools/SqlValues/ValueDict.h` | Ajouté |  |  | 123 | 0 |
| `SQLTools/SQLWorksheet/2PaneSplitter.cpp` | Corrigé ou complété | 216 | 100 % | 22 | 0 |
| `SQLTools/SQLWorksheet/2PaneSplitter.h` | Corrigé ou complété | 75 | 100 % | 3 | 0 |
| `SQLTools/SQLWorksheet/AutocompleteTemplate.cpp` | Corrigé ou complété | 457 | 100 % | 2 | 2 |
| `SQLTools/SQLWorksheet/BindGridView.cpp` | Partiellement réécrit | 99 | 90 % | 10 | 10 |
| `SQLTools/SQLWorksheet/BindGridView.h` | Corrigé ou complété | 53 | 98 % | 1 | 1 |
| `SQLTools/SQLWorksheet/BindParser.cpp` | Supprimé | 218 | 0 % | 0 | 218 |
| `SQLTools/SQLWorksheet/BindParser.h` | Supprimé | 35 | 0 % | 0 | 35 |
| `SQLTools/SQLWorksheet/BindSource.cpp` | Corrigé ou complété | 225 | 99 % | 2 | 2 |
| `SQLTools/SQLWorksheet/BindSource.h` | Corrigé ou complété | 69 | 99 % | 0 | 1 |
| `SQLTools/SQLWorksheet/Booklet.cpp` | Corrigé ou complété | 525 | 100 % | 23 | 2 |
| `SQLTools/SQLWorksheet/Booklet.h` | Corrigé ou complété | 91 | 100 % | 2 | 0 |
| `SQLTools/SQLWorksheet/CommandParser.cpp` | Largement réécrit | 753 | 27 % | 515 | 552 |
| `SQLTools/SQLWorksheet/CommandParser.h` | Largement réécrit | 151 | 38 % | 127 | 93 |
| `SQLTools/SQLWorksheet/CommandPerformerImpl.cpp` | Corrigé ou complété | 541 | 97 % | 39 | 14 |
| `SQLTools/SQLWorksheet/CommandPerformerImpl.h` | Corrigé ou complété | 167 | 98 % | 3 | 3 |
| `SQLTools/SQLWorksheet/DocumentProxy.cpp` | Corrigé ou complété | 669 | 99 % | 35 | 8 |
| `SQLTools/SQLWorksheet/DocumentProxy.h` | Corrigé ou complété | 73 | 100 % | 1 | 0 |
| `SQLTools/SQLWorksheet/ErrorLoader.cpp` | Corrigé ou complété | 172 | 100 % | 8 | 0 |
| `SQLTools/SQLWorksheet/ExecuteTask.cpp` | Corrigé ou complété | 175 | 94 % | 25 | 10 |
| `SQLTools/SQLWorksheet/ExplainPlanMarkdown.cpp` | Ajouté |  |  | 81 | 0 |
| `SQLTools/SQLWorksheet/ExplainPlanMarkdown.h` | Ajouté |  |  | 53 | 0 |
| `SQLTools/SQLWorksheet/ExplainPlanSource.cpp` | Corrigé ou complété | 472 | 94 % | 93 | 30 |
| `SQLTools/SQLWorksheet/ExplainPlanSource.h` | Corrigé ou complété | 131 | 98 % | 5 | 2 |
| `SQLTools/SQLWorksheet/ExplainPlanView2.cpp` | Partiellement réécrit | 283 | 86 % | 47 | 40 |
| `SQLTools/SQLWorksheet/HistoryFileManager.cpp` | Supprimé | 526 | 0 % | 0 | 526 |
| `SQLTools/SQLWorksheet/HistoryFileManager.h` | Supprimé | 62 | 0 % | 0 | 62 |
| `SQLTools/SQLWorksheet/HistoryFileStore.cpp` | Ajouté |  |  | 528 | 0 |
| `SQLTools/SQLWorksheet/HistoryFileStore.h` | Ajouté |  |  | 62 | 0 |
| `SQLTools/SQLWorksheet/HistorySource.cpp` | Corrigé ou complété | 138 | 97 % | 5 | 4 |
| `SQLTools/SQLWorksheet/HistorySource.h` | Corrigé ou complété | 61 | 98 % | 1 | 1 |
| `SQLTools/SQLWorksheet/HistoryView.cpp` | Partiellement réécrit | 116 | 87 % | 14 | 15 |
| `SQLTools/SQLWorksheet/OutputView.cpp` | Corrigé ou complété | 391 | 93 % | 29 | 27 |
| `SQLTools/SQLWorksheet/OutputView.h` | Corrigé ou complété | 105 | 98 % | 3 | 2 |
| `SQLTools/SQLWorksheet/PlSqlAnalyser.cpp` | Largement réécrit | 414 | 24 % | 359 | 316 |
| `SQLTools/SQLWorksheet/PlSqlAnalyser.h` | Largement réécrit | 73 | 41 % | 94 | 43 |
| `SQLTools/SQLWorksheet/PlsSqlParser.cpp` | Largement réécrit | 317 | 29 % | 194 | 226 |
| `SQLTools/SQLWorksheet/PlsSqlParser.h` | Partiellement réécrit | 312 | 79 % | 92 | 67 |
| `SQLTools/SQLWorksheet/QuickQueryStatus.cpp` | Ajouté |  |  | 72 | 0 |
| `SQLTools/SQLWorksheet/QuickQueryStatus.h` | Ajouté |  |  | 40 | 0 |
| `SQLTools/SQLWorksheet/ScriptAnalyser.cpp` | Largement réécrit | 329 | 16 % | 197 | 275 |
| `SQLTools/SQLWorksheet/ScriptAnalyser.h` | Partiellement réécrit | 53 | 66 % | 38 | 18 |
| `SQLTools/SQLWorksheet/SqlDocCreater.cpp` | Corrigé ou complété | 398 | 97 % | 19 | 13 |
| `SQLTools/SQLWorksheet/SqlPlusLaunch.cpp` | Ajouté |  |  | 121 | 0 |
| `SQLTools/SQLWorksheet/SqlPlusLaunch.h` | Ajouté |  |  | 56 | 0 |
| `SQLTools/SQLWorksheet/SQLWorksheetDoc.cpp` | Corrigé ou complété | 2130 | 97 % | 108 | 61 |
| `SQLTools/SQLWorksheet/SQLWorksheetDoc.h` | Corrigé ou complété | 212 | 100 % | 3 | 0 |
| `SQLTools/SQLWorksheet/SQLWorksheetDoc2.cpp` | Corrigé ou complété | 299 | 99 % | 4 | 4 |
| `SQLTools/SQLWorksheet/SQLWorksheetDoc3.cpp` | Partiellement réécrit | 225 | 89 % | 93 | 25 |
| `SQLTools/SQLWorksheet/SQLWorksheetDoc4.cpp` | Partiellement réécrit | 819 | 84 % | 132 | 132 |
| `SQLTools/SQLWorksheet/StatView.cpp` | Corrigé ou complété | 432 | 97 % | 14 | 11 |
| `SQLTools/SQLWorksheet/StatView.h` | Corrigé ou complété | 109 | 99 % | 1 | 1 |
| `SQLTools/StdAfx.h` | Corrigé ou complété | 228 | 98 % | 6 | 5 |
| `SQLTools/TableTransformer/TableTransformer.cpp` | Ajouté |  |  | 543 | 0 |
| `SQLTools/TableTransformer/TableTransformer.h` | Ajouté |  |  | 59 | 0 |
| `SQLTools/Text/AlternativeQuote.cpp` | Ajouté |  |  | 56 | 0 |
| `SQLTools/Text/AlternativeQuote.h` | Ajouté |  |  | 39 | 0 |
| `SQLTools/Text/ByteSizeFormatter.cpp` | Ajouté |  |  | 57 | 0 |
| `SQLTools/Text/ByteSizeFormatter.h` | Ajouté |  |  | 36 | 0 |
| `SQLTools/Text/EscapeSequences.cpp` | Ajouté |  |  | 116 | 0 |
| `SQLTools/Text/EscapeSequences.h` | Ajouté |  |  | 38 | 0 |
| `SQLTools/Text/FilenameTemplate.cpp` | Ajouté |  |  | 67 | 0 |
| `SQLTools/Text/FilenameTemplate.h` | Ajouté |  |  | 49 | 0 |
| `SQLTools/Text/JsonWriter.cpp` | Ajouté |  |  | 471 | 0 |
| `SQLTools/Text/JsonWriter.h` | Ajouté |  |  | 98 | 0 |
| `SQLTools/Text/MarkdownTableWriter.cpp` | Ajouté |  |  | 129 | 0 |
| `SQLTools/Text/MarkdownTableWriter.h` | Ajouté |  |  | 74 | 0 |
| `SQLTools/Text/MyUtf.cpp` | Ajouté |  |  | 120 | 0 |
| `SQLTools/Text/MyUtf.h` | Ajouté |  |  | 34 | 0 |
| `SQLTools/Text/OEString.h` | Ajouté |  |  | 334 | 0 |
| `SQLTools/Text/PasswordClauseMasker.cpp` | Ajouté |  |  | 183 | 0 |
| `SQLTools/Text/PasswordClauseMasker.h` | Ajouté |  |  | 37 | 0 |
| `SQLTools/Text/ResourceText.cpp` | Ajouté |  |  | 47 | 0 |
| `SQLTools/Text/ResourceText.h` | Ajouté |  |  | 32 | 0 |
| `SQLTools/Text/SqlNameQuoter.cpp` | Ajouté |  |  | 48 | 0 |
| `SQLTools/Text/SqlNameQuoter.h` | Ajouté |  |  | 36 | 0 |
| `SQLTools/Text/StringTransforms.cpp` | Ajouté |  |  | 207 | 0 |
| `SQLTools/Text/StringTransforms.h` | Ajouté |  |  | 56 | 0 |
| `SQLTools/Text/Substitutor.cpp` | Ajouté |  |  | 113 | 0 |
| `SQLTools/Text/Substitutor.h` | Ajouté |  |  | 67 | 0 |
| `SQLTools/Threading/CancelRequest.cpp` | Ajouté |  |  | 52 | 0 |
| `SQLTools/Threading/CancelRequest.h` | Ajouté |  |  | 33 | 0 |
| `SQLTools/Threading/MessageOnlyWindow.cpp` | Corrigé ou complété | 92 | 99 % | 1 | 1 |
| `SQLTools/Threading/TaskQueue.h` | Corrigé ou complété | 113 | 100 % | 4 | 0 |
| `SQLTools/Threading/Thread.cpp` | Corrigé ou complété | 163 | 100 % | 15 | 0 |
| `SQLTools/ToDoNotes.txt` | Corrigé ou complété | 81 | 99 % | 1 | 1 |
| `SQLTools/UserTools/UserScript.cpp` | Ajouté |  |  | 311 | 0 |
| `SQLTools/UserTools/UserScript.h` | Ajouté |  |  | 80 | 0 |
| `SQLTools/UserTools/UserScriptTask.cpp` | Ajouté |  |  | 79 | 0 |
| `SQLTools/UserTools/UserScriptTask.h` | Ajouté |  |  | 31 | 0 |
| `SQLTools/Utilities/ExtractSchema/ExtractDDLSettings.cpp` | Supprimé | 73 | 0 % | 0 | 73 |
| `SQLTools/Utilities/ExtractSchema/ExtractDDLSettings.h` | Supprimé | 82 | 0 % | 0 | 82 |
| `SQLTools/Utilities/ExtractSchema/ExtractDDLSettingsXmlStreamer.cpp` | Supprimé | 73 | 0 % | 0 | 73 |
| `SQLTools/Utilities/ExtractSchema/ExtractDDLSettingsXmlStreamer.h` | Supprimé | 46 | 0 % | 0 | 46 |
| `SQLTools/Utilities/ExtractSchema/ExtractSchemaDlg.cpp` | Supprimé | 179 | 0 % | 0 | 179 |
| `SQLTools/Utilities/ExtractSchema/ExtractSchemaDlg.h` | Supprimé | 50 | 0 % | 0 | 50 |
| `SQLTools/Utilities/ExtractSchema/ExtractSchemaFilterPage.cpp` | Supprimé | 50 | 0 % | 0 | 50 |
| `SQLTools/Utilities/ExtractSchema/ExtractSchemaFilterPage.h` | Supprimé | 37 | 0 % | 0 | 37 |
| `SQLTools/Utilities/ExtractSchema/ExtractSchemaHelpers.cpp` | Supprimé | 349 | 0 % | 0 | 349 |
| `SQLTools/Utilities/ExtractSchema/ExtractSchemaHelpers.h` | Supprimé | 181 | 0 % | 0 | 181 |
| `SQLTools/Utilities/ExtractSchema/ExtractSchemaHelpers2.cpp` | Supprimé | 517 | 0 % | 0 | 517 |
| `SQLTools/Utilities/ExtractSchema/ExtractSchemaMainPage.cpp` | Supprimé | 291 | 0 % | 0 | 291 |
| `SQLTools/Utilities/ExtractSchema/ExtractSchemaMainPage.h` | Supprimé | 70 | 0 % | 0 | 70 |
| `SQLTools/Utilities/ExtractSchema/ExtractSchemaOptionPage.cpp` | Supprimé | 86 | 0 % | 0 | 86 |
| `SQLTools/Utilities/ExtractSchema/ExtractSchemaOptionPage.h` | Supprimé | 44 | 0 % | 0 | 44 |
| `SQLTools/Utilities/Grep/GrepDlg.cpp` | Supprimé | 577 | 0 % | 0 | 577 |
| `SQLTools/Utilities/Grep/GrepDlg.h` | Supprimé | 85 | 0 % | 0 | 85 |
| `SQLTools/Utilities/Grep/GrepImplementation.h` | Supprimé | 502 | 0 % | 0 | 502 |
| `SQLTools/Utilities/Grep/GrepImplementationInMemory.h` | Supprimé | 109 | 0 % | 0 | 109 |
| `SQLTools/Utilities/Grep/GrepThread.cpp` | Supprimé | 212 | 0 % | 0 | 212 |
| `SQLTools/Utilities/Grep/GrepThread.h` | Supprimé | 65 | 0 % | 0 | 65 |
| `SQLTools/Utilities/Grep/GrepView.cpp` | Supprimé | 428 | 0 % | 0 | 428 |
| `SQLTools/Utilities/Grep/GrepView.h` | Supprimé | 95 | 0 % | 0 | 95 |
| `SQLTools/Utilities/TableTransformer.cpp` | Supprimé | 533 | 0 % | 0 | 533 |
| `SQLTools/Utilities/TableTransformer.h` | Supprimé | 59 | 0 % | 0 | 59 |
| `SQLTools/VersionInfo.rh` | Partiellement réécrit | 47 | 85 % | 14 | 7 |

### Lanceur (sqlt-launcher)

| Fichier | Catégorie | Lignes d'origine | Conservé | Ajoutées | Supprimées |
|---|---|---:|---:|---:|---:|
| `sqlt-launcher/resource.h` | Supprimé |  |  | 0 | 0 |
| `sqlt-launcher/sqlt-launcher.cpp` | Supprimé | 914 | 0 % | 0 | 914 |
| `sqlt-launcher/sqlt-launcher.rc` | Supprimé |  |  | 0 | 0 |
| `sqlt-launcher/sqlt-launcher.xml` | Supprimé | 7 | 0 % | 0 | 7 |
| `sqlt-launcher/stdafx.cpp` | Supprimé | 8 | 0 % | 0 | 8 |
| `sqlt-launcher/stdafx.h` | Supprimé | 11 | 0 % | 0 | 11 |

### Tests

| Fichier | Catégorie | Lignes d'origine | Conservé | Ajoutées | Supprimées |
|---|---|---:|---:|---:|---:|
| `tests/ActivityLogTests.cpp` | Ajouté |  |  | 194 | 0 |
| `tests/AlternativeQuoteTests.cpp` | Ajouté |  |  | 46 | 0 |
| `tests/Base64TextTests.cpp` | Ajouté |  |  | 79 | 0 |
| `tests/BlockModeTests.cpp` | Ajouté |  |  | 17 | 0 |
| `tests/ByteSizeFormatterTests.cpp` | Ajouté |  |  | 27 | 0 |
| `tests/CancelRequestTests.cpp` | Ajouté |  |  | 29 | 0 |
| `tests/CheckRunnerTests.cpp` | Ajouté |  |  | 209 | 0 |
| `tests/ClientSelectionTests.cpp` | Ajouté |  |  | 60 | 0 |
| `tests/CMakeLists.txt` | Ajouté |  |  | 160 | 0 |
| `tests/CodeFragmentAlignerTests.cpp` | Ajouté |  |  | 62 | 0 |
| `tests/CommandParserTests.cpp` | Ajouté |  |  | 824 | 0 |
| `tests/CompilationErrorsTests.cpp` | Ajouté |  |  | 184 | 0 |
| `tests/ConnectionElementsTests.cpp` | Ajouté |  |  | 51 | 0 |
| `tests/ConnectionFoldersTests.cpp` | Ajouté |  |  | 344 | 0 |
| `tests/DdlTextTests.cpp` | Ajouté |  |  | 262 | 0 |
| `tests/DelimitersMapTests.cpp` | Ajouté |  |  | 83 | 0 |
| `tests/EditContextBaseTests.cpp` | Ajouté |  |  | 49 | 0 |
| `tests/EditContextBlocksTests.cpp` | Ajouté |  |  | 638 | 0 |
| `tests/EditContextBulkTests.cpp` | Ajouté |  |  | 410 | 0 |
| `tests/EditContextColumnarTests.cpp` | Ajouté |  |  | 520 | 0 |
| `tests/EditContextColumnsTests.cpp` | Ajouté |  |  | 111 | 0 |
| `tests/EditContextIndentTests.cpp` | Ajouté |  |  | 868 | 0 |
| `tests/EditContextNavigationTests.cpp` | Ajouté |  |  | 1050 | 0 |
| `tests/EditContextScanTests.cpp` | Ajouté |  |  | 297 | 0 |
| `tests/EditContextSearchTests.cpp` | Ajouté |  |  | 224 | 0 |
| `tests/EditContextSelectionTests.cpp` | Ajouté |  |  | 591 | 0 |
| `tests/EditContextSmokeTests.cpp` | Ajouté |  |  | 92 | 0 |
| `tests/EditContextTypingTests.cpp` | Ajouté |  |  | 605 | 0 |
| `tests/ExplainPlanMarkdownTests.cpp` | Ajouté |  |  | 103 | 0 |
| `tests/FakeDictionarySession.h` | Ajouté |  |  | 236 | 0 |
| `tests/GridRowIdEditTests.cpp` | Ajouté |  |  | 384 | 0 |
| `tests/HealthReportWriterTests.cpp` | Ajouté |  |  | 347 | 0 |
| `tests/HubCatalogEditsTests.cpp` | Ajouté |  |  | 441 | 0 |
| `tests/HubCatalogTests.cpp` | Ajouté |  |  | 392 | 0 |
| `tests/HubProbeTests.cpp` | Ajouté |  |  | 166 | 0 |
| `tests/IconStyleTests.cpp` | Ajouté |  |  | 114 | 0 |
| `tests/IndentTypeTests.cpp` | Ajouté |  |  | 18 | 0 |
| `tests/InvalidObjectsTests.cpp` | Ajouté |  |  | 264 | 0 |
| `tests/JsonWriterTests.cpp` | Ajouté |  |  | 329 | 0 |
| `tests/LaunchEnvironmentTests.cpp` | Ajouté |  |  | 157 | 0 |
| `tests/LauncherImportTests.cpp` | Ajouté |  |  | 124 | 0 |
| `tests/LineIdTests.cpp` | Ajouté |  |  | 44 | 0 |
| `tests/LineSorterTests.cpp` | Ajouté |  |  | 193 | 0 |
| `tests/LineSplitterTests.cpp` | Ajouté |  |  | 67 | 0 |
| `tests/LineStatusMapTests.cpp` | Ajouté |  |  | 142 | 0 |
| `tests/LineTokenizerTests.cpp` | Ajouté |  |  | 115 | 0 |
| `tests/LineTransformsTests.cpp` | Ajouté |  |  | 156 | 0 |
| `tests/LoaderTableTests.cpp` | Ajouté |  |  | 706 | 0 |
| `tests/LoaderTests.cpp` | Ajouté |  |  | 1539 | 0 |
| `tests/MarkdownPageTests.cpp` | Ajouté |  |  | 112 | 0 |
| `tests/MarkdownTableWriterTests.cpp` | Ajouté |  |  | 134 | 0 |
| `tests/MetaClusterTests.cpp` | Ajouté |  |  | 212 | 0 |
| `tests/MetaColumnTests.cpp` | Ajouté |  |  | 152 | 0 |
| `tests/MetaConstraintTests.cpp` | Ajouté |  |  | 365 | 0 |
| `tests/MetaDictionaryTests.cpp` | Ajouté |  |  | 388 | 0 |
| `tests/MetaGrantTests.cpp` | Ajouté |  |  | 264 | 0 |
| `tests/MetaIndexTests.cpp` | Ajouté |  |  | 658 | 0 |
| `tests/MetaPlsCodeTests.cpp` | Ajouté |  |  | 318 | 0 |
| `tests/MetaSequenceTests.cpp` | Ajouté |  |  | 177 | 0 |
| `tests/MetaSettingsTests.cpp` | Ajouté |  |  | 189 | 0 |
| `tests/MetaSnapshotLogTests.cpp` | Ajouté |  |  | 119 | 0 |
| `tests/MetaStorageTests.cpp` | Ajouté |  |  | 589 | 0 |
| `tests/MetaSynonymTests.cpp` | Ajouté |  |  | 212 | 0 |
| `tests/MetaTableTests.cpp` | Ajouté |  |  | 937 | 0 |
| `tests/MetaTriggerTests.cpp` | Ajouté |  |  | 333 | 0 |
| `tests/MetaViewTests.cpp` | Ajouté |  |  | 449 | 0 |
| `tests/MultilineQuotesScannerTests.cpp` | Ajouté |  |  | 394 | 0 |
| `tests/MyUtfTests.cpp` | Ajouté |  |  | 31 | 0 |
| `tests/OESettingsTests.cpp` | Ajouté |  |  | 862 | 0 |
| `tests/OEStorageTests.cpp` | Ajouté |  |  | 1381 | 0 |
| `tests/OEStringTests.cpp` | Ajouté |  |  | 782 | 0 |
| `tests/OEUndoTests.cpp` | Ajouté |  |  | 1023 | 0 |
| `tests/oracle/Export-ToCharCorpus.ps1` | Ajouté |  |  | 306 | 0 |
| `tests/oracle/ToCharDate.tsv` | Ajouté |  |  | 882 | 0 |
| `tests/oracle/ToCharNumber.tsv` | Ajouté |  |  | 4714 | 0 |
| `tests/oracle/ToCharTimestamp.tsv` | Ajouté |  |  | 72 | 0 |
| `tests/oracle/ToCharTimestampTz.tsv` | Ajouté |  |  | 82 | 0 |
| `tests/oracle/UiDemoSchema.sql` | Ajouté |  |  | 207 | 0 |
| `tests/OutlineProductsTests.cpp` | Ajouté |  |  | 90 | 0 |
| `tests/PasswordClauseMaskerTests.cpp` | Ajouté |  |  | 70 | 0 |
| `tests/PasswordPromptTests.cpp` | Ajouté |  |  | 21 | 0 |
| `tests/PlSqlAnalyserTests.cpp` | Ajouté |  |  | 422 | 0 |
| `tests/PlSqlIdentifierTests.cpp` | Ajouté |  |  | 36 | 0 |
| `tests/PlSqlParserExTests.cpp` | Ajouté |  |  | 616 | 0 |
| `tests/PlsSqlParserTests.cpp` | Ajouté |  |  | 403 | 0 |
| `tests/PositionTests.cpp` | Ajouté |  |  | 40 | 0 |
| `tests/PreviewTabPlacementTests.cpp` | Ajouté |  |  | 44 | 0 |
| `tests/ProfileReferenceTests.cpp` | Ajouté |  |  | 133 | 0 |
| `tests/ProtectedValueTests.cpp` | Ajouté |  |  | 56 | 0 |
| `tests/QuickArrayTests.cpp` | Ajouté |  |  | 555 | 0 |
| `tests/QuickChecksTests.cpp` | Ajouté |  |  | 377 | 0 |
| `tests/QuickQueryStatusTests.cpp` | Ajouté |  |  | 62 | 0 |
| `tests/RandomBookmarkTests.cpp` | Ajouté |  |  | 172 | 0 |
| `tests/ReclaimableSpaceTests.cpp` | Ajouté |  |  | 457 | 0 |
| `tests/RecordingEditView.h` | Ajouté |  |  | 95 | 0 |
| `tests/ReportLocationTests.cpp` | Ajouté |  |  | 77 | 0 |
| `tests/ReportScopePreviewTests.cpp` | Ajouté |  |  | 228 | 0 |
| `tests/ReportScopeTests.cpp` | Ajouté |  |  | 227 | 0 |
| `tests/ReportScopeToolsTests.cpp` | Ajouté |  |  | 348 | 0 |
| `tests/RoundedOutlineTests.cpp` | Ajouté |  |  | 90 | 0 |
| `tests/SchemaDiagramTests.cpp` | Ajouté |  |  | 332 | 0 |
| `tests/ScriptAnalyserTests.cpp` | Ajouté |  |  | 270 | 0 |
| `tests/ScrollThumbGeometryTests.cpp` | Ajouté |  |  | 93 | 0 |
| `tests/SearcherTests.cpp` | Ajouté |  |  | 587 | 0 |
| `tests/SecretCipherTests.cpp` | Ajouté |  |  | 157 | 0 |
| `tests/SecretKeyringTests.cpp` | Ajouté |  |  | 323 | 0 |
| `tests/SequenceIdTests.cpp` | Ajouté |  |  | 102 | 0 |
| `tests/SessionScriptsTests.cpp` | Ajouté |  |  | 256 | 0 |
| `tests/ShippedLanguages.cpp` | Ajouté |  |  | 11 | 0 |
| `tests/ShippedLanguages.h` | Ajouté |  |  | 8 | 0 |
| `tests/SpaceUsageTests.cpp` | Ajouté |  |  | 283 | 0 |
| `tests/SqlArenaTests.cpp` | Ajouté |  |  | 256 | 0 |
| `tests/SqlFormatTests.cpp` | Ajouté |  |  | 742 | 0 |
| `tests/SqlNameQuoterTests.cpp` | Ajouté |  |  | 19 | 0 |
| `tests/SqlNumberTests.cpp` | Ajouté |  |  | 277 | 0 |
| `tests/SqlPlusLaunchTests.cpp` | Ajouté |  |  | 105 | 0 |
| `tests/SqlValueTests.cpp` | Ajouté |  |  | 816 | 0 |
| `tests/SquareTests.cpp` | Ajouté |  |  | 132 | 0 |
| `tests/StorageStringTests.cpp` | Ajouté |  |  | 222 | 0 |
| `tests/StringTableTests.cpp` | Ajouté |  |  | 317 | 0 |
| `tests/TabColumnsTests.cpp` | Ajouté |  |  | 319 | 0 |
| `tests/TablespaceScriptTests.cpp` | Ajouté |  |  | 253 | 0 |
| `tests/TestEditor.h` | Ajouté |  |  | 107 | 0 |
| `tests/TestMain.cpp` | Ajouté |  |  | 2 | 0 |
| `tests/TextOutputTests.cpp` | Ajouté |  |  | 461 | 0 |
| `tests/TimeZoneOffsetParserTests.cpp` | Ajouté |  |  | 55 | 0 |
| `tests/ToCharCorpusTests.cpp` | Ajouté |  |  | 271 | 0 |
| `tests/UnindexedForeignKeysTests.cpp` | Ajouté |  |  | 215 | 0 |
| `tests/UserScriptTests.cpp` | Ajouté |  |  | 285 | 0 |
| `tests/ValueDictTests.cpp` | Ajouté |  |  | 434 | 0 |
| `tests/ValueTableFixture.h` | Ajouté |  |  | 74 | 0 |
| `tests/ValueTableInternTests.cpp` | Ajouté |  |  | 211 | 0 |
| `tests/ValueTableSortTests.cpp` | Ajouté |  |  | 215 | 0 |
| `tests/ValueTableTests.cpp` | Ajouté |  |  | 707 | 0 |
| `tests/WordBoundsTests.cpp` | Ajouté |  |  | 166 | 0 |
| `tests/XlsxCellMapTests.cpp` | Ajouté |  |  | 326 | 0 |

### Documentation

| Fichier | Catégorie | Lignes d'origine | Conservé | Ajoutées | Supprimées |
|---|---|---:|---:|---:|---:|
| `docs/adr/0001-protection-des-secrets-de-connexion.md` | Ajouté |  |  | 77 | 0 |
| `docs/adr/README.md` | Ajouté |  |  | 7 | 0 |
| `docs/architecture.md` | Ajouté |  |  | 114 | 0 |
| `docs/changes-from-original.fr.md` | Ajouté |  |  | 782 | 0 |
| `docs/changes-from-original.md` | Ajouté |  |  | 782 | 0 |
| `docs/changes-inventory.fr.md` | Ajouté |  |  | 1375 | 0 |
| `docs/changes-inventory.md` | Ajouté |  |  | 1375 | 0 |
| `docs/roadmap.fr.md` | Ajouté |  |  | 240 | 0 |
| `docs/roadmap.md` | Ajouté |  |  | 240 | 0 |
| `docs/user-guide.md` | Ajouté |  |  | 173 | 0 |

### Outillage et harnais qualité

| Fichier | Catégorie | Lignes d'origine | Conservé | Ajoutées | Supprimées |
|---|---|---:|---:|---:|---:|
| `.clang-format` | Ajouté |  |  | 24 | 0 |
| `.clang-tidy` | Ajouté |  |  | 46 | 0 |
| `.editorconfig` | Ajouté |  |  | 28 | 0 |
| `.gitattributes` | Ajouté |  |  | 14 | 0 |
| `.github/FUNDING.yml` | Ajouté |  |  | 1 | 0 |
| `.github/ISSUE_TEMPLATE/bug_report.yml` | Ajouté |  |  | 71 | 0 |
| `.github/ISSUE_TEMPLATE/config.yml` | Ajouté |  |  | 1 | 0 |
| `.github/ISSUE_TEMPLATE/feature_request.yml` | Ajouté |  |  | 28 | 0 |
| `.gitignore` | Corrigé ou complété | 48 | 100 % | 15 | 0 |
| `__Install/do.bat` | Supprimé | 17 | 0 % | 0 | 17 |
| `__Install/do_x64.bat` | Supprimé | 17 | 0 % | 0 | 17 |
| `__Install/SQLTools.nsi` | Supprimé | 209 | 0 % | 0 | 209 |
| `__Install/SQLTools_x64.nsi` | Supprimé | 209 | 0 % | 0 | 209 |
| `__Package/do.bat` | Ajouté |  |  | 34 | 0 |
| `__Package/do_x64.bat` | Ajouté |  |  | 34 | 0 |
| `assets/sqlane.png` | Ajouté |  |  | 0 | 0 |
| `CMakeLists.txt` | Ajouté |  |  | 136 | 0 |
| `CMakePresets.json` | Ajouté |  |  | 70 | 0 |
| `compat/winapi/afxmt.cpp` | Ajouté |  |  | 191 | 0 |
| `compat/winapi/afxmt.h` | Ajouté |  |  | 111 | 0 |
| `compat/winapi/ExceptionHandlingStandIn.cpp` | Ajouté |  |  | 62 | 0 |
| `compat/winapi/ExceptionHandlingStandIn.h` | Ajouté |  |  | 9 | 0 |
| `compat/winapi/ResourceTextStandIn.cpp` | Ajouté |  |  | 17 | 0 |
| `compat/winapi/stdafx.h` | Ajouté |  |  | 57 | 0 |
| `compat/winapi/Win32Api.cpp` | Ajouté |  |  | 359 | 0 |
| `compat/winapi/Win32Api.h` | Ajouté |  |  | 93 | 0 |
| `LICENSE` | Ajouté |  |  | 674 | 0 |
| `NOTICE.fr.md` | Ajouté |  |  | 45 | 0 |
| `NOTICE.md` | Ajouté |  |  | 45 | 0 |
| `package.json` | Ajouté |  |  | 6 | 0 |
| `package-lock.json` | Ajouté |  |  | 162 | 0 |
| `quality/strict-editor-files.txt` | Ajouté |  |  | 79 | 0 |
| `quality/strict-files.txt` | Ajouté |  |  | 195 | 0 |
| `README.fr.md` | Ajouté |  |  | 72 | 0 |
| `README.md` | Ajouté |  |  | 72 | 0 |
| `sonar-project.properties` | Ajouté |  |  | 8 | 0 |
| `SQLaneHub/ClientChoice.cpp` | Ajouté |  |  | 31 | 0 |
| `SQLaneHub/ClientChoice.h` | Ajouté |  |  | 16 | 0 |
| `SQLaneHub/ClientEnvironment.cpp` | Ajouté |  |  | 21 | 0 |
| `SQLaneHub/ClientEnvironment.h` | Ajouté |  |  | 14 | 0 |
| `SQLaneHub/CodePageText.cpp` | Ajouté |  |  | 24 | 0 |
| `SQLaneHub/CodePageText.h` | Ajouté |  |  | 10 | 0 |
| `SQLaneHub/ConnectionPropertiesDlg.cpp` | Ajouté |  |  | 106 | 0 |
| `SQLaneHub/ConnectionPropertiesDlg.h` | Ajouté |  |  | 41 | 0 |
| `SQLaneHub/ConnectionsXmlFile.cpp` | Ajouté |  |  | 268 | 0 |
| `SQLaneHub/ConnectionsXmlFile.h` | Ajouté |  |  | 36 | 0 |
| `SQLaneHub/FolderColorRef.h` | Ajouté |  |  | 15 | 0 |
| `SQLaneHub/FolderPropertiesDlg.cpp` | Ajouté |  |  | 91 | 0 |
| `SQLaneHub/FolderPropertiesDlg.h` | Ajouté |  |  | 41 | 0 |
| `SQLaneHub/HubApp.cpp` | Ajouté |  |  | 117 | 0 |
| `SQLaneHub/HubColors.h` | Ajouté |  |  | 26 | 0 |
| `SQLaneHub/HubFrame.cpp` | Ajouté |  |  | 419 | 0 |
| `SQLaneHub/HubFrame.h` | Ajouté |  |  | 175 | 0 |
| `SQLaneHub/HubFrameBackground.cpp` | Ajouté |  |  | 161 | 0 |
| `SQLaneHub/HubFrameEditing.cpp` | Ajouté |  |  | 363 | 0 |
| `SQLaneHub/HubFrameLayout.cpp` | Ajouté |  |  | 191 | 0 |
| `SQLaneHub/HubProbeRun.cpp` | Ajouté |  |  | 152 | 0 |
| `SQLaneHub/HubProbeRun.h` | Ajouté |  |  | 56 | 0 |
| `SQLaneHub/HubScrollBar.cpp` | Ajouté |  |  | 281 | 0 |
| `SQLaneHub/HubScrollBar.h` | Ajouté |  |  | 51 | 0 |
| `SQLaneHub/HubSessionList.cpp` | Ajouté |  |  | 86 | 0 |
| `SQLaneHub/HubSessionList.h` | Ajouté |  |  | 33 | 0 |
| `SQLaneHub/HubStatusBar.cpp` | Ajouté |  |  | 84 | 0 |
| `SQLaneHub/HubStatusBar.h` | Ajouté |  |  | 31 | 0 |
| `SQLaneHub/HubSwitcher.cpp` | Ajouté |  |  | 173 | 0 |
| `SQLaneHub/HubSwitcher.h` | Ajouté |  |  | 40 | 0 |
| `SQLaneHub/HubTree.cpp` | Ajouté |  |  | 219 | 0 |
| `SQLaneHub/HubTree.h` | Ajouté |  |  | 62 | 0 |
| `SQLaneHub/HubTreeDrag.cpp` | Ajouté |  |  | 114 | 0 |
| `SQLaneHub/HubTreeDrag.h` | Ajouté |  |  | 40 | 0 |
| `SQLaneHub/LauncherFileReader.cpp` | Ajouté |  |  | 70 | 0 |
| `SQLaneHub/LauncherFileReader.h` | Ajouté |  |  | 14 | 0 |
| `SQLaneHub/OciProbe.cpp` | Ajouté |  |  | 211 | 0 |
| `SQLaneHub/OciProbe.h` | Ajouté |  |  | 13 | 0 |
| `SQLaneHub/OracleClientsDlg.cpp` | Ajouté |  |  | 311 | 0 |
| `SQLaneHub/OracleClientsDlg.h` | Ajouté |  |  | 64 | 0 |
| `SQLaneHub/ProbeResultDlg.cpp` | Ajouté |  |  | 97 | 0 |
| `SQLaneHub/ProbeResultDlg.h` | Ajouté |  |  | 40 | 0 |
| `SQLaneHub/resource.h` | Ajouté |  |  | 55 | 0 |
| `SQLaneHub/SQLaneHub.rc` | Ajouté |  |  | 189 | 0 |
| `SQLaneHub/SQLaneHub.vcxproj` | Ajouté |  |  | 180 | 0 |
| `SQLaneHub/StartedSQLane.cpp` | Ajouté |  |  | 118 | 0 |
| `SQLaneHub/StartedSQLane.h` | Ajouté |  |  | 45 | 0 |
| `SQLaneHub/stdafx.cpp` | Ajouté |  |  | 1 | 0 |
| `SQLaneHub/stdafx.h` | Ajouté |  |  | 14 | 0 |
| `SQLaneHub/SystemErrorText.cpp` | Ajouté |  |  | 12 | 0 |
| `SQLaneHub/SystemErrorText.h` | Ajouté |  |  | 7 | 0 |
| `tools/app_icon.py` | Ajouté |  |  | 103 | 0 |
| `tools/Export-ChangeInventory.ps1` | Ajouté |  |  | 356 | 0 |
| `tools/Test-EmptyCatch.ps1` | Ajouté |  |  | 85 | 0 |
| `tools/toolbar_icons.py` | Ajouté |  |  | 639 | 0 |
| `verify.ps1` | Ajouté |  |  | 478 | 0 |
