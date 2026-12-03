# Changements par rapport à SQLTools 2.5 build 5

Ce document décrit ce que la version modifiée change dans SQLTools 2.5 build 5 d'Aleksey Kochetov, et pourquoi. Il s'adresse aux utilisateurs de cette version comme à l'auteur d'origine, qui peut y reprendre ce qui lui serait utile.

- Base de comparaison : commit `526881c`, import des sources telles que reçues.
- Liste mesurée de chaque fichier touché : [changes-inventory.md](changes-inventory.md).
- Avis de licence et d'attribution : [NOTICE.md](../NOTICE.md).
- Les commits cités sont ceux de ce dépôt ; `git show <commit>` en donne le détail.

## Vue d'ensemble

Au commit `6e44798` (2026-11-25), sur les 2 179 fichiers d'origine (chiffres à jour dans [changes-inventory.md](changes-inventory.md)) :

- 2 070 sont intacts, dont 1 256 des 1 259 fichiers des bibliothèques tierces ;
- 104 sont modifiés et 5 supprimés ;
- 64 fichiers sont ajoutés : surtout des tests (29) et l'outillage de compilation et de contrôle qualité (12).

La plupart des changements de l'application relèvent de quatre catégories :

1. **Corrections d'anomalies**, chacune d'abord reproduite par un test qui échouait.
2. **Réécritures à comportement constant** de quinze modules, pour les rendre testables et lisibles. Avant chaque réécriture, des tests ont figé le comportement du code d'origine et ont dû passer sur ce code, puis sur le nouveau.
3. **Retrait de code mort** : du code qu'aucun autre fichier n'appelait.
4. **Modernisation de l'interface**, sans changement de fonctionnement.

## Anomalies corrigées

Les numéros sont ceux de la revue de code menée sur les sources d'origine ; les emplacements renvoient au code d'origine.

| N° | Emplacement d'origine | Défaut | Correction | Commit |
|---|---|---|---|---|
| 2 | `OpenGrid/OciSource.cpp` | L'édition de la grille déduisait la colonne à modifier de l'en-tête affiché. Un alias du `SELECT` (`a AS b`) faisait écrire dans une autre colonne que celle affichée. | Les colonnes renommées par un alias sont en lecture seule ; `a AS a`, `t.a` et `t.*` restent modifiables. | `49c0eaf` |
| 3 | `SQLWorksheet/SQLWorksheetDoc3.cpp` | « Exécuter dans SQL*Plus » passait le mot de passe Oracle en clair sur la ligne de commande, visible par les autres processus, et le répétait dans le message d'échec. | SQL*Plus démarre avec `user@alias` dans sa propre console, et SQLTools tape le mot de passe à son invite masquée. | `010ab52` |
| 5 | `SQLWorksheet/SQLWorksheetDoc3.cpp` | « Exécuter dans SQL*Plus » ne vérifiait pas le mode lecture seule de la connexion. En pratique la commande était déjà désactivée dans ce mode. | Seconde vérification dans le gestionnaire de la commande. | `010ab52` |
| 6 | `OpenGrid/GridSourceBase.cpp` (`CopyHTML`) | `GlobalFree` appelé après `SetClipboardData`, alors que le presse-papiers est devenu propriétaire de la mémoire. Sans effet observé : Windows copie les données dès l'appel. | La mémoire n'est libérée que si `SetClipboardData` échoue ; `GlobalAlloc` et `GlobalLock` sont vérifiés. | `2963951` |
| 7 | `OpenGrid/OciSource.cpp` | L'édition de la grille verrouille la ligne (`SELECT … FOR UPDATE NOWAIT`) avant l'`UPDATE` d'une cellule ou le `DELETE` d'une ligne. Quand le serveur refusait l'écriture (valeur invalide, ligne fille, déclencheur), l'erreur sortait sans `ROLLBACK` : en autocommit, la ligne restait verrouillée pour les autres sessions jusqu'à une validation ou une annulation manuelle. | L'échec de l'écriture annule la transaction quand l'autocommit est actif, comme le faisait déjà le cas « pas exactement une ligne ». | `5191ae1` |
| 8 | `OCI8/Connect.cpp` | Une ouverture de connexion en échec (mot de passe faux, par exemple) gardait ses handles OCI et son attache au serveur : chaque échec laissait une connexion réseau ouverte, et un processus serveur derrière elle. | L'échec termine la session éventuelle, détache le serveur et libère les handles avant de relancer l'erreur. | `1a3eeeb` |
| 9 | `OCI8/Connect.cpp` | La taille du tampon d'erreur était passée à `OCIErrorGet` en caractères au lieu d'octets : tout message Oracle était coupé à 255 caractères (pile d'erreurs PL/SQL incomplète). `errcode` n'était pas initialisé. | Tampon de 3 072 caractères, taille en octets ; `errcode` initialisé, message explicite sans enregistrement d'erreur. | `5d3d4d0` |
| 10 | `OCI8/Connect.cpp` | ORA-28001 (mot de passe expiré) était affiché comme un avertissement et la connexion se poursuivait sans session : l'appel suivant échouait avec ORA-01012. | ORA-28001 fait échouer la connexion comme les autres erreurs d'ouverture. | `5d3d4d0` |
| 4 | `sqlt-launcher/sqlt-launcher.cpp` | Le chemin de l'exécutable était passé à `CreateProcess` sans guillemets (`a b\x.exe` lançait `a.exe`), et la configuration était d'abord cherchée dans le répertoire courant. | Chemin entre guillemets ; configuration lue seulement dans le dossier du lanceur. | `98b18e5` |
| 11 | `sqlt-launcher/sqlt-launcher.cpp` | `strcmp` sur un pointeur nul quand l'attribut `default` manquait : plantage. | Un `default` absent ouvre le dialogue de choix. | `98b18e5` |
| 12 | `sqlt-launcher/sqlt-launcher.cpp` | Tableau alloué par `new[]` confié à un `unique_ptr` non tableau. | `std::vector`. | `98b18e5` |
| 27 | `sqlt-launcher/sqlt-launcher.cpp` | Le rappel d'`EnumWindows` écrivait la fenêtre trouvée à une adresse calculée depuis l'identifiant de processus : plantage du lanceur après chaque lancement. | Structure passée au rappel. Le lanceur, qu'aucun projet ne compilait, a maintenant le sien dans `SQLTools.sln`. | `98b18e5` |
| 28 | `sqlt-launcher/sqlt-launcher.cpp` (éditeur de configurations) | Supprimer un programme ne renumérotait pas les lignes suivantes de la liste : modifier ou supprimer ensuite une ligne plus bas agissait sur l'entrée suivante, ou hors de la liste pour la dernière. | Le programme est retrouvé par la position de la ligne sélectionnée. | `e5ba684` |
| 29 | `Common/PlSqlParserEx.cpp` (`ContinueLiteral`) | Sur la ligne où un littéral multiligne (chaîne, `q'…'`, commentaire `/* */`) se ferme, la suite de la ligne était analysée comme une ligne à part : ses jetons étaient placés en colonnes comptées depuis la fermeture. Dans l'éditeur, Find Match posait le curseur trop tôt sur cette ligne ; un `/` ou un signe juste après la fermeture était pris pour une fin d'instruction ou un nombre signé. | La suite de la ligne est analysée dans la ligne entière. | `de51270` |
| 30 | `Common/PlSqlParserEx.cpp` (`LiteralEnd`) | Sur une ligne de suite d'une chaîne, `''` n'était pas reconnu : le premier guillemet fermait la chaîne. Format SQL réécrivait alors `'a` / `b''c'` en `'a` / `b' 'c'`, ce qui change la chaîne et casse le code. | Le guillemet fermant est cherché par la même règle que sur la ligne qui ouvre la chaîne. | `de51270` |
| 32 | `OpenEditor/OEHelpers_3.cpp` (`Searcher::compileExpression`) | Après une expression régulière invalide, le motif en échec restait en cache et Boost le disait toujours trouvé : la recherche suivante sélectionnait la ligne entière, et « Remplacer tout » réécrivait toutes les lignes du document. | Le motif en échec n'est plus gardé ; chaque recherche signale l'erreur. | `45a8b65` |
| 33 | `OpenEditor/OEWorkspaceManager.cpp` (`DoSave`), `OpenEditor/RecentFileList.cpp` (`OnCloseDocument`) | La boucle qui enregistrait les signets numérotés s'arrêtait avant le dernier (`i < RandomBookmark::LAST`) : le signet 9 n'était jamais enregistré, ni dans un espace de travail ni dans la liste des fichiers récents, et manquait quand le fichier était rouvert. | Les deux enregistrements prennent les dix numéros (`RandomBookmarkArray::GetMarkedLines`). | `c8f2692` |
| 1 | `Dialogs/ConnectDlg.cpp`, `ConnectData/ConnectData2.cpp` | Sans mot de passe maître saisi, les mots de passe de `connections.xml` étaient chiffrés avec le mot de passe codé en dur « none » : quiconque copiait le fichier les lisait. Le chiffrement (fcrypt, AES-256 en mode compteur) n'avait pas de contrôle d'intégrité (`fcrypt_end` jamais appelé), dérivait la clé par PBKDF2-SHA1 à 1 000 itérations et acceptait un mauvais mot de passe sur 65 536 (vérificateur de 2 octets). | Sans mot de passe maître, DPAPI sous le compte Windows ; avec un mot de passe maître, PBKDF2-HMAC-SHA256 à 600 000 itérations et AES-256-GCM par CNG. Un fichier d'origine est migré à la première ouverture du dialogue Connect, et sa copie gardée (`connections.xml.v1`). Voir [ADR 1](adr/0001-protection-des-secrets-de-connexion.md). | `0c0bfcb`, `9f2cc69` |
| 31 | `OpenEditor/OEHelpers_2.cpp` (`MultilineQuotesScanner::buildMap`) | L'état d'une fin de ligne n'était enregistré que si la ligne ouvrait ou fermait des guillemets sur l'ensemble. Une ligne qui ferme un commentaire et ouvre une chaîne s'équilibre à zéro : quand la vue redessinait les lignes du dessous sans celles du dessus (après un défilement), elle les colorait en commentaire. | Toute ligne qui finit dans un autre état que celui où elle commence est enregistrée (`MultilineQuotesScanner::Rescan`). | `ef37e67` |
| — | `SQLWorksheet/CommandParser.cpp` (`doVariable`) | `VARIABLE x CHAR(5 x` était accepté : la taille n'était refusée que si ses deux parenthèses manquaient (`&&` au lieu de `||`). | La taille est refusée dès qu'une des deux manque (« Variable size must be in parentheses. »). | `3658c3a` |
| — | `OpenEditor/OpenEditorInc.rc` (dialogue New File) | Le texte du bouton `IDC_OENF_SUBSTITUTION`, qui ouvre le menu des champs à insérer dans le modèle, est U+FFFD dans les sources reçues ; le bouton affichait `ï¿½`. | ⮟ (U+2B9F), comme les boutons d'expressions régulières du dialogue Find (choix de l'utilisateur, le glyphe d'origine n'étant pas connu). | `c407365` |
| — | `SQLWorksheet/SQLWorksheetDoc.cpp` (`BackgroundTask_DoSqlQuickQuery`) | La requête rapide (F11) ne signalait que les erreurs Oracle : une autre, comme le refus d'une requête dont aucune colonne n'a de type affichable (`XMLTYPE` seule), laissait une grille vide sans message, sous un état qui annonçait la requête. | Toute erreur est signalée, avec la requête. | `852f992` |
| — | `SQLWorksheet/SQLWorksheetDoc.cpp` (`DoSqlQuickQuery`), `SQLWorksheet/QuickQueryStatus.{h,cpp}` (nouveaux) | La barre d'état de la requête rapide (F11, Ctrl+F11) annonçait « Quick query from <TABLE> » : le nom de l'objet n'était remplacé que dans la requête. Visible quand la requête ne rend aucune ligne. | Elle nomme l'objet interrogé, sur une ligne même quand la sélection en compte plusieurs. | `7172d14` |
| 14 | `Dialogs/ConnectDlg.cpp` (`readProfiles`) | Après une réinitialisation du mot de passe maître (mot de passe refusé, « Try again? » Non, « reset master password? » Oui, Connect Settings), la boucle redemandait aussitôt le mot de passe qui venait d'être choisi ; une faute de frappe relançait tout le cycle. | La boucle reprend au test du nouveau mot de passe, qui réussit, et le dialogue Connect s'ouvre. | `4047881` |
| 15 | `OCI8/Connect.cpp` (`EnableOutput`, `ResetOutput`) | La valeur « garder la taille » (`ULONG_MAX`) était comparée comme une taille : `dbms_output.enable` repartait au serveur avant chaque instruction exécutée. | Condition corrigée ; `ResetOutput`, devenu sans effet, est retiré. Comportement changé : une sortie qu'un script désactive par `dbms_output.disable` n'est plus réactivée à l'instruction suivante. | `1a3eeeb` |
| 16 | `Common/SqlFormat.cpp` | Format `EEEE` : l'exposant d'un nombre inférieur à 1 était faux. | Exposant compté depuis le chiffre des unités (0,5 s'écrit avec l'exposant -1). | `f16af47` |
| 17 | `Common/SqlFormat.cpp` | Format `SYYYY` mal lu. | Le jeton consomme ses cinq caractères et écrit le signe comme Oracle. | `f16af47` |
| 18 | `Common/SqlValue.cpp`, `Common/SqlFormat.cpp` | Le signe d'un décalage horaire était lu sur la seule heure : un décalage de -00:30 s'écrivait `+00:30`. | Signe lu sur l'heure et les minutes. | `123d36d` |
| 19 | `Common/ValueDict.cpp` | Une fois la table d'internement pleine et impossible à agrandir, l'insertion bouclait sans fin. | La table garde toujours des cases vides ; une valeur refusée est stockée sans être internée. | `09c6509` |
| 20 | `Common/SqlArena.cpp` | `Allocate` : l'arrondi d'une très grande taille débordait. | La taille est comparée à la réservation avant l'arrondi. | `536459d` |
| 21 | `Common/SqlArena.cpp` | `Retract` acceptait une marque prise avant la réservation et rendait l'offset nul. | Une telle marque est ignorée. | `536459d` |
| 22 | `OpenGrid/ValueTable.cpp` | `Reserve` sur une table qui contenait déjà des valeurs remplaçait la zone mémoire sous les cellules. | Agrandissement refusé quand la table contient des valeurs. | `ce1d9ef` |
| 23 | `OpenGrid/StringTable.cpp` | `Insert` ne vérifiait pas le numéro de ligne (comportement indéfini). | Ligne hors de la table ignorée. | `767e185` |
| 24 | `OpenGrid/CalcLines.h` | Un `\r` final retirait une ligne même quand il ne suivait pas un `\n`. | Seul un `\r` qui suit un `\n` est retiré. | `1041e17` |
| 25 | `OpenEditor/OEPlsSqlSyntaxImpl.inl` (`MatchesEndLabel`) | Le libellé d'un `END` était comparé au nom déclaré par le bloc en respectant la casse, alors qu'Oracle l'ignore pour un nom non guillemeté. Dans un paquet, `PROCEDURE Foo ... END FOO;` faisait rendre ce `END` au paquet : Find Match et le repli rattachaient la fin de la procédure au paquet. | Comparaison par la règle d'Oracle (`Common/PlSqlIdentifier.h`) : sans la casse pour un nom non guillemeté, telle qu'écrite pour un nom entre guillemets. | `655758c` |

Corrections hors revue :

| Emplacement d'origine | Défaut | Correction | Commit |
|---|---|---|---|
| `Common/SqlFormat.cpp` | Plusieurs modèles de format de la grille écrivaient un autre texte que le `TO_CHAR` d'Oracle pour le même modèle. | Formatage des nombres, des dates et des fuseaux aligné sur `TO_CHAR`, vérifié contre un corpus de 5 742 cas produit par une vraie base Oracle (`tests/oracle`). Seul écart gardé volontairement : les blancs de tête restent supprimés. | `f87eb27`, `123d36d` |
| `Common/SqlFormat.cpp`, `OCI8` | `FF` sans chiffre n'écrivait pas la précision de la colonne `TIMESTAMP`. | `FF` écrit autant de chiffres que la précision de la colonne. | `f734c87` |
| `Common/SqlFormat.cpp` | Avec le format de la session, `X` écrivait `.` au lieu du séparateur décimal de la session (`,` en français). | Séparateur de la session. | `0fbeea8` |
| `OpenEditor/OEContext_3.cpp` (`SortFunctor`) | En ordre décroissant, le comparateur du tri rendait `!least(e1, e2)` : vrai pour une ligne comparée à elle-même, il ne respectait pas l'ordre strict qu'exige `std::sort` (comportement indéfini, lecture hors limites possible). | `least(e2, e1)` : même ordre pour des lignes distinctes, les lignes de même clé restent de la dernière à la première (`LineSorter`). | `5767bd0` |
| `OpenEditor/OEContext_3.cpp` (`EditContext::Sort`) | Une ligne à tabulation dont la colonne de début de clé dépassait sa longueur brute, mais pas sa longueur développée, recevait une clé vide et se triait en tête. | La clé est lue sur la ligne développée, comme pour les lignes plus longues (correction choisie par l'utilisateur). | `5767bd0` |
| `OpenEditor/OEContext_2.cpp` (`EditContext::MoveTo`) | Sans « curseur au-delà de la fin de ligne » ni « au-delà de la fin du fichier », une position sous la dernière ligne ramenait le curseur sur la dernière ligne mais bornait sa colonne par la longueur de la ligne demandée, hors du texte, donc 0. Inatteignable avec les réglages livrés, qui autorisent les deux. | La colonne est bornée par la longueur de la ligne d'arrivée, comme dans `AdjustPosition`. | `6dd73d7` |
| `OpenEditor/OEContext_3.cpp` (`space4insertion`, devenu `TabColumns::Padding`) | Avec les tabulations gardées (« Tab expand » désactivé), les blancs insérés pour atteindre une colonne comptaient depuis le début de sa cellule de tabulation et non depuis la colonne de départ, quand les deux étaient dans la même cellule : blancs en trop en tapant au-delà de la fin d'une ligne, avec Tab et avec l'indentation d'un bloc ; en refrappe, blancs laissés après le caractère tapé en fin de ligne ; Suppr au-delà de la fin effaçait un de ces blancs au lieu de joindre la ligne suivante. | Les espaces comptent depuis la colonne de départ quand aucun arrêt de tabulation ne les en sépare. | `be38116` |
| `OpenEditor/OEAutocompleteCtrl.cpp` (`CheckMatch`) | La liste d'autocomplétion se ferme quand le curseur quitte le mot qu'elle complète, mais la condition comparait la ligne du début du mot à elle-même : seul un changement de colonne la fermait. Après un Retour arrière en début de ligne, ou une flèche vers une autre ligne, à la même colonne, la liste restait ouverte sous l'ancienne ligne. | La liste se ferme dès que le début du mot change de position, ligne ou colonne. | `b0f11bd` |
| `OpenEditor/OEContext_3.cpp` (`EditContext::Redo`) | Après avoir rétabli la sélection de l'action refaite, `Redo` rappelait `SetSelection` avec la sélection enregistrée. Sans effet sur une sélection non vide ; pour une sélection vide (refaire une suppression de bloc), l'ancre vide passait de l'ancienne fin à la position enregistrée et sa ligne était repeinte une fois de trop. | Appel répété retiré : la sélection est rétablie une fois, comme dans `Undo`. | `7ccd23d` |

## Anomalies relevées, non corrigées

Relevées pendant la revue ou la réécriture, encore présentes dans cette version. Elles sont listées pour qu'un lecteur, l'auteur d'origine compris, puisse les vérifier.

| N° | Emplacement | Constat |
|---|---|---|
| 13 | `OCI8/Connect.cpp` | Signalée par la revue : identifiant de connexion UTF-16 copié comme du texte 8 bits. Non reproduite : avec Instant Client 19, `OCI_ATTR_INSTNAME` arrive en texte 8 bits correct. Laissée en l'état, une conversion depuis l'UTF-16 casserait la valeur sur ce client. |
| 26 | `SQLWorksheet/PlsSqlParser.cpp` (`PutLine`) | Le jeton de fin de ligne garde la longueur et la valeur du dernier jeton de la ligne. Aucun appelant ne semble lire ces champs. |

## Code réécrit à comportement constant

Chaque module ci-dessous a d'abord reçu des tests de caractérisation, verts sur le code d'origine, puis a été réécrit jusqu'à passer les règles strictes du projet (formatage, `clang-tidy` et `cppcheck` sans avertissement, couverture de tests). Les API publiques n'ont changé que lorsque c'était nécessaire, et tous les appelants ont été adaptés dans le même commit.

| Module | Tests | Ce qui change dans le code | Commit |
|---|---:|---|---|
| `OpenGrid/GridRowIdEdit` | 37 | Lecture du `FROM` découpée en fonctions courtes. | `462e073` |
| `Common/JsonWriter` | 26 | Décodeur UTF-8 et grammaire des nombres (RFC 8259) découpés selon leurs règles. | `5bc6ce0` |
| `Common/SqlNumber` | 24 | `std::array` et `bool` au lieu de tableaux bruts, même disposition mémoire (vérifiée par `static_assert`). | `72422fe` |
| `Common/SqlFormat` | 54 | Lecture des modèles par un curseur commun, tables de jetons `constexpr`, `snprintf` retiré. Puis alignement sur `TO_CHAR` (voir plus haut). | `e5d735f` |
| `Common/SqlValue` | 49 | `Compare` (complexité 88) et `ToSqlLiteral` (77) répartis par type de valeur. | `0b3a552` |
| `Common/ValueDict` | 20 | Table en `std::vector`, sondage et insertion mis en commun. | `2f8a111` |
| `Common/SqlArena` | 17 | Mémoire tenue par un `std::unique_ptr` avec libérateur dédié. | `05935b0` |
| `OpenGrid/ValueTable` | 83 | Membres initialisés à la déclaration, types dédiés pour les plages de lignes et de colonnes. | `2b63466` |
| `OpenGrid/XlsxCellMap` | 23 | Conversion de chaque type de valeur dans sa propre fonction. | `f26f2bf` |
| `OpenGrid/StringTable`, `CalcLines.h` | 22 | Macros de propriétés remplacées par des accesseurs écrits. | `d6b9782` |
| `SQLWorksheet/PlsSqlParser` (lexeur) | 35 | `EToken` devient un `enum class`. Seul changement voulu : un octet ≥ 0x80 ne passe plus par `isspace` ni `toupper`, indéfinis pour un `char` négatif. | `207bc2d` |
| `SQLWorksheet/ScriptAnalyser` | 21 | Une seule table `constexpr` des commandes SQL*Plus, d'où sont déduits les deux anciens `switch`. | `e6860a5` |
| `SQLWorksheet/PlSqlAnalyser` | 19 | Caractéristiques de chaque type d'instruction dans une table au lieu de trois `switch`. | `9b882fd` |
| `SQLWorksheet/CommandParser` | 91 | L'API POSIX de `boost::regex`, dont les expressions n'étaient jamais libérées, est remplacée par `std::regex`. | `740f22b` |
| `sqlt-launcher` (`LaunchPlan`) | 13 | Logique de lancement séparée de l'interface pour être testée. | `98b18e5` |
| `Common/PlSqlParserEx` (lexeur de l'éditeur) | 44 | Un scanner par sorte de jeton. Seul écart possible : la reconnaissance des commandes SQL*Plus ignore la casse des seules lettres ASCII, au lieu de suivre la langue du processus (`_wcsnicmp`). | `1caffae` |
| `OpenEditor/DelimitersMap`, `OpenEditor/LineTokenizer` (sortis d'`OEHelpers`) | 14 | Table des délimiteurs en `std::bitset` et vecteur trié au lieu de `FastmapW`, chargée de caractères larges (l'appelant décode l'UTF-8). Le découpeur de ligne ne lit plus le caractère qui suit la fin de la ligne. | `8e3eae9` |
| `OpenEditor/MultilineQuotesScanner` (sorti d'`OEHelpers`) | 20 | Lit les lignes par une interface au lieu de `Storage` ; état d'une fin de ligne en `QuoteState` ; réglages en chaînes larges ; table des premiers caractères au lieu de `FastmapW`. | `a3af4c8` |
| `OpenEditor/Searcher` (sorti d'`OEHelpers`) | 24 | Lit et modifie le texte par une interface au lieu de `Storage` ; même moteur (API POSIX large de Boost.Regex) ; options, mode et résultat des lots en types dédiés. | `5af9926` |
| `OpenEditor/LineId`, `OpenEditor/SequenceId` (sortis d'`OEHelpers`) | 14 | Comparaisons en `bool`, constantes `constexpr`, `assert` au lieu de `_ASSERTE` ; `Sequence` avance par `++` préfixe au lieu du postfixe sans valeur (29 appels adaptés). | `b6ba51f` |
| `OpenEditor/RandomBookmark` (sorti d'`OEHelpers`) | 11 | Bornes en constantes au lieu d'une énumération, lignes en `std::array`, `assert` au lieu de `_ASSERTE` ; le signet avance par `++` préfixe (un appel adapté). | `084df0c` |
| `OpenEditor/LineStatusMap` (sorti d'`OEHelpers`) | 10 | Lignes en `std::vector` au lieu de `Common::nvector` (même exception, même message ; plus de trace de pile en Debug pour cette exception) ; `Reset` prend une `LineWindow` (deux appels adaptés). | `233957b` |
| `OpenEditor/Position`, `OpenEditor/Square` (sortis d'`OEHelpers`) | 18 | `union` à `struct` anonyme devenues `struct` (le tableau `coordinate[]` n'avait aucun lecteur), champs à 0 par défaut, `clear()` sans `memset` ; `intersect_not_null(a, b)` devient `a.intersects(b)` (deux appels adaptés). | `83c2d68` |
| `OpenEditor/OutlineProducts` (types du repli, sortis d'`OEHelpers`) | 3 et 24 `static_assert` | `EOutlineItemType` en `enum class` (`oitBlock` devient `EOutlineItemType::Block` dans 11 fichiers, mêmes valeurs) ; valeurs par défaut des champs `depth` et `type`. | `7b34b35` |
| `OpenEditor/EditContextBase` (sorti d'`OEHelpers`) | 1 | Paramètres nommés ; destructeur, copie et déplacement protégés. | `67b061f` |
| `OpenEditor/BlockMode` (sorti d'`OEHelpers`) | 1 | `EBlockMode` en `enum class` aux valeurs fixées, renommage des usages (`ebtStream` devient `EBlockMode::Stream`). | `8e960a7` |
| `OpenEditor/IndentType` (sorti d'`OEHelpers`) | 1 | `EIndent` en `enum class` aux valeurs fixées, renommage des usages (`eiAuto` devient `EIndent::Auto`), comparaisons au réglage `int` explicites. | `6d8456f` |
| `Common/OEString` | 65 | Copies partagées par un `std::shared_ptr` jusqu'à la première modification, texte courant en `std::basic_string_view`. Seuls écarts, sur des cas qu'aucun appelant n'atteignait : une chaîne n'écrit plus dans un texte externe ni dans un tampon partagé (`assign` d'un texte plus court, `reserve`), et une source prise dans son propre texte n'est plus relue après libération. | `85f9a5f` |
| `Common/QuickArray` | 42 | Tableau sur un `std::vector`, à la croissance d'origine. Écarts : une affectation à soi-même ne vide plus le tableau, et l'ajout ou l'insertion d'un de ses propres éléments ne lit plus un tampon libéré (aucun appelant n'atteignait ces cas) ; une copie réserve exactement ses éléments ; `insert` hors limites lève « invalid QuickArray<T> subscript » au lieu de « invalid FakeArray<T> subscript ». | `a9fe644` |
| `OpenEditor/StorageString` | 12 | `ELineStatus` et `EBookmarkGroup` en `enum class`, aux mêmes valeurs. Copie et affectation par défaut, déplacement sans copie ; le paquetage d'un octet est retiré (une ligne passe de 36 à 40 octets en x64) : le `Tag` tient en quatre octets sans lui. Aucun changement de comportement. | `10f3a15` |
| `OpenEditor/TabColumns` (sorti d'`EditContext`) | 29 | Conversions entre index et colonnes, `tabify`, `untabify` et découpe de ligne sorties d'`OEContext_4.cpp` et `OEContext_5.cpp` ; `EditContext` délègue. Écarts inatteignables depuis l'éditeur : un pas de tabulation inférieur à 1 lève `std::invalid_argument` au lieu de diviser par zéro, une plage de colonnes inversée donne un texte vide au lieu d'un `append` de longueur négative, et `Tabify` ne lit plus après la fin du texte. | `9382a93` |
| `OpenEditor/LineTransforms` et `OpenEditor/LineSplitter` (sortis d'`EditContext`) | 30 | Casse, justification en colonnes et nettoyage des espaces (`OEContext_5.cpp`), découpage d'un texte collé en lignes (`getLine`, `OEContext_4.cpp`) ; `EditContext` délègue, `getLine` est retiré. Écarts inatteignables depuis l'éditeur : centrer un texte plus large que le bloc le rend rogné au lieu de lever `std::length_error`, et la suppression des espaces en trop ne lit plus après la fin d'une ligne qui finit par des espaces autres que blancs. | `cdef6b6` |
| `OpenEditor/WordBounds`, `OpenEditor/LineSorter` et `OpenEditor/CodeFragmentAligner` (sortis d'`EditContext`) | 46 | Bornes de mots (`OEContext_2.cpp` : Ctrl+Droite et Ctrl+Gauche, suppression et sélection de mot), tri des lignes (`SortFunctor`, `OEContext_3.cpp`) et alignement d'un fragment de code collé (`AlignCodeFragment`) ; `EditContext` délègue. Les deux anomalies du tri sont dans « Corrections hors revue ». Écarts inatteignables depuis l'éditeur : une clé de tri qui commence avant la colonne 1 ou de longueur négative lève `std::invalid_argument` au lieu de lire avant la ligne, et une ligne à tabulation qui contient un caractère nul avant la clé reçoit une clé vide au lieu de lever `std::length_error`. | `5767bd0` |
| `OpenEditor/OEContext.h`, `OEContext_1.cpp`, `OEContext_4.cpp` et `OEContext_5.cpp` (`EditContext` : liaison au stockage, recherche, conversions entre index et colonnes, balayage d'un bloc et outils de texte) | 48 | Fichiers stricts compilés sous GCC et Clang seulement, avec l'éditeur (`quality/strict-editor-files.txt`). Conversions typées : `inx2pos(Position)`, `pos2inx(Position, bool)`, `std::wstring_view` au lieu du couple pointeur et longueur, `adjustPosByTab(Position, TabSnap)`, `line2buff(ligne, ColumnSpan, texte, SliceFill)`, `GetScanPosition()` rend une `ScanPosition` ; 92 appels adaptés dans `OEContext_2.cpp`, `OEContext_3.cpp` et `OEView_1`, `_2`, `_4`, `_6.cpp`. Le contrôle du stockage (`_CHECK_AND_THROW_`) devient `linkedStorage()`, qui lève `std::runtime_error`, et les accesseurs en ligne de l'en-tête, qui ne le vérifiaient qu'en Debug, passent aussi par lui. `ScanAndReplaceText` confie la réécriture des lignes à `rewriteScannedLines`. Une correspondance trouvée dans un autre texte est rapportée à sa vue par `dynamic_cast`, et lève `std::logic_error` si ce texte n'a pas de vue (avant, accès par un pointeur nul). Le bloc `DEBUG_NEW` est retiré (attribution des fuites en Debug). Écarts inatteignables depuis l'éditeur, dont les appelants passent un bloc non vide et normalisé : un balayage sans bloc lit aussi sa première ligne entière (avant, rien), et un bloc aux coins inversés est lu depuis sa première ligne (avant, depuis le coin de départ). | `3e0d793` |
| `OpenEditor/OEContext_2.cpp` (`EditContext` : déplacements du curseur, mots sous un point) | 95 | Fichier strict de l'éditeur (`quality/strict-editor-files.txt`). `_CHECK_ALL_PTR_` devient `linkedStorage()`, en tête des fonctions qui changeraient le curseur avant de lire le texte. `LineWatcher` (surlignage de la ligne courante) devient explicite et non copiable. Chaque ligne est lue une fois. `MoveTo` et `AdjustPosition` partagent le bornage d'une position au texte. Le code commenté et le bloc `DEBUG_NEW` sont retirés. Écart corrigé : voir « Anomalies corrigées ». | `6dd73d7` |
| `OpenEditor/OEContextTyping.cpp` (`EditContext` : saisie, sortie d'`OEContext_3.cpp`) | 55 | Fichier strict de l'éditeur (`quality/strict-editor-files.txt`). `_CHECK_ALL_PTR_` devient `linkedStorage()`. Les primitives privées prennent des types (`Position`, `ColumnSpan`, `std::wstring_view`) au lieu de paires d'entiers ; les appels d'`OEContext_3.cpp` sont adaptés. `Backspace` est coupé en deux fonctions, son `catch (std::out_of_range)` remplacé par un contrôle d'index, et la suppression de mot à gauche et à droite partage un seul corps. Le harnais de l'éditeur reçoit la directive `.tabs`. Écart corrigé : voir « Anomalies corrigées ». | `be38116` |
| `OpenEditor/OEContextIndent.cpp` (`EditContext` : indentation, sortie d'`OEContext_3.cpp`) | 77 | Fichier strict de l'éditeur (`quality/strict-editor-files.txt`) : Tab et Maj+Tab sans sélection, Entrée en indentation automatique et intelligente, retrait d'un mot-clé fermant, indentation et désindentation de bloc. `setLineIndent` perd son paramètre de ligne, toujours celle du curseur. La recherche de l'indentation intelligente d'un langage (`FindSmartIndent`) passe dans `OESmartIndent.cpp`, que `LanguageManager::GetSmartIndent` relaie. Deux branches mortes retirées : la garde d'un pas d'indentation nul (les accesseurs bornent à 1) et le retour à 0 d'une sélection après désindentation. Comportement d'origine gardé et testé : Entrée en colonne 0 n'indente jamais la nouvelle ligne. | `3ede05e` |
| `OpenEditor/OEContextSelection.cpp` (`EditContext` : sélection et annulation, sortie d'`OEContext_3.cpp`) | 43 | Fichier strict de l'éditeur (`quality/strict-editor-files.txt`) : annuler et refaire, effacer, poser et étendre la sélection, tout sélectionner, sélectionner une ligne, étendre une sélection à des lignes entières. `_CHECK_ALL_PTR_` devient `linkedStorage()`. Annuler et refaire partagent le rétablissement de la sélection enregistrée ; effacer et poser une sélection partagent son repeint. Le code commenté d'`Undo` est retiré. Écart corrigé : voir « Anomalies corrigées ». | `7ccd23d` |

Les en-têtes communs qu'incluent ces modules (`ExceptionHelper.h`, `MyUtf.h`, `StrHelpers.h`, `QuickArray.h`, `OEString.h`, `OEHelpers.h`) ont été rendus compilables sous GCC et sans MFC, sans changement de comportement de l'application (`dbc6214`).

`StorageString` (ligne du texte de l'éditeur, avec son étiquette `Tag`) est sorti tel quel d'`OEHelpers.h` dans `OpenEditor/StorageString.h`, hors règles strictes ; `OEString.h` et `QuickArray.h` ont reçu deux corrections sans effet sous Windows pour compiler sans avertissement sous GCC (`851ad8b`).

Noms génériques des en-têtes de `Common` (2026-11-27), code déplacé tel quel et noms des fonctions et classes inchangés, chaque fichier n'incluant plus que les en-têtes de ce qu'il utilise : `PropTreePageHelpers.h` devient `PropTreeRows.h`, et le relais `OpenEditor/OEPropTreePageHelpers.h`, qui réexportait ses fonctions sous `OEPropTreePage::`, est retiré (`25ae8c9`) ; `AppUtilities` est découpé en `ComboHistory`, `FileSystemAccess`, `ClipboardTransfer` et `ResourceText`, et le `#pragma warning (disable : 4786)` de son en-tête, qui visait un avertissement de Visual C++ 6, disparaît avec lui (`26d7963`) ; `ExceptionHelper` devient `ExceptionHandling` (`c3c6edd`) ; `StrHelpers` est découpé en `Substitutor`, `StringTransforms`, `EscapeSequences` et `DisplayFormatting` (`c50093d`).

Pour compiler l'éditeur sous GCC (lot 4 du passage d'`OEContext` en strict, `ed472d9`), quelques tournures acceptées par MSVC seul sont corrigées sans effet sur l'exécutable (`typename` manquants, déclaration anticipée d'`EFileFormat` avec son type, `inline` d'une fonction appelée depuis un autre fichier, adresse de membre qualifiée dans `Properties.h`, bornes de tabulation `constexpr`), deux appels Win32 sont mis sous `#ifdef _WIN32` (`GetLocaleInfo`, `UuidCreate`), et `EditContext` passe par deux méthodes de la vue pour la barre d'état et le bip (`ShowStatus`, `Beep`), que `COEditorView` implémente par les appels d'avant.

Pour les règles strictes de ces quatre fichiers (`3e0d793`), les en-têtes non stricts qu'ils incluent sont corrigés sans effet sur l'exécutable : conversions explicites (`OEStorage.h`, `OESettings.h`, `OETemplates.h`, `VisualAttributes.h`, `OEUndo.h`, dont le `#pragma warning(disable : 4244)` disparaît), `override` et constructeurs `explicit` (`OEUndo.h`, `OEStorage.h`, `OESettings.h`, macros de `Properties.h`), membres initialisés à leur déclaration (propriétés de `Properties.h`, `Template::m_sortedList`, `UndoBase`, dont le constructeur effaçait par `memset` un objet polymorphe), ordre d'initialisation de `Template`. Dans `OEString.h`, les paramètres `str`, qui masquaient `Common::str`, sont renommés.

## Code retiré

Uniquement du code qu'aucun autre fichier n'appelait.

| Élément | Raison | Commit |
|---|---|---|
| Classe `PlSqlParser` (`Common/PlSqlParser.cpp`) | Jamais instanciée : l'éditeur utilise `PlSqlParserEx`, qui n'en dérive pas. Les types encore utilisés restent dans `PlSqlParser.h`. | `375dc66` |
| `SQLWorksheet/BindParser.{h,cpp}` | Jamais instanciée : les variables de liaison sont relevées par `ScriptAnalyser`. | `207bc2d` |
| `OCI8/Conversions.{h,cpp}` | Aucun appelant. Le code contenait deux défauts restés sans effet : écriture d'un octet après la fin d'un tampon, et indexation d'une table par un `char` signé. | `3a2b229` |
| `q_ident_char`, `CommandParser::IsEmpty/IsCompleted/IsExecutable` et quelques paramètres jamais passés | Aucun appelant. | `207bc2d`, `740f22b` |
| `DelimitersMap::Get`, `DelimitersMap::m_cszDefDelimiters`, `LineTokenizer::cbSpaceChar`, `cbVirtSpaceChar` et `cbTabChar` | Aucun appelant. | `8e3eae9` |
| Paramètre `parsingLength` de `MultilineQuotesScanner::ScanLine`, index rendus par ses `Add*Quotes`, `spair` d'`OEHighlighter.cpp` | Aucun lecteur. | `a3af4c8` |
| Paramètre `persistent` et auto-destruction de `Searcher`, seconde tentative de `Searcher::Find` | Aucun chercheur non persistant n'était attaché ; la condition de la seconde tentative valait toujours 1. | `5af9926` |
| Constructeur `LineStatusMap(int baseLine, int count)` | Aucun appelant : les vues et le harnais créent la carte vide, puis la remplissent par `Reset`. | `233957b` |
| `ConnectData::Encrypt` à l'ancien format et `entropy_fun` (`ConnectData/ConnectData2.cpp`) | Remplacés par `SecretKeyring` ; l'ancien format n'est plus que lu, pour la migration (`LegacyDecrypt`). | `9f2cc69` |
| `OpenEditor/OEHelpers.h` | Vidé par le découpage en composants ; chaque fichier inclut les en-têtes de ce qu'il utilise, et les noms que ses `using` importaient dans le namespace `OpenEditor` sont qualifiés là où ils manquaient. | `117d559` |
| `OEString::first`, `max_size`, `is_static_str`, `Common/OEString.cpp` | Aucun appelant ; le `.cpp` ne contenait qu'un namespace vide. | `85f9a5f` |
| `QuickArray::init`, `first`, `last() const`, `push_back()`, `swap`, `cut`, `free`, `extract`, `operator new`, `Common/QuickArray.cpp` (`FakeArray`) | Aucun appelant ; `FakeArray` ne servait qu'à `QuickArray`. | `a9fe644` |
| `Common/RecArray.{h,cpp}`, `ConnectData/ConnectData3.cpp` | Aucun appelant : `RecArray` n'était inclus par aucun fichier ; `ConnectData3.cpp` ne contenait que deux fonctions `static` inutilisées et l'ancien import des connexions depuis le registre, en commentaire. | `cbaebe6` |

## Changements visibles dans l'interface

Sans changement de fonctionnement :

- thème plat pour les barres d'outils, les onglets et les panneaux, sauf en contraste élevé (`9b2ea72`, `3089088`) ;
- icônes des barres d'outils redessinées en 32 bits à partir des Fluent UI System Icons, en 16 et 24 pixels (`2c8cf98`) ;
- police Segoe UI 9 pt dans les dialogues (`4649ea5`) ;
- prise en charge du DPI de l'écran principal : barres d'outils, listes d'images, gouttière de l'éditeur, grille, arbres de propriétés et largeurs de colonnes suivent l'échelle de l'écran (`3397bca`, `02faa4d`, `ad8388e`, `fa4e4ae`, `4b75380`, `a95fcb1`).

Avec un changement de fonctionnement :

- le formatage de la grille suit le `TO_CHAR` d'Oracle (voir « Anomalies corrigées ») ;
- « Exécuter dans SQL*Plus » tape le mot de passe à l'invite au lieu de le passer en argument (`010ab52`) ;
- le programme s'appelle SQLane : titre, fenêtre « À propos », exécutable `SQLane.exe`, aide `SQLane.chm`, informations de version et nouvelle icône (tuile bleue, cylindre de base de données traversé par une voie ambre, produite par `tools/app_icon.py`). Le copyright et le nom de l'auteur d'origine restent affichés. L'aide parle de SQLane, indique dans « About » qu'il s'agit d'une version modifiée et non officielle, et décrit dans « Initial setup » le nouveau dossier de réglages (`%APPDATA%\SQLane`) et leur import ; l'historique des versions de l'original (« What's new ») et les exemples du lanceur gardent le nom SQLTools. SQLane n'a pas d'installateur : il est distribué en version portable, une archive zip à décompresser où l'on veut (`__Package/do.bat` et `do_x64.bat`, par `Compress-Archive` au lieu de `pkzip25`), avec `SQLane.exe` et `SQLane.chm` sous ces noms en 32 comme en 64 bits (l'original les renommait `SQLToolsU.exe` ou `SQLTools_x64.exe`). Les scripts NSIS de l'original et leurs icônes (`InstallSQLTools14.ico`, `Uninstall.ico`, `UninstallSQLTools14.ico`) sont retirés, et `__Install` devient `__Package`. Le `sqlt-launcher.xml` de l'archive est un exemple pour SQLane (deux programmes, Instant Client 23ai et client Oracle 19c, avec des chemins à adapter et un commentaire qui décrit chaque attribut) au lieu des chemins du poste de l'auteur d'origine ;
- l'aide décrit la protection des mots de passe enregistrés (« Initial setup », « Connect Settings ») : sans mot de passe maître, le compte Windows, avec la conséquence pour une copie portable utilisée sur plusieurs postes ; elle parlait encore du mot de passe par défaut de l'original ;
- les réglages ne sont plus partagés avec le SQLTools d'origine : registre `HKCU\Software\SQLane\SQLane` au lieu de `HKCU\Software\KochWare\SQLToolsU`, dossier `%APPDATA%\SQLane` au lieu de `%APPDATA%\GNU\SQLToolsU`, type de document `SQLane.Document`, et noms propres pour l'instance unique, la classe de la fenêtre principale, la fenêtre d'automatisation et les verrous des fichiers de réglages. Au premier lancement, SQLane propose de copier les réglages de SQLTools (fichiers, sauf le dossier `Instances`, et disposition des fenêtres) ; ceux de SQLTools sont seulement lus. Sans SQLTools 2.5, l'import de l'ancienne version non Unicode (`%APPDATA%\GNU\SQLTools`) reste proposé comme à l'origine ;
- le menu Aide « SQLane on the Web » (« SQLTools on the Web » à l'origine) ouvre https://github.com/curvecoder/SQLane au lieu de www.sqltools.net, et la fenêtre « À propos » affiche cette adresse. Les messages d'erreur qui renvoyaient vers le forum de l'original ne le font plus : l'exception de dessin de la grille demande de signaler le problème sur la page des « issues » du dépôt, l'échec d'allocation d'un handle OCI indique de vérifier qu'un client Oracle de la même architecture (32 ou 64 bits) que le programme est installé, et le rapport de plantage (version 32 bits) renvoie aussi vers cette page des « issues » ;
- la fenêtre « About SQLane » dit qu'il s'agit d'une version modifiée et non officielle de SQLTools d'Aleksey Kochetov, modifiée par curvecoder depuis le 2026-11-21, et demande de signaler ses problèmes sur la page GitHub plutôt qu'à l'auteur d'origine (mention de modification datée demandée par la section 5a de la GPL version 3) ; « Development tools for Oracle 8i/9i/10g/11g/12c » devient « Development tool for Oracle databases ». Le copyright et les contributeurs d'origine restent affichés ;
- SQLane a sa propre numérotation, en version sémantique (MAJOR.MINOR.PATCH), et commence à la 1.0.0 au lieu de reprendre « 2.5 build 4 » de l'original, pour qu'on ne confonde pas les deux programmes. Le numéro de build devient le numéro de patch : le titre de la fenêtre affiche « SQLane 1.0.0 x64 » (« SQLane 2.5b4x64 » avant ; « SQLane 1.0.0 » en 32 bits), la fenêtre « À propos » et le rapport de plantage « SQLane 1.0.0 64-bit » ou « 32-bit » (« SQLane 2.5 build 4 64-bit » avant), les informations de version de l'exécutable 1.0.0.0 (« 2, 5, 0, 4 » avant) et l'aide « SQLane 1.0 ». `__Package/do.bat` et `do_x64.bat` ne prennent plus de numéro de build en argument : ils lisent la version du `SQLane.exe` compilé et produisent `SQLane_1.0.0.zip` et `SQLane_1.0.0_x64.zip` (`SQLane_25b<build>…` avant). La clé de registre de la disposition des fenêtres (`Workspace_2.5.2`) garde son nom : c'est elle que l'import des réglages de SQLTools remplit ;
- les mots de passe enregistrés sont protégés par le compte Windows quand aucun mot de passe maître n'est saisi : l'avertissement sur le mot de passe « none » disparaît, et le libellé de Connect Settings dit ce que vaut un mot de passe maître vide. `connections.xml` passe en version 2, que le SQLTools d'origine refuse ; la copie `connections.xml.v1` permet d'y revenir. Un profil dont le mot de passe enregistré est illisible reste utilisable : le dialogue le signale une fois et le mot de passe est redemandé (`0c0bfcb`, `9f2cc69`).

## Bibliothèques tierces

Aucune bibliothèque n'a été retirée : `SQLTools.vcxproj` compile les mêmes fichiers tiers qu'à l'origine. Les licences ci-dessous sont celles qu'indiquent les fichiers eux-mêmes.

| Composant | Auteur | Licence indiquée | État |
|---|---|---|---|
| `boost_1_88_0` | Boost | Boost Software License 1.0 | Intact. `CommandParser` n'utilise plus `boost::regex`, mais l'éditeur, la recherche dans les fichiers et le chargement des erreurs l'utilisent encore. |
| `libxlsxwriter` | John McNamara | BSD 2 clauses | Intact |
| `zlib` | Jean-loup Gailly, Mark Adler | Licence zlib | Intact |
| `tinyxml` | Lee Thomason | Licence zlib | Intact |
| `TextEncodingDetect` | Jonathan Bennett | Apache 2.0 | Intact |
| `Cryptography` | Brian Gladman | Licence BSD de l'auteur | Intact ; ne sert plus qu'à lire l'ancien format de `connections.xml` |
| `PropTree` | Scott Ramsay | Modification et redistribution permises si une mention de modification accompagne le copyright | **Modifié** : tailles et retraits à l'échelle de l'écran (`fa4e4ae`), mention ajoutée dans les trois fichiers touchés |
| `CTreePropSheet` | Sven Wiegand | Voir en-tête | Intact |
| `ColourPickerXP` | Zorglab | Usage commercial soumis à la permission de l'auteur | Intact |
| `CppToolTip` | Davide Calabro | Don demandé pour un usage commercial | Intact |
| `CGFileType` | Blake Miller | Voir en-tête | Intact |
| `TreeCtrlEx` | Bendik Engebretsen | Voir en-tête | Intact |
| `WinException` | Armen Hakobyan | Libre, avec demande de signaler les correctifs à l'auteur | Intact |
| `ModulVer` | Paul DiLascia | Voir en-tête | Intact |
| `DirTreeCtrl` | Non nommé ; modifié par Aleksey Kochetov | Voir en-tête | Intact |
| `FileWatch` | D'après le code de Herbert Griebel | Voir en-tête | Intact |
| `MemDC.h` | Keith Rule | Libre si le copyright est conservé | Intact |
| `XPTheme` | Pål Kristian Tønder | Voir en-tête | Intact |
| `base64` | Dominik Reichl | GPL version 2 ou ultérieure | Intact |
| `ShellContextMenu` | Non nommé | Voir en-tête | Intact |
| `CrimsonEditor`, `FileGlob`, `glob.c` | `glob.c` : Ozan S. Yigit, domaine public | — | Présents mais non compilés, comme à l'origine |

Ajouts de cette version : Fluent UI System Icons (MIT, dans l'exécutable), doctest (MIT, tests seulement), jscpd (MIT, outil de développement). Voir [NOTICE.md](../NOTICE.md).

## Outillage ajouté

Sans effet sur l'exécutable :

- un projet CMake (`CMakeLists.txt`, `CMakePresets.json`) qui compile et teste sous Windows et Linux les fichiers indépendants de MFC ; l'application reste compilée par `SQLTools.vcxproj` ;
- 54 fichiers de tests (doctest) et un corpus de référence `TO_CHAR` (`tests/oracle`) ;
- sous GCC et Clang, l'éditeur compilé hors règles strictes (`sqltools_editor` : `EditContext`, stockage, annulation, réglages, gestionnaire de langages et supports PL/SQL) sur une couche `compat/winapi` qui tient lieu de MFC et de Win32 (threads, pages de code, chemins), et les tests de l'éditeur (`sqltools_editor_tests`) avec une vue de test ; les fichiers stricts de l'éditeur (`quality/strict-editor-files.txt`), construits et jugés sous GCC et Clang ;
- `verify.ps1`, qui enchaîne formatage, recherche des `catch` vides sans commentaire (`tools/Test-EmptyCatch.ps1`), compilation sans avertissement, tests, couverture, duplication, `clang-tidy`, `cppcheck` et SonarQube ;
- les fichiers de configuration de ces outils (`.clang-format`, `.clang-tidy`, `.editorconfig`, `sonar-project.properties`, `quality/strict-files.txt`).

## Avant une publication

Points restant à régler avant de distribuer un exécutable :

- **Fenêtre « À propos »** : elle affiche le site et le copyright d'origine, mais n'indique pas qu'il s'agit d'une version modifiée. La GPL version 3 (section 5) demande des mentions visibles de la modification ; les afficher aussi dans le programme évite qu'un utilisateur prenne cette version pour l'originale.
- **Licences tierces** : la clause « usage commercial soumis à permission » de `ColourPickerXP` ajoute une restriction que la GPL ne prévoit pas. Elle figure déjà dans la distribution d'origine ; à examiner avant une diffusion large.
- **Oracle Instant Client** : sa licence est à vérifier avant de le livrer avec l'exécutable.
- **Inventaire** : régénérer [changes-inventory.md](changes-inventory.md) sur le commit publié (`tools/Export-ChangeInventory.ps1`).
