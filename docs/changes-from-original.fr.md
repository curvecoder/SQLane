# Changements par rapport à SQLTools 2.5 build 5

*English version: [changes-from-original.md](changes-from-original.md).*

Ce document décrit ce que la version modifiée change dans SQLTools 2.5 build 5 d'Aleksey Kochetov, et pourquoi. Il s'adresse aux utilisateurs de cette version comme à l'auteur d'origine, qui peut y reprendre ce qui lui serait utile.

- Base de comparaison : commit `526881c`, import des sources telles que reçues.
- Liste mesurée de chaque fichier touché : [changes-inventory.fr.md](changes-inventory.fr.md).
- Avis de licence et d'attribution : [NOTICE.fr.md](../NOTICE.fr.md).
- Les commits cités sont ceux de ce dépôt ; `git show <commit>` en donne le détail.

## Vue d'ensemble

Au commit `fb99378` (2026-11-25), sur les 2 179 fichiers d'origine (chiffres à jour dans [changes-inventory.fr.md](changes-inventory.fr.md)) :

- 2 070 sont intacts, dont 1 256 des 1 259 fichiers des bibliothèques tierces ;
- 104 sont modifiés et 5 supprimés ;
- 64 fichiers sont ajoutés : surtout des tests (29) et l'outillage de compilation et de contrôle qualité (12).

La plupart des changements de l'application relèvent de quatre catégories :

1. **Corrections d'anomalies**, chacune d'abord reproduite par un test qui échouait.
2. **Réécritures à comportement constant** de quinze modules, pour les rendre testables et lisibles. Avant chaque réécriture, des tests ont figé le comportement du code d'origine et ont dû passer sur ce code, puis sur le nouveau.
3. **Retrait de code mort** : du code qu'aucun autre fichier n'appelait.
4. **Modernisation de l'interface**, sans changement de fonctionnement.

## Anomalies corrigées

Les numéros sont ceux de la revue de code menée sur les sources d'origine, dans l'ordre croissant ; le n° 13, non reproduit, est dans « Anomalies relevées, non corrigées ». Les emplacements renvoient au code d'origine.

- **1. `Dialogs/ConnectDlg.cpp`, `ConnectData/ConnectData2.cpp`** (`8fab4fd`, `e753c8b`)
  - **Défaut :** Sans mot de passe maître saisi, les mots de passe de `connections.xml` étaient chiffrés avec le mot de passe codé en dur « none » : quiconque copiait le fichier les lisait. Le chiffrement (fcrypt, AES-256 en mode compteur) n'avait pas de contrôle d'intégrité (`fcrypt_end` jamais appelé), dérivait la clé par PBKDF2-SHA1 à 1 000 itérations et acceptait un mauvais mot de passe sur 65 536 (vérificateur de 2 octets).
  - **Correction :** Sans mot de passe maître, DPAPI sous le compte Windows ; avec un mot de passe maître, PBKDF2-HMAC-SHA256 à 600 000 itérations et AES-256-GCM par CNG. Un fichier d'origine est migré à la première ouverture du dialogue Connect, et sa copie gardée (`connections.xml.v1`). Voir [ADR 1](adr/0001-protection-des-secrets-de-connexion.md).

- **2. `OpenGrid/OciSource.cpp`** (`45edaba`)
  - **Défaut :** L'édition de la grille déduisait la colonne à modifier de l'en-tête affiché. Un alias du `SELECT` (`a AS b`) faisait écrire dans une autre colonne que celle affichée.
  - **Correction :** Les colonnes renommées par un alias sont en lecture seule ; `a AS a`, `t.a` et `t.*` restent modifiables.

- **3. `SQLWorksheet/SQLWorksheetDoc3.cpp`** (`eb16a8c`)
  - **Défaut :** « Exécuter dans SQL*Plus » passait le mot de passe Oracle en clair sur la ligne de commande, visible par les autres processus, et le répétait dans le message d'échec.
  - **Correction :** SQL*Plus démarre avec `user@alias` dans sa propre console, et SQLTools tape le mot de passe à son invite masquée.

- **4. `sqlt-launcher/sqlt-launcher.cpp`** (`fb99378`)
  - **Défaut :** Le chemin de l'exécutable était passé à `CreateProcess` sans guillemets (`a b\x.exe` lançait `a.exe`), et la configuration était d'abord cherchée dans le répertoire courant.
  - **Correction :** Chemin entre guillemets ; configuration lue seulement dans le dossier du lanceur.

- **5. `SQLWorksheet/SQLWorksheetDoc3.cpp`** (`eb16a8c`)
  - **Défaut :** « Exécuter dans SQL*Plus » ne vérifiait pas le mode lecture seule de la connexion. En pratique la commande était déjà désactivée dans ce mode.
  - **Correction :** Seconde vérification dans le gestionnaire de la commande.

- **6. `OpenGrid/GridSourceBase.cpp` (`CopyHTML`)** (`d8689aa`)
  - **Défaut :** `GlobalFree` appelé après `SetClipboardData`, alors que le presse-papiers est devenu propriétaire de la mémoire. Sans effet observé : Windows copie les données dès l'appel.
  - **Correction :** La mémoire n'est libérée que si `SetClipboardData` échoue ; `GlobalAlloc` et `GlobalLock` sont vérifiés.

- **7. `OpenGrid/OciSource.cpp`** (`77d2bcf`)
  - **Défaut :** L'édition de la grille verrouille la ligne (`SELECT … FOR UPDATE NOWAIT`) avant l'`UPDATE` d'une cellule ou le `DELETE` d'une ligne. Quand le serveur refusait l'écriture (valeur invalide, ligne fille, déclencheur), l'erreur sortait sans `ROLLBACK` : en autocommit, la ligne restait verrouillée pour les autres sessions jusqu'à une validation ou une annulation manuelle.
  - **Correction :** L'échec de l'écriture annule la transaction quand l'autocommit est actif, comme le faisait déjà le cas « pas exactement une ligne ».

- **8. `OCI8/Connect.cpp`** (`184f399`)
  - **Défaut :** Une ouverture de connexion en échec (mot de passe faux, par exemple) gardait ses handles OCI et son attache au serveur : chaque échec laissait une connexion réseau ouverte, et un processus serveur derrière elle.
  - **Correction :** L'échec termine la session éventuelle, détache le serveur et libère les handles avant de relancer l'erreur.

- **9. `OCI8/Connect.cpp`** (`12debfd`)
  - **Défaut :** La taille du tampon d'erreur était passée à `OCIErrorGet` en caractères au lieu d'octets : tout message Oracle était coupé à 255 caractères (pile d'erreurs PL/SQL incomplète). `errcode` n'était pas initialisé.
  - **Correction :** Tampon de 3 072 caractères, taille en octets ; `errcode` initialisé, message explicite sans enregistrement d'erreur.

- **10. `OCI8/Connect.cpp`** (`12debfd`)
  - **Défaut :** ORA-28001 (mot de passe expiré) était affiché comme un avertissement et la connexion se poursuivait sans session : l'appel suivant échouait avec ORA-01012.
  - **Correction :** ORA-28001 fait échouer la connexion comme les autres erreurs d'ouverture.

- **11. `sqlt-launcher/sqlt-launcher.cpp`** (`fb99378`)
  - **Défaut :** `strcmp` sur un pointeur nul quand l'attribut `default` manquait : plantage.
  - **Correction :** Un `default` absent ouvre le dialogue de choix.

- **12. `sqlt-launcher/sqlt-launcher.cpp`** (`fb99378`)
  - **Défaut :** Tableau alloué par `new[]` confié à un `unique_ptr` non tableau.
  - **Correction :** `std::vector`.

- **14. `Dialogs/ConnectDlg.cpp` (`readProfiles`)** (`0791514`)
  - **Défaut :** Après une réinitialisation du mot de passe maître (mot de passe refusé, « Try again? » Non, « reset master password? » Oui, Connect Settings), la boucle redemandait aussitôt le mot de passe qui venait d'être choisi ; une faute de frappe relançait tout le cycle.
  - **Correction :** La boucle reprend au test du nouveau mot de passe, qui réussit, et le dialogue Connect s'ouvre.

- **15. `OCI8/Connect.cpp` (`EnableOutput`, `ResetOutput`)** (`184f399`)
  - **Défaut :** La valeur « garder la taille » (`ULONG_MAX`) était comparée comme une taille : `dbms_output.enable` repartait au serveur avant chaque instruction exécutée.
  - **Correction :** Condition corrigée ; `ResetOutput`, devenu sans effet, est retiré. Comportement changé : une sortie qu'un script désactive par `dbms_output.disable` n'est plus réactivée à l'instruction suivante.

- **16. `Common/SqlFormat.cpp`** (`cd7f727`)
  - **Défaut :** Format `EEEE` : l'exposant d'un nombre inférieur à 1 était faux.
  - **Correction :** Exposant compté depuis le chiffre des unités (0,5 s'écrit avec l'exposant -1).

- **17. `Common/SqlFormat.cpp`** (`cd7f727`)
  - **Défaut :** Format `SYYYY` mal lu.
  - **Correction :** Le jeton consomme ses cinq caractères et écrit le signe comme Oracle.

- **18. `Common/SqlValue.cpp`, `Common/SqlFormat.cpp`** (`61f908c`)
  - **Défaut :** Le signe d'un décalage horaire était lu sur la seule heure : un décalage de -00:30 s'écrivait `+00:30`.
  - **Correction :** Signe lu sur l'heure et les minutes.

- **19. `Common/ValueDict.cpp`** (`a1f4161`)
  - **Défaut :** Une fois la table d'internement pleine et impossible à agrandir, l'insertion bouclait sans fin.
  - **Correction :** La table garde toujours des cases vides ; une valeur refusée est stockée sans être internée.

- **20. `Common/SqlArena.cpp`** (`561156c`)
  - **Défaut :** `Allocate` : l'arrondi d'une très grande taille débordait.
  - **Correction :** La taille est comparée à la réservation avant l'arrondi.

- **21. `Common/SqlArena.cpp`** (`561156c`)
  - **Défaut :** `Retract` acceptait une marque prise avant la réservation et rendait l'offset nul.
  - **Correction :** Une telle marque est ignorée.

- **22. `OpenGrid/ValueTable.cpp`** (`962b3ff`)
  - **Défaut :** `Reserve` sur une table qui contenait déjà des valeurs remplaçait la zone mémoire sous les cellules.
  - **Correction :** Agrandissement refusé quand la table contient des valeurs.

- **23. `OpenGrid/StringTable.cpp`** (`5bba2b8`)
  - **Défaut :** `Insert` ne vérifiait pas le numéro de ligne (comportement indéfini).
  - **Correction :** Ligne hors de la table ignorée.

- **24. `OpenGrid/CalcLines.h`** (`3635aa8`)
  - **Défaut :** Un `\r` final retirait une ligne même quand il ne suivait pas un `\n`.
  - **Correction :** Seul un `\r` qui suit un `\n` est retiré.

- **25. `OpenEditor/OEPlsSqlSyntaxImpl.inl` (`MatchesEndLabel`)** (`2db150a`)
  - **Défaut :** Le libellé d'un `END` était comparé au nom déclaré par le bloc en respectant la casse, alors qu'Oracle l'ignore pour un nom non guillemeté. Dans un paquet, `PROCEDURE Foo ... END FOO;` faisait rendre ce `END` au paquet : Find Match et le repli rattachaient la fin de la procédure au paquet.
  - **Correction :** Comparaison par la règle d'Oracle (`Common/PlSqlIdentifier.h`) : sans la casse pour un nom non guillemeté, telle qu'écrite pour un nom entre guillemets.

- **26. `SQLWorksheet/PlsSqlParser.cpp` (`PutLine`), `SQLWorksheet/PlSqlAnalyser.cpp` (`PutToken`)** (`b2f0c26`)
  - **Défaut :** Le jeton de fin de ligne gardait la longueur et la valeur du dernier jeton de la ligne, et `PlSqlAnalyser` le prenait pour un mot : `CREATE PROCEDURE hr.` suivi du nom à la ligne suivante donnait au programme le nom « HR. » au lieu de « HR.P » ; un deux-points en fin de ligne donnait une variable de liaison du même nom.
  - **Correction :** La fin de ligne est un jeton vide (longueur 0, sans valeur), que `PlSqlAnalyser` ignore comme un commentaire : le nom ou la variable est lu sur la ligne suivante.

- **27. `sqlt-launcher/sqlt-launcher.cpp`** (`fb99378`)
  - **Défaut :** Le rappel d'`EnumWindows` écrivait la fenêtre trouvée à une adresse calculée depuis l'identifiant de processus : plantage du lanceur après chaque lancement.
  - **Correction :** Structure passée au rappel. Le lanceur, qu'aucun projet ne compilait, a maintenant le sien dans `SQLTools.sln`.

- **28. `sqlt-launcher/sqlt-launcher.cpp` (éditeur de configurations)** (`8cfa3e3`)
  - **Défaut :** Supprimer un programme ne renumérotait pas les lignes suivantes de la liste : modifier ou supprimer ensuite une ligne plus bas agissait sur l'entrée suivante, ou hors de la liste pour la dernière.
  - **Correction :** Le programme est retrouvé par la position de la ligne sélectionnée.

- **29. `Common/PlSqlParserEx.cpp` (`ContinueLiteral`)** (`b38e0da`)
  - **Défaut :** Sur la ligne où un littéral multiligne (chaîne, `q'…'`, commentaire `/* */`) se ferme, la suite de la ligne était analysée comme une ligne à part : ses jetons étaient placés en colonnes comptées depuis la fermeture. Dans l'éditeur, Find Match posait le curseur trop tôt sur cette ligne ; un `/` ou un signe juste après la fermeture était pris pour une fin d'instruction ou un nombre signé.
  - **Correction :** La suite de la ligne est analysée dans la ligne entière.

- **30. `Common/PlSqlParserEx.cpp` (`LiteralEnd`)** (`b38e0da`)
  - **Défaut :** Sur une ligne de suite d'une chaîne, `''` n'était pas reconnu : le premier guillemet fermait la chaîne. Format SQL réécrivait alors `'a` / `b''c'` en `'a` / `b' 'c'`, ce qui change la chaîne et casse le code.
  - **Correction :** Le guillemet fermant est cherché par la même règle que sur la ligne qui ouvre la chaîne.

- **31. `OpenEditor/OEHelpers_2.cpp` (`MultilineQuotesScanner::buildMap`)** (`52027f6`)
  - **Défaut :** L'état d'une fin de ligne n'était enregistré que si la ligne ouvrait ou fermait des guillemets sur l'ensemble. Une ligne qui ferme un commentaire et ouvre une chaîne s'équilibre à zéro : quand la vue redessinait les lignes du dessous sans celles du dessus (après un défilement), elle les colorait en commentaire.
  - **Correction :** Toute ligne qui finit dans un autre état que celui où elle commence est enregistrée (`MultilineQuotesScanner::Rescan`).

- **32. `OpenEditor/OEHelpers_3.cpp` (`Searcher::compileExpression`)** (`ca48f16`)
  - **Défaut :** Après une expression régulière invalide, le motif en échec restait en cache et Boost le disait toujours trouvé : la recherche suivante sélectionnait la ligne entière, et « Remplacer tout » réécrivait toutes les lignes du document.
  - **Correction :** Le motif en échec n'est plus gardé ; chaque recherche signale l'erreur.

- **33. `OpenEditor/OEWorkspaceManager.cpp` (`DoSave`), `OpenEditor/RecentFileList.cpp` (`OnCloseDocument`)** (`efddb11`)
  - **Défaut :** La boucle qui enregistrait les signets numérotés s'arrêtait avant le dernier (`i < RandomBookmark::LAST`) : le signet 9 n'était jamais enregistré, ni dans un espace de travail ni dans la liste des fichiers récents, et manquait quand le fichier était rouvert.
  - **Correction :** Les deux enregistrements prennent les dix numéros (`RandomBookmarkArray::GetMarkedLines`).

Corrections hors revue, dans leur ordre de réalisation :

- **`Common/SqlFormat.cpp`** (`d9e98c0`, `61f908c`)
  - **Défaut :** Plusieurs modèles de format de la grille écrivaient un autre texte que le `TO_CHAR` d'Oracle pour le même modèle.
  - **Correction :** Formatage des nombres, des dates et des fuseaux aligné sur `TO_CHAR`, vérifié contre un corpus de 5 742 cas produit par une vraie base Oracle (`tests/oracle`). Seul écart gardé volontairement : les blancs de tête restent supprimés.

- **`Common/SqlFormat.cpp`, `OCI8`** (`843c197`)
  - **Défaut :** `FF` sans chiffre n'écrivait pas la précision de la colonne `TIMESTAMP`.
  - **Correction :** `FF` écrit autant de chiffres que la précision de la colonne.

- **`Common/SqlFormat.cpp`** (`afa2a29`)
  - **Défaut :** Avec le format de la session, `X` écrivait `.` au lieu du séparateur décimal de la session (`,` en français).
  - **Correction :** Séparateur de la session.

- **`SQLWorksheet/CommandParser.cpp` (`doVariable`)** (`f1156a2`)
  - **Défaut :** `VARIABLE x CHAR(5 x` était accepté : la taille n'était refusée que si ses deux parenthèses manquaient (`&&` au lieu de `||`).
  - **Correction :** La taille est refusée dès qu'une des deux manque (« Variable size must be in parentheses. »).

- **`OpenEditor/OpenEditorInc.rc` (dialogue New File)** (`35c73db`)
  - **Défaut :** Le texte du bouton `IDC_OENF_SUBSTITUTION`, qui ouvre le menu des champs à insérer dans le modèle, est U+FFFD dans les sources reçues ; le bouton affichait `ï¿½`.
  - **Correction :** ⮟ (U+2B9F), comme les boutons d'expressions régulières du dialogue Find (choix de l'utilisateur, le glyphe d'origine n'étant pas connu).

- **`SQLWorksheet/SQLWorksheetDoc.cpp` (`BackgroundTask_DoSqlQuickQuery`)** (`ec41cb9`)
  - **Défaut :** La requête rapide (F11) ne signalait que les erreurs Oracle : une autre, comme le refus d'une requête dont aucune colonne n'a de type affichable (`XMLTYPE` seule), laissait une grille vide sans message, sous un état qui annonçait la requête.
  - **Correction :** Toute erreur est signalée, avec la requête.

- **`SQLWorksheet/SQLWorksheetDoc.cpp` (`DoSqlQuickQuery`), `SQLWorksheet/QuickQueryStatus.{h,cpp}` (nouveaux)** (`4f0ccdf`)
  - **Défaut :** La barre d'état de la requête rapide (F11, Ctrl+F11) annonçait « Quick query from <TABLE> » : le nom de l'objet n'était remplacé que dans la requête. Visible quand la requête ne rend aucune ligne.
  - **Correction :** Elle nomme l'objet interrogé, sur une ligne même quand la sélection en compte plusieurs.

- **`OpenEditor/OEContext_3.cpp` (`SortFunctor`)** (`32ee06b`)
  - **Défaut :** En ordre décroissant, le comparateur du tri rendait `!least(e1, e2)` : vrai pour une ligne comparée à elle-même, il ne respectait pas l'ordre strict qu'exige `std::sort` (comportement indéfini, lecture hors limites possible).
  - **Correction :** `least(e2, e1)` : même ordre pour des lignes distinctes, les lignes de même clé restent de la dernière à la première (`LineSorter`).

- **`OpenEditor/OEContext_3.cpp` (`EditContext::Sort`)** (`32ee06b`)
  - **Défaut :** Une ligne à tabulation dont la colonne de début de clé dépassait sa longueur brute, mais pas sa longueur développée, recevait une clé vide et se triait en tête.
  - **Correction :** La clé est lue sur la ligne développée, comme pour les lignes plus longues (correction choisie par l'utilisateur).

- **`OpenEditor/OEContext_2.cpp` (`EditContext::MoveTo`)** (`437f7e1`)
  - **Défaut :** Sans « curseur au-delà de la fin de ligne » ni « au-delà de la fin du fichier », une position sous la dernière ligne ramenait le curseur sur la dernière ligne mais bornait sa colonne par la longueur de la ligne demandée, hors du texte, donc 0. Inatteignable avec les réglages livrés, qui autorisent les deux.
  - **Correction :** La colonne est bornée par la longueur de la ligne d'arrivée, comme dans `AdjustPosition`.

- **`OpenEditor/OEContext_3.cpp` (`space4insertion`, devenu `TabColumns::Padding`)** (`2d2af3c`)
  - **Défaut :** Avec les tabulations gardées (« Tab expand » désactivé), les blancs insérés pour atteindre une colonne comptaient depuis le début de sa cellule de tabulation et non depuis la colonne de départ, quand les deux étaient dans la même cellule : blancs en trop en tapant au-delà de la fin d'une ligne, avec Tab et avec l'indentation d'un bloc ; en refrappe, blancs laissés après le caractère tapé en fin de ligne ; Suppr au-delà de la fin effaçait un de ces blancs au lieu de joindre la ligne suivante.
  - **Correction :** Les espaces comptent depuis la colonne de départ quand aucun arrêt de tabulation ne les en sépare.

- **`OpenEditor/OEAutocompleteCtrl.cpp` (`CheckMatch`)** (`fa91c8f`)
  - **Défaut :** La liste d'autocomplétion se ferme quand le curseur quitte le mot qu'elle complète, mais la condition comparait la ligne du début du mot à elle-même : seul un changement de colonne la fermait. Après un Retour arrière en début de ligne, ou une flèche vers une autre ligne, à la même colonne, la liste restait ouverte sous l'ancienne ligne.
  - **Correction :** La liste se ferme dès que le début du mot change de position, ligne ou colonne.

- **`OpenEditor/OEContext_3.cpp` (`EditContext::Redo`)** (`57fbf42`)
  - **Défaut :** Après avoir rétabli la sélection de l'action refaite, `Redo` rappelait `SetSelection` avec la sélection enregistrée. Sans effet sur une sélection non vide ; pour une sélection vide (refaire une suppression de bloc), l'ancre vide passait de l'ancienne fin à la position enregistrée et sa ligne était repeinte une fois de trop.
  - **Correction :** Appel répété retiré : la sélection est rétablie une fois, comme dans `Undo`.

- **`OpenEditor/OEContext_3.cpp` (`EditContext::InsertBlock`)** (`5c4be3c`)
  - **Défaut :** En mode colonne, coller un texte vide (presse-papiers dont le texte est vide) faisait remonter le curseur d'une ligne et sélectionnait de la ligne du curseur à celle du dessus ; depuis la ligne 0, le calcul tombait sur la ligne -1.
  - **Correction :** Un collage vide en colonne ne fait plus rien : texte, curseur et sélection inchangés.

- **`OpenEditor/OEView_1.cpp` (`COEditorView::OnChar`)** (`b764aa0`)
  - **Défaut :** En mode d'édition en colonnes, le caractère tapé sur une sélection en colonnes était réduit à un `char` avant d'être écrit sur chaque ligne : tout caractère hors ASCII (`é`, `ç`, `€`) devenait un autre caractère.
  - **Correction :** Le caractère est passé tel quel, comme pour la saisie hors colonnes.

- **`OpenEditor/OEContext_3.cpp` (`EditContext::FindMatch`)** (`add336a`)
  - **Défaut :** Find Match sur une paire cassée (une parenthèse fermée par un crochet) affichait « Match brocken. » dans la barre d'état.
  - **Correction :** « Match broken. » (correction choisie par l'utilisateur).

- **`MetaDictionary/TextOutput.cpp` (`TextOutput::SafeWriteDBName`)** (`f97fed9`)
  - **Défaut :** Un nom qui est un mot-clé SQL n'était jamais mis entre guillemets dans le DDL : la recherche visait le groupe de mots-clés 0, qui est « Operators » dans `languages.xml`. Une colonne créée `"DATE"` était écrite `DATE` (DDL invalide), ou `date` avec les noms en minuscules.
  - **Correction :** Le groupe « SQL Keywords » est cherché par son nom ; `PUBLIC` reste sans guillemets et en majuscules (correction choisie par l'utilisateur).

- **`MetaDictionary/TextOutput.cpp` (`TextOutputInMEM::TrimRight`)** (`f97fed9`)
  - **Défaut :** Un texte fait seulement de caractères à retirer en gardait le premier ; `MetaObjects.cpp` teste ensuite la longueur du texte des partitions pour décider de l'écrire.
  - **Correction :** Le texte devient vide (correction choisie par l'utilisateur).

- **`MetaDictionary/MetaDictionary.cpp` (`Dictionary::LookupIndex`, `LookupConstraint` et `LookupTrigger` par clé entière)** (`9c449d1`)
  - **Défaut :** Une clé absente levait `XNotFound` avec un message lu dans un tampon non initialisé : le nom cité était faux.
  - **Correction :** Le message cite la clé cherchée (correction approuvée par l'utilisateur).

- **`MetaDictionary/MetaObjects.cpp` (`write_text_block`)** (`6424bae`)
  - **Défaut :** En mode SQL*Plus, la longueur reçue (sans les blancs de fin) était ignorée et le texte entier relu : les lignes blanches de fin d'un corps de trigger, de vue ou de code PL/SQL étaient écrites avant `/`.
  - **Correction :** Seul le texte sans ses blancs de fin est écrit (correction choisie par l'utilisateur).

- **`MetaDictionary/MetaObjects.cpp` (`Grant::Write`, privilège `ENQUEUE`)** (`6424bae`)
  - **Défaut :** L'appel à `Dbms_Aqadm.Grant_Queue_Privilege` recevait un quatrième argument vide (`'HR','', FALSE);`) et n'était pas suivi d'un saut de ligne : la commande suivante restait sur la même ligne.
  - **Correction :** Écrit comme `DEQUEUE` : trois arguments et l'option, puis un saut de ligne (correction choisie par l'utilisateur).

- **`MetaDictionary/MetaObjects.cpp` (`skip_space_and_comments`)** (`6424bae`)
  - **Défaut :** Un commentaire non fermé en fin de texte (`/* x`, ou `-- x` sans saut de ligne) faisait lire au-delà de la fin du texte.
  - **Correction :** La lecture s'arrête à la fin du texte (correction choisie par l'utilisateur).

- **`MetaDictionary/MetaObjects.cpp` (`Index::WriteIOTClause`)** (`3f1c43c`)
  - **Défaut :** Le DDL d'une table organisée en index non partitionnée perdait sa compression de clé (`COMPRESS 1`) : lue dans le dictionnaire, elle n'était écrite que pour une table partitionnée.
  - **Correction :** `COMPRESS` est écrit après le stockage dans les deux cas ; une base antérieure à 8i, sans compression, n'est pas touchée (correction choisie par l'utilisateur).

- **`MetaDictionary/MetaObjects.cpp` (`DBLink::Write`)** (`3f1c43c`)
  - **Défaut :** Un lien avec utilisateur sans hôte laissait le retrait augmenté de deux espaces pour la suite du DDL ; un lien avec hôte seul écrivait trois espaces avant `USING`.
  - **Correction :** Le retrait est rétabli après la clause et `USING` prend le retrait de la ligne (correction choisie par l'utilisateur).

- **`MetaDictionary/MetaObjects.cpp` (`DBLink::Write`, ligne `PROMPT`)** (`3f1c43c`)
  - **Défaut :** Le `PROMPT` citait le propriétaire (`PUBLIC.REMOTE`, ou `SCOTT.REMOTE` avec l'option du nom de schéma) alors que l'instruction, à juste titre, n'en écrit jamais : un lien se crée dans le schéma de la session.
  - **Correction :** Le `PROMPT` écrit le nom seul, comme l'instruction (correction choisie par l'utilisateur).

- **`OCI8/Datatypes.cpp` (`TimestampVar::GetValue`)** (`d6c5b31`)
  - **Défaut :** Quand le fichier de fuseaux horaires du client Oracle est plus ancien que celui du serveur (Instant Client 19 face à une base 26ai ou à une Autonomous Database), une valeur `TIMESTAMP WITH TIME ZONE` ou `WITH LOCAL TIME ZONE` stockée avec une région nommée (`UTC`, `EUROPE/PARIS`, dates du planificateur comme `dba_scheduler_job_run_details.actual_start_date`) arrêtait la lecture sur ORA-01805 : `OCIDateTimeGetTimeZoneOffset` refuse d'en donner le décalage. La grille ne gardait qu'une ligne vide.
  - **Correction :** Après ce refus, le décalage de la colonne est relu dans le texte `TZH:TZM` que rend le client (`Common/TimeZoneOffsetParser`, nouveau) ; les autres erreurs arrêtent la lecture comme avant.

- **`MetaDictionary/MetaObjects.cpp` (`Table::WriteDefinition`, commentaires en fin de colonne)** (`1752f50`)
  - **Défaut :** Un commentaire de table ou de colonne sur plusieurs lignes s'écrivait tel quel après `--` : ses lignes suivantes devenaient du code et le DDL ne s'exécutait plus.
  - **Correction :** Les sauts de ligne de la remarque deviennent des espaces ; `COMMENT ON` garde le texte entier (correction choisie par l'utilisateur).

- **`MetaDictionary/MetaObjects.cpp` (`Table::writeColumns`, `writePartitions`, `writeSubpartitions`)** (`1752f50`)
  - **Défaut :** L'alignement comptait le nom sans ses guillemets : après un nom entre guillemets (`"Mixed"`), les types des colonnes, les remarques et les clauses `VALUES` des partitions et sous-partitions étaient décalés de deux.
  - **Correction :** L'alignement compte le nom tel qu'il est écrit (correction choisie par l'utilisateur).

- **`MetaDictionary/MetaObjects.cpp` (`Table::WriteComments`)** (`1752f50`)
  - **Défaut :** Une ligne vide était écrite dès que la table avait des colonnes, même sans commentaire de colonne : deux lignes vides en fin du DDL de presque toute table.
  - **Correction :** La ligne vide ne suit que des commentaires de colonne (correction choisie par l'utilisateur).

- **`MetaDictionary/MetaObjects.cpp` (`Table::WriteDefinition`, option « clause de stockage substituée »)** (`1752f50`)
  - **Défaut :** `&table_st` remplaçait tout ce qui suit les colonnes : une table en cluster perdait `CLUSTER`, une table organisée en index `ORGANIZATION INDEX` et son débordement, une table partitionnée ses partitions, et `CACHE` disparaissait.
  - **Correction :** La variable ne remplace que le stockage de la table, celui du segment d'index pour une table organisée en index ; l'organisation, le cluster, les partitions et `CACHE` restent ; une table en cluster, sans stockage propre, n'en reçoit pas (correction choisie par l'utilisateur).

- **`MetaDictionary/MetaIndex.cpp` (`LongestName`, `WriteValues`)** (`d92ff37`)
  - **Défaut :** Comme celles d'une table avant `1752f50`, les clauses `VALUES` des partitions et sous-partitions d'un index s'alignaient sur la longueur du nom sans ses guillemets : décalage de deux après un nom entre guillemets (`"p_Low"`).
  - **Correction :** L'alignement compte le nom tel qu'il est écrit (correction choisie par l'utilisateur).

- **`MetaDictionary/MetaObjects.cpp` (`View::Write`, commentaires en fin de colonne)** (`501f4d0`)
  - **Défaut :** Comme pour les tables avant `1752f50` : un commentaire de vue ou de colonne de vue sur plusieurs lignes s'écrivait tel quel après `--`, ses lignes suivantes devenaient du code ; les remarques s'alignaient sur le nom de colonne sans ses guillemets, décalées de deux après `"Mixed"`.
  - **Correction :** Les sauts de ligne de la remarque deviennent des espaces, `COMMENT ON` garde le texte entier ; l'alignement compte le nom tel qu'il est écrit (correction choisie par l'utilisateur).

- **`MetaDictionary/MetaObjects.cpp` (`View::Write`, `WITH CHECK OPTION` et `WITH READ ONLY`)** (`501f4d0`)
  - **Défaut :** Le texte de la vue, lu dans `USER_VIEWS`, finit par l'option sans le nom de sa contrainte ; le DDL ajoutait `CONSTRAINT <nom de la vue>` : nom faux pour une contrainte nommée, contrainte nommée d'après la vue pour une contrainte générée (`SYS_C…`).
  - **Correction :** Le nom réel est écrit s'il a été donné à la création, sur la ligne de l'option comme Oracle l'écrit (`WITH CHECK OPTION CONSTRAINT x`), rien s'il a été généré : Oracle en génère un nouveau (correction choisie par l'utilisateur, vérifiée par aller-retour `DBMS_METADATA.GET_DDL`).

- **`MetaDictionary/MetaObjects.cpp` (`JavaSource::Write`, ligne `PROMPT`)** (`501f4d0`)
  - **Défaut :** `PROMPT CREATE OR REPLACE JAVA SOURCE JAVA SOURCE x` : le type était écrit deux fois.
  - **Correction :** Le type n'est écrit qu'une fois (correction choisie par l'utilisateur).

- **`MetaDictionary/MetaObjects.cpp` (`Type::WriteAsIncopmlete`, extraction de schéma, `Types.sql`)** (`501f4d0`)
  - **Défaut :** Le test « AS TABLE » comparait `sizeof(pszBuff)-1` caractères (taille d'un pointeur, 7 en x64) au lieu de 5 : il échouait toujours, et la déclaration incomplète `CREATE OR REPLACE TYPE x;` était écrite aussi pour un type `AS TABLE OF`.
  - **Correction :** Le mot `TABLE` est comparé en entier : un type table imbriquée ne reçoit plus de déclaration incomplète. Méthode renommée `Type::WriteAsIncomplete` (correction choisie par l'utilisateur).

- **`OpenEditor/OEUndo.cpp` (`UndoStack::removeAllAbove`)** (`24741bc`)
  - **Défaut :** Après une sauvegarde, une annulation puis une nouvelle saisie, la recherche de l'action sauvegardée parmi les actions annulées qu'efface la saisie s'arrêtait avant la plus basse : l'action sauvegardée, juste au-dessus de la position courante, n'était pas vue. En annulant ensuite toute la saisie, le texte différait du fichier sauvegardé et l'indicateur de modification s'éteignait.
  - **Correction :** La recherche couvre toutes les actions effacées : le texte reste marqué modifié.

- **`OpenEditor/OEUndo.cpp` (`UndoStack::m_saved`)** (`24741bc`)
  - **Défaut :** La position sauvegardée était gardée par l'adresse de son action. Une fois l'action effacée, l'allocateur pouvait rendre la même adresse à l'action suivante, prise alors pour la position sauvegardée : texte modifié affiché comme non modifié.
  - **Correction :** La position sauvegardée est repérée par un numéro d'ordre que la pile ne réutilise jamais.

- **`OpenEditor/OEUndo.cpp` (`UndoStack::AppendOnInsert`)** (`24741bc`)
  - **Défaut :** Un caractère tapé juste après la sauvegarde s'ajoutait à l'action de saisie sauvegardée : le texte restait affiché non modifié, et Annuler retirait aussi les caractères tapés avant la sauvegarde.
  - **Correction :** L'action sauvegardée n'est plus prolongée : le caractère ouvre une nouvelle action, le texte est marqué modifié, et Annuler revient au texte sauvegardé.

- **`OpenEditor/OEStorage.cpp` (`Storage::SetText`)** (`85bda11`)
  - **Défaut :** Un texte d'une seule ligne terminée par un saut de ligne (`a` puis CR LF) se chargeait sans la ligne vide finale, au premier chargement comme au rechargement d'un fichier modifié à l'extérieur : la fin de ligne était perdue, et l'enregistrement suivant écrivait le fichier sans elle. Un texte de plusieurs lignes n'était pas touché.
  - **Correction :** La ligne vide finale est ajoutée dès qu'un saut de ligne termine le texte.

- **`OpenEditor/OEStorage.cpp` (`Delete`, `MergeLines`, `DeleteLinePart`, `ReplaceLinePart`)** (`85bda11`)
  - **Défaut :** La colonne, comptée en caractères, était comparée à la longueur de la ligne en octets. Sur une ligne qui contient un caractère de plusieurs octets (`é` en UTF-8) : Suppr en fin de ligne ne joignait pas la ligne suivante, annuler une jonction de lignes recoupait la ligne au mauvais endroit, et une suppression ou un remplacement qui commence après le dernier caractère enregistrait une action vide ou modifiait la ligne.
  - **Correction :** Les colonnes sont comparées au nombre de caractères de la ligne, comme sur une ligne ASCII.

- **`OpenEditor/OEStorage.cpp` (`ConvertToCodepage`)** (`85bda11`)
  - **Défaut :** La conversion vers la code page courante (ajout ou retrait du BOM d'un fichier UTF-8) empilait deux actions d'annulation sans effet.
  - **Correction :** La conversion ne fait rien quand la code page ne change pas.

- **`OpenEditor/OEStorage.cpp` (`PreviousBookmark`)** (`85bda11`)
  - **Défaut :** La recherche du signet précédent s'arrêtait avant la première ligne : un signet posé sur la ligne 1 n'était jamais atteint par « signet précédent » depuis une ligne au-dessous, la recherche repartait de la fin du texte.
  - **Correction :** La première ligne est examinée.

- **`OpenEditor/OEStorage.cpp` (`RemoveAllBookmark`)** (`85bda11`)
  - **Défaut :** Sans aucun signet, les vues étaient averties d'un changement des lignes -1 à -1.
  - **Correction :** Les vues ne sont averties que si un signet a été retiré.

- **`OpenEditor/OEStorage.cpp` (`UnlinkContext`)** (`85bda11`)
  - **Défaut :** Retirer une vue que le texte ne connaissait pas lisait l'élément après la fin de la liste des vues.
  - **Correction :** La vue inconnue est ignorée.

- **`OpenEditor/OESettings.cpp` (`SettingsManager::CreateClass`)** (`de8d9a4`)
  - **Défaut :** Une classe créée par `CreateClass` ne prenait pas les valeurs par défaut des classes : seul le lecteur du fichier de réglages les donnait. Elle avait une tabulation de 0, des délimiteurs et des extensions vides. L'application n'appelle pas `CreateClass` (seuls les tests le font) : sans effet visible.
  - **Correction :** Les valeurs par défaut sont les initialiseurs des membres : toute classe neuve les a.

- **`OpenEditor/OESettings.cpp` (marges d'impression)** (`de8d9a4`)
  - **Défaut :** Les réels du fichier de réglages étaient écrits par `_gcvt` et relus par `atof`, qui suivent la locale de l'application (`setlocale(LC_ALL, GetLocale())` après le premier chargement). Avec une locale à virgule, une marge de 5,5 s'écrivait « 5,5 » et se relisait 5 au démarrage suivant. Relevé à la lecture du code, non reproduit : aucune locale à virgule sous WSL pour un test.
  - **Correction :** Les réels s'écrivent et se lisent toujours avec un point, quelle que soit la locale ; un nombre entier garde son point final (« 20. »), comme l'écrivait `_gcvt`.

- **`OpenEditor/OESettings.cpp` (`SettingsManager::operator=`)** (`de8d9a4`)
  - **Défaut :** Recopier un gestionnaire dans un autre qui n'avait pas le même nombre de classes copiait d'abord les réglages globaux et les modèles, puis levait l'exception « illegal assigment » : le gestionnaire restait à moitié recopié.
  - **Correction :** Le nombre de classes est vérifié avant toute copie.

- **`MetaDictionary/Loader_Cluster.cpp` (colonnes de clé)** (`989be82`)
  - **Défaut :** L'échelle d'une colonne de clé d'un cluster était lue dans la colonne de la précision : une clé `NUMBER(10,2)` s'écrivait `NUMBER(10,10)` dans le DDL du cluster.
  - **Correction :** L'échelle est lue dans `data_scale`.

- **`MetaDictionary/Loader_PLSCode.cpp` (ligne de source relue)** (`989be82`)
  - **Défaut :** Une ligne de source trop longue pour le tampon est relue seule dans un tampon de 4 Ko ; le contrôle portait sur la colonne 0 (le propriétaire) au lieu du texte, et le résultat de la relecture n'était pas regardé : une ligne de plus de 4 Ko était gardée tronquée sans erreur.
  - **Correction :** La relecture lève « Code loading error » quand la ligne a disparu ou dépasse 4 Ko.

- **`MetaDictionary/Loader_Index.cpp` (partitionnement d'un index)** (`b5056b6`)
  - **Défaut :** Le type de sous-partitionnement d'un index était lu dans la colonne du type de partitionnement : un index partitionné par plages sans sous-partitions passait pour sous-partitionné par plages, et la requête des sous-partitions partait pour rien. Aucun effet constaté sur le DDL écrit : seul un index global, qu'Oracle ne sous-partitionne pas, lit ce type à l'écriture.
  - **Correction :** Le type est lu dans `subpartitioning_type`, comme pour les tables.

- **`App/ConnectionTasks.cpp` (invite du mot de passe)** (`c97f544`)
  - **Défaut :** Pour une connexion directe sans mot de passe enregistré, l'invite collait l'utilisateur à l'hôte : `Enter password for "sqlt_testlocalhost:1521:FREEPDB1":`.
  - **Correction :** L'invite sépare l'utilisateur de la cible par `@`, comme pour un alias TNS : `"sqlt_test@localhost:1521:FREEPDB1"`. La construction de l'invite est dans `ConnectData/PasswordPrompt`, couverte par des tests.

- **`SQLWorksheet/ExplainPlanView2.cpp` (`OnContextMenu`)** (`5c566bb`)
  - **Défaut :** Dans le menu contextuel du plan d'exécution, Copy, Open in Editor et Export restaient grisés même avec un plan affiché : la vue charge son propre menu sans faire passer les gestionnaires de mise à jour, et MFC ne le fait pas pour un menu dont la vue est propriétaire.
  - **Correction :** La boucle de mise à jour de `GridView::OnContextMenu` devient `GridView::UpdatePopupMenuState`, appelée aussi par le menu du plan ; les trois entrées, et « Copy as Markdown », sont actives dès que le plan a des lignes.

- **`SQLWorksheet/ExplainPlanView2.cpp` (`OnContextMenu`, au clavier)** (`5ee628a`)
  - **Défaut :** Ouvert au clavier alors que la ligne courante du plan était hors de vue, le menu prenait le début vertical de la zone de données pour abscisse et gardait -1 pour ordonnée : il s'ouvrait au-dessus de la vue.
  - **Correction :** Le début vertical va dans l'ordonnée, comme dans la grille : le menu s'ouvre au coin des données.

- **`SQLWorksheet/ExplainPlanView2.cpp` (`OnContextMenu`, entrées au clavier)** (`d16c2a7`)
  - **Défaut :** Ouvert au clavier, le menu du plan perdait toujours Find Object et Copy : la marque du clavier (-1,-1) était testée comme un clic hors des données.
  - **Correction :** Au clavier, le menu est celui d'une ligne de données, qui agit sur la ligne courante, comme dans la grille.
- **`ConnectData/ConnectDataXmlStreamer.cpp` (`write`), `ConnectData/ConnectData.cpp` (`ChangePassword`)**
  - **Défaut :** Deux profils de même signature (utilisateur et alias, ou utilisateur, hôte, port et SID), que l'original laisse exister dans `connections.xml`, s'écrivaient tous deux dans le premier élément : l'un écrasait l'autre, et le second élément gardait sa valeur précédente. Après la migration des mots de passe, ce second élément restait au format de SQLTools ; définir ensuite un mot de passe maître échouait sur « Master password is invalid. », sans moyen d'en sortir depuis l'interface.
  - **Correction :** Chaque profil retrouve son propre élément, le n-ième profil d'une signature allant au n-ième élément de cette signature (`ConnectProfiles::AssignElements`, testé). Une valeur restée au format de SQLTools dans un fichier migré se distingue d'un mauvais mot de passe (`OpenFailure::LegacyNotAccepted`) : au changement de mot de passe maître, le profil perd son mot de passe enregistré, qui sera redemandé à la connexion, au lieu de bloquer le changement.
- **`OpenEditor/OEContextBulk.cpp` (`EditContext::FindMatch`, `GetMatchInfo`)**
  - **Anomalie :** Find Match, et le surlignage de la paire correspondante, dans un document vide s'arrêtaient sur une erreur « QuickArray » (indice hors bornes) : le support du langage lisait la ligne 0 d'un texte qui n'en a pas.
  - **Correction :** Au-delà de la dernière ligne, Find Match affiche « Match not found. » et le surlignage ne trouve rien (testé).
- **`Markdown/MarkdownPreviewWnd.cpp` (`ShowMarkdownPreview`), `Markdown/PreviewTabPlacement.cpp`**
  - **Anomalie :** Un nouvel onglet se place à la fin de la barre, et « Refresh data » ferme puis rouvre l'onglet d'éditeur du rapport, qui venait alors après son aperçu : l'aperçu était tout à droite, puis reculait d'une place vers la gauche au premier « Refresh data ».
  - **Correction :** À chaque affichage, l'onglet d'aperçu est placé juste après l'onglet de son document, dans le même groupe d'onglets (`PreviewTabDestination`, testé) ; un aperçu glissé dans un autre groupe y reste.
- **`App/SQLTools.cpp` (`InitInstance`), `App/SQLTools_2.cpp` (`HandleAnotherInstanceRequest`), `App/MainFrm.cpp`**
  - **Anomalie :** La ligne de commande était traitée par un message posté au thread, sans fenêtre. Quand un SQLane démarrait après l'arrêt brutal d'un autre, la question « Terminated program snapshot ... found in Backup folder! Would you like to restore it? » s'ouvrait avant la lecture de ce message, et la boucle modale de la question le perdait : `/profile` (un double-clic dans SQLane Hub), `/connect` et les fichiers à ouvrir étaient ignorés, sans Script 1 ni boîte Connect. La même perte pouvait toucher la ligne de commande transmise par une autre instance.
  - **Correction :** Le message est posté à la fenêtre principale (`UM_COMMAND_LINE_PROCESS`), qu'une boucle modale distribue ; la boîte Connect, et le mot de passe maître quand il y en a un, s'ouvrent maintenant d'abord, puis la question de restauration (vérifié avec le Hub après l'arrêt forcé d'un SQLane).
- **`Common/MyUtf.h` (`is_right_to_left_lang`)**
  - **Défaut :** La fonction comptait la plage du vieux perse (U+103A0 à U+103DF) parmi les écritures de droite à gauche, alors que cette écriture va de gauche à droite (classe bidi Unicode L). Sous Windows la comparaison ne pouvait jamais être vraie, un `wchar_t` UTF-16 ne contenant pas de point de code hors du plan de base ; la construction du cœur par clang-cl l'a signalé.
  - **Correction :** La plage est retirée ; l'application sous Windows se comporte comme avant (testé).

## Anomalies relevées, non corrigées

Relevées pendant la revue ou la réécriture, encore présentes dans cette version. Elles sont listées pour qu'un lecteur, l'auteur d'origine compris, puisse les vérifier.

- **13. `OCI8/Connect.cpp`** : Signalée par la revue : identifiant de connexion UTF-16 copié comme du texte 8 bits. Non reproduite : avec Instant Client 19, `OCI_ATTR_INSTNAME` arrive en texte 8 bits correct. Laissée en l'état, une conversion depuis l'UTF-16 casserait la valeur sur ce client.
- **`MetaDictionary/MetaIndex.cpp` (`WritePartitioningHeader`)** : Un index global partitionné par liste sans colonne de clé s'écrit `PARTITION BY LIST ("")`. Oracle n'accepte pas d'index global partitionné par liste : le cas ne vient pas d'une base (relevé, gardé tel quel par choix de l'utilisateur).
- **`MetaDictionary/MetaTable.cpp` (`Measure`)** : Dans une table organisée en index, la dernière colonne prend la virgule qui la sépare de la clé primaire, que la largeur des remarques ne compte pas : avec « commentaires en fin de colonne » et une position de remarque petite, la remarque de cette colonne, si elle est la plus longue, se colle à la virgule (`NOT NULL,-- x`). Cosmétique.

## Code réécrit à comportement constant

Chaque module ci-dessous a d'abord reçu des tests de caractérisation, verts sur le code d'origine, puis a été réécrit jusqu'à passer les règles strictes du projet (formatage, `clang-tidy` et `cppcheck` sans avertissement, couverture de tests). Les API publiques n'ont changé que lorsque c'était nécessaire, et tous les appelants ont été adaptés dans le même commit.

- **`OpenGrid/GridRowIdEdit`** (`18dd153`)
  - **Tests de caractérisation :** 37
  - **Changements dans le code :** Lecture du `FROM` découpée en fonctions courtes.

- **`Common/JsonWriter`** (`ca052bd`)
  - **Tests de caractérisation :** 26
  - **Changements dans le code :** Décodeur UTF-8 et grammaire des nombres (RFC 8259) découpés selon leurs règles.

- **`Common/SqlNumber`** (`d6f1ade`)
  - **Tests de caractérisation :** 24
  - **Changements dans le code :** `std::array` et `bool` au lieu de tableaux bruts, même disposition mémoire (vérifiée par `static_assert`).

- **`Common/SqlFormat`** (`d0f269a`)
  - **Tests de caractérisation :** 54
  - **Changements dans le code :** Lecture des modèles par un curseur commun, tables de jetons `constexpr`, `snprintf` retiré. Puis alignement sur `TO_CHAR` (voir plus haut).

- **`Common/SqlValue`** (`028ce53`)
  - **Tests de caractérisation :** 49
  - **Changements dans le code :** `Compare` (complexité 88) et `ToSqlLiteral` (77) répartis par type de valeur.

- **`Common/ValueDict`** (`810432a`)
  - **Tests de caractérisation :** 20
  - **Changements dans le code :** Table en `std::vector`, sondage et insertion mis en commun.

- **`Common/SqlArena`** (`e638cce`)
  - **Tests de caractérisation :** 17
  - **Changements dans le code :** Mémoire tenue par un `std::unique_ptr` avec libérateur dédié.

- **`OpenGrid/ValueTable`** (`bcddbcf`)
  - **Tests de caractérisation :** 83
  - **Changements dans le code :** Membres initialisés à la déclaration, types dédiés pour les plages de lignes et de colonnes.

- **`OpenGrid/XlsxCellMap`** (`bb1a6d7`)
  - **Tests de caractérisation :** 23
  - **Changements dans le code :** Conversion de chaque type de valeur dans sa propre fonction.

- **`OpenGrid/StringTable`, `CalcLines.h`** (`5dd39e7`)
  - **Tests de caractérisation :** 22
  - **Changements dans le code :** Macros de propriétés remplacées par des accesseurs écrits.

- **`SQLWorksheet/PlsSqlParser` (lexeur)** (`91139e4`)
  - **Tests de caractérisation :** 35
  - **Changements dans le code :** `EToken` devient un `enum class`. Seul changement voulu : un octet ≥ 0x80 ne passe plus par `isspace` ni `toupper`, indéfinis pour un `char` négatif.

- **`SQLWorksheet/ScriptAnalyser`** (`f7fd3dc`)
  - **Tests de caractérisation :** 21
  - **Changements dans le code :** Une seule table `constexpr` des commandes SQL*Plus, d'où sont déduits les deux anciens `switch`.

- **`SQLWorksheet/PlSqlAnalyser`** (`0efb14e`)
  - **Tests de caractérisation :** 19
  - **Changements dans le code :** Caractéristiques de chaque type d'instruction dans une table au lieu de trois `switch`.

- **`SQLWorksheet/CommandParser`** (`7a47905`)
  - **Tests de caractérisation :** 91
  - **Changements dans le code :** L'API POSIX de `boost::regex`, dont les expressions n'étaient jamais libérées, est remplacée par `std::regex`.

- **`sqlt-launcher` (`LaunchPlan`)** (`fb99378`)
  - **Tests de caractérisation :** 13
  - **Changements dans le code :** Logique de lancement séparée de l'interface pour être testée.

- **`Common/PlSqlParserEx` (lexeur de l'éditeur)** (`296c3b3`)
  - **Tests de caractérisation :** 44
  - **Changements dans le code :** Un scanner par sorte de jeton. Seul écart possible : la reconnaissance des commandes SQL*Plus ignore la casse des seules lettres ASCII, au lieu de suivre la langue du processus (`_wcsnicmp`).

- **`OpenEditor/DelimitersMap`, `OpenEditor/LineTokenizer` (sortis d'`OEHelpers`)** (`c7f8f20`)
  - **Tests de caractérisation :** 14
  - **Changements dans le code :** Table des délimiteurs en `std::bitset` et vecteur trié au lieu de `FastmapW`, chargée de caractères larges (l'appelant décode l'UTF-8). Le découpeur de ligne ne lit plus le caractère qui suit la fin de la ligne.

- **`OpenEditor/MultilineQuotesScanner` (sorti d'`OEHelpers`)** (`e374b08`)
  - **Tests de caractérisation :** 20
  - **Changements dans le code :** Lit les lignes par une interface au lieu de `Storage` ; état d'une fin de ligne en `QuoteState` ; réglages en chaînes larges ; table des premiers caractères au lieu de `FastmapW`.

- **`OpenEditor/Searcher` (sorti d'`OEHelpers`)** (`5cbea1b`)
  - **Tests de caractérisation :** 24
  - **Changements dans le code :** Lit et modifie le texte par une interface au lieu de `Storage` ; même moteur (API POSIX large de Boost.Regex) ; options, mode et résultat des lots en types dédiés.

- **`OpenEditor/LineId`, `OpenEditor/SequenceId` (sortis d'`OEHelpers`)** (`35dda05`)
  - **Tests de caractérisation :** 14
  - **Changements dans le code :** Comparaisons en `bool`, constantes `constexpr`, `assert` au lieu de `_ASSERTE` ; `Sequence` avance par `++` préfixe au lieu du postfixe sans valeur (29 appels adaptés).

- **`OpenEditor/RandomBookmark` (sorti d'`OEHelpers`)** (`a5ac7bc`)
  - **Tests de caractérisation :** 11
  - **Changements dans le code :** Bornes en constantes au lieu d'une énumération, lignes en `std::array`, `assert` au lieu de `_ASSERTE` ; le signet avance par `++` préfixe (un appel adapté).

- **`OpenEditor/LineStatusMap` (sorti d'`OEHelpers`)** (`e955704`)
  - **Tests de caractérisation :** 10
  - **Changements dans le code :** Lignes en `std::vector` au lieu de `Common::nvector` (même exception, même message ; plus de trace de pile en Debug pour cette exception) ; `Reset` prend une `LineWindow` (deux appels adaptés).

- **`OpenEditor/Position`, `OpenEditor/Square` (sortis d'`OEHelpers`)** (`29adc83`)
  - **Tests de caractérisation :** 18
  - **Changements dans le code :** `union` à `struct` anonyme devenues `struct` (le tableau `coordinate[]` n'avait aucun lecteur), champs à 0 par défaut, `clear()` sans `memset` ; `intersect_not_null(a, b)` devient `a.intersects(b)` (deux appels adaptés).

- **`OpenEditor/OutlineProducts` (types du repli, sortis d'`OEHelpers`)** (`6a6e5f7`)
  - **Tests de caractérisation :** 3 et 24 `static_assert`
  - **Changements dans le code :** `EOutlineItemType` en `enum class` (`oitBlock` devient `EOutlineItemType::Block` dans 11 fichiers, mêmes valeurs) ; valeurs par défaut des champs `depth` et `type`.

- **`OpenEditor/EditContextBase` (sorti d'`OEHelpers`)** (`9440f36`)
  - **Tests de caractérisation :** 1
  - **Changements dans le code :** Paramètres nommés ; destructeur, copie et déplacement protégés.

- **`OpenEditor/BlockMode` (sorti d'`OEHelpers`)** (`b8b09ce`)
  - **Tests de caractérisation :** 1
  - **Changements dans le code :** `EBlockMode` en `enum class` aux valeurs fixées, renommage des usages (`ebtStream` devient `EBlockMode::Stream`).

- **`OpenEditor/IndentType` (sorti d'`OEHelpers`)** (`c34fd59`)
  - **Tests de caractérisation :** 1
  - **Changements dans le code :** `EIndent` en `enum class` aux valeurs fixées, renommage des usages (`eiAuto` devient `EIndent::Auto`), comparaisons au réglage `int` explicites.

- **`Common/OEString`** (`71fab09`)
  - **Tests de caractérisation :** 65
  - **Changements dans le code :** Copies partagées par un `std::shared_ptr` jusqu'à la première modification, texte courant en `std::basic_string_view`. Seuls écarts, sur des cas qu'aucun appelant n'atteignait : une chaîne n'écrit plus dans un texte externe ni dans un tampon partagé (`assign` d'un texte plus court, `reserve`), et une source prise dans son propre texte n'est plus relue après libération.

- **`Common/QuickArray`** (`259c8b6`)
  - **Tests de caractérisation :** 42
  - **Changements dans le code :** Tableau sur un `std::vector`, à la croissance d'origine. Écarts : une affectation à soi-même ne vide plus le tableau, et l'ajout ou l'insertion d'un de ses propres éléments ne lit plus un tampon libéré (aucun appelant n'atteignait ces cas) ; une copie réserve exactement ses éléments ; `insert` hors limites lève « invalid QuickArray<T> subscript » au lieu de « invalid FakeArray<T> subscript » ; `operator[]` contrôle aussi son indice et lève `std::out_of_range` là où un indice hors limites était un comportement indéfini.

- **`OpenEditor/StorageString`** (`e85caf1`)
  - **Tests de caractérisation :** 12
  - **Changements dans le code :** `ELineStatus` et `EBookmarkGroup` en `enum class`, aux mêmes valeurs. Copie et affectation par défaut, déplacement sans copie ; le paquetage d'un octet est retiré (une ligne passe de 36 à 40 octets en x64) : le `Tag` tient en quatre octets sans lui. Aucun changement de comportement.

- **`OpenEditor/TabColumns` (sorti d'`EditContext`)** (`c4cf833`)
  - **Tests de caractérisation :** 29
  - **Changements dans le code :** Conversions entre index et colonnes, `tabify`, `untabify` et découpe de ligne sorties d'`OEContext_4.cpp` et `OEContext_5.cpp` ; `EditContext` délègue. Écarts inatteignables depuis l'éditeur : un pas de tabulation inférieur à 1 lève `std::invalid_argument` au lieu de diviser par zéro, une plage de colonnes inversée donne un texte vide au lieu d'un `append` de longueur négative, et `Tabify` ne lit plus après la fin du texte.

- **`OpenEditor/LineTransforms` et `OpenEditor/LineSplitter` (sortis d'`EditContext`)** (`d47e497`)
  - **Tests de caractérisation :** 30
  - **Changements dans le code :** Casse, justification en colonnes et nettoyage des espaces (`OEContext_5.cpp`), découpage d'un texte collé en lignes (`getLine`, `OEContext_4.cpp`) ; `EditContext` délègue, `getLine` est retiré. Écarts inatteignables depuis l'éditeur : centrer un texte plus large que le bloc le rend rogné au lieu de lever `std::length_error`, et la suppression des espaces en trop ne lit plus après la fin d'une ligne qui finit par des espaces autres que blancs.

- **`OpenEditor/WordBounds`, `OpenEditor/LineSorter` et `OpenEditor/CodeFragmentAligner` (sortis d'`EditContext`)** (`32ee06b`)
  - **Tests de caractérisation :** 46
  - **Changements dans le code :** Bornes de mots (`OEContext_2.cpp` : Ctrl+Droite et Ctrl+Gauche, suppression et sélection de mot), tri des lignes (`SortFunctor`, `OEContext_3.cpp`) et alignement d'un fragment de code collé (`AlignCodeFragment`) ; `EditContext` délègue. Les deux anomalies du tri sont dans « Corrections hors revue ». Écarts inatteignables depuis l'éditeur : une clé de tri qui commence avant la colonne 1 ou de longueur négative lève `std::invalid_argument` au lieu de lire avant la ligne, et une ligne à tabulation qui contient un caractère nul avant la clé reçoit une clé vide au lieu de lever `std::length_error`.

- **`OpenEditor/OEContext.h`, `OEContext_1.cpp`, `OEContext_4.cpp` et `OEContext_5.cpp` (`EditContext` : liaison au stockage, recherche, conversions entre index et colonnes, balayage d'un bloc et outils de texte)** (`fab6848`)
  - **Tests de caractérisation :** 48
  - **Changements dans le code :** Fichiers stricts compilés sous GCC et Clang seulement, avec l'éditeur (`quality/strict-editor-files.txt`). Conversions typées : `inx2pos(Position)`, `pos2inx(Position, bool)`, `std::wstring_view` au lieu du couple pointeur et longueur, `adjustPosByTab(Position, TabSnap)`, `line2buff(ligne, ColumnSpan, texte, SliceFill)`, `GetScanPosition()` rend une `ScanPosition` ; 92 appels adaptés dans `OEContext_2.cpp`, `OEContext_3.cpp` et `OEView_1`, `_2`, `_4`, `_6.cpp`. Le contrôle du stockage (`_CHECK_AND_THROW_`) devient `linkedStorage()`, qui lève `std::runtime_error`, et les accesseurs en ligne de l'en-tête, qui ne le vérifiaient qu'en Debug, passent aussi par lui. `ScanAndReplaceText` confie la réécriture des lignes à `rewriteScannedLines`. Une correspondance trouvée dans un autre texte est rapportée à sa vue par `dynamic_cast`, et lève `std::logic_error` si ce texte n'a pas de vue (avant, accès par un pointeur nul). Le bloc `DEBUG_NEW` est retiré (attribution des fuites en Debug). Écarts inatteignables depuis l'éditeur, dont les appelants passent un bloc non vide et normalisé : un balayage sans bloc lit aussi sa première ligne entière (avant, rien), et un bloc aux coins inversés est lu depuis sa première ligne (avant, depuis le coin de départ).

- **`OpenEditor/OEContext_2.cpp` (`EditContext` : déplacements du curseur, mots sous un point)** (`437f7e1`)
  - **Tests de caractérisation :** 95
  - **Changements dans le code :** Fichier strict de l'éditeur (`quality/strict-editor-files.txt`). `_CHECK_ALL_PTR_` devient `linkedStorage()`, en tête des fonctions qui changeraient le curseur avant de lire le texte. `LineWatcher` (surlignage de la ligne courante) devient explicite et non copiable. Chaque ligne est lue une fois. `MoveTo` et `AdjustPosition` partagent le bornage d'une position au texte. Le code commenté et le bloc `DEBUG_NEW` sont retirés. Écart corrigé : voir « Anomalies corrigées ».

- **`OpenEditor/OEContextTyping.cpp` (`EditContext` : saisie, sortie d'`OEContext_3.cpp`)** (`2d2af3c`)
  - **Tests de caractérisation :** 55
  - **Changements dans le code :** Fichier strict de l'éditeur (`quality/strict-editor-files.txt`). `_CHECK_ALL_PTR_` devient `linkedStorage()`. Les primitives privées prennent des types (`Position`, `ColumnSpan`, `std::wstring_view`) au lieu de paires d'entiers ; les appels d'`OEContext_3.cpp` sont adaptés. `Backspace` est coupé en deux fonctions, son `catch (std::out_of_range)` remplacé par un contrôle d'index, et la suppression de mot à gauche et à droite partage un seul corps. Le harnais de l'éditeur reçoit la directive `.tabs`. Écart corrigé : voir « Anomalies corrigées ».

- **`OpenEditor/OEContextIndent.cpp` (`EditContext` : indentation, sortie d'`OEContext_3.cpp`)** (`bd06196`)
  - **Tests de caractérisation :** 77
  - **Changements dans le code :** Fichier strict de l'éditeur (`quality/strict-editor-files.txt`) : Tab et Maj+Tab sans sélection, Entrée en indentation automatique et intelligente, retrait d'un mot-clé fermant, indentation et désindentation de bloc. `setLineIndent` perd son paramètre de ligne, toujours celle du curseur. La recherche de l'indentation intelligente d'un langage (`FindSmartIndent`) passe dans `OESmartIndent.cpp`, que `LanguageManager::GetSmartIndent` relaie. Deux branches mortes retirées : la garde d'un pas d'indentation nul (les accesseurs bornent à 1) et le retour à 0 d'une sélection après désindentation. Comportement d'origine gardé et testé : Entrée en colonne 0 n'indente jamais la nouvelle ligne.

- **`OpenEditor/OEContextSelection.cpp` (`EditContext` : sélection et annulation, sortie d'`OEContext_3.cpp`)** (`57fbf42`)
  - **Tests de caractérisation :** 43
  - **Changements dans le code :** Fichier strict de l'éditeur (`quality/strict-editor-files.txt`) : annuler et refaire, effacer, poser et étendre la sélection, tout sélectionner, sélectionner une ligne, étendre une sélection à des lignes entières. `_CHECK_ALL_PTR_` devient `linkedStorage()`. Annuler et refaire partagent le rétablissement de la sélection enregistrée ; effacer et poser une sélection partagent son repeint. Le code commenté d'`Undo` est retiré. Écart corrigé : voir « Anomalies corrigées ».

- **`OpenEditor/OEContextBlocks.cpp` (`EditContext` : opérations de bloc, sortie d'`OEContext_3.cpp`)** (`5c4be3c`)
  - **Tests de caractérisation :** 48
  - **Changements dans le code :** Fichier strict de l'éditeur (`quality/strict-editor-files.txt`) : copier le bloc de la sélection, le coller et le supprimer, en flux et en colonnes. `_CHECK_ALL_PTR_` devient `linkedStorage()`. Chaque mode a ses fonctions (copie, collage, remplissage d'une sélection sans largeur, collage en rectangle, suppression). Branches mortes et `TRACE` retirés. Écart corrigé : voir « Anomalies corrigées ».

- **`OpenEditor/OEContextColumns.cpp` (`EditContext` : opérations en colonnes, sortie d'`OEContext_3.cpp`)** (`b6ec85c`)
  - **Tests de caractérisation :** 36
  - **Changements dans le code :** Fichier strict de l'éditeur (`quality/strict-editor-files.txt`) : taper, entourer, indenter, désindenter et effacer à gauche ou à droite dans une sélection en colonnes, après avoir changé en espaces les tabulations du bloc. `ColumnarSurround` prend un `SurroundPair` (ouvrant et fermant) au lieu de deux caractères côte à côte ; son appelant `COEditorView` suit. Le calcul de la désindentation et l'effacement d'une colonne deviennent des fonctions privées (`blanksStartBefore`, `deleteColumn`) ; `ASSERT` devient `assert` ; la désindentation ne parcourt plus les lignes sous la fin du texte, que `DeleteLinePart` ignorait déjà.

- **`OpenEditor/OEContextBulk.cpp` (`EditContext` : tri, lignes à signets, lignes vides, fragments et modèles, Find Match ; dernier reste d'`OEContext_3.cpp`, supprimé)** (`add336a`)
  - **Tests de caractérisation :** 26
  - **Changements dans le code :** Fichier strict de l'éditeur (`quality/strict-editor-files.txt`). `_CHECK_ALL_PTR_` devient `linkedStorage()`. Le tri sépare la lecture des clés, la suppression des doublons et le statut ; la suppression des lignes vides et celle des lignes à signets partagent la suppression de la dernière à la première ; Find Match calcule sa sélection à part. `AlignCodeFragment` devient `const`, `ExpandTemplate` prend le modèle par référence constante ; la copie des lignes à signets réserve la place à la suite du tampon reçu. Écart corrigé : voir « Anomalies corrigées ».

- **`MetaDictionary/TextOutput` (écriture du DDL)** (`f97fed9`)
  - **Tests de caractérisation :** 32
  - **Changements dans le code :** Fichier strict de l'éditeur (`quality/strict-editor-files.txt`), parce qu'il lit les mots-clés du langage PL/SQL. Une seule fonction virtuelle d'écriture par flux ; la base tient le compteur de lignes. `TextOutputInMEM` garde son texte dans un `std::string` (plus de `malloc` ni de `realloc`, ni de copie implicite qui libérait deux fois le tampon) ; `TextOutputInFILE` prend un `FILE*` et lève `std::runtime_error` ; les mots-clés SQL sont lus une fois. `ExtractSchemaHelpers.cpp`, `SqlDocCreater.cpp` et `DbBrowserList.cpp` sont adaptés ; `OELanguage.h` est corrigé sans effet sur l'exécutable. Écart inatteignable : le compteur de lignes ne s'arrête plus à un caractère nul au milieu d'un tampon (aucun appelant n'en écrit). Écarts corrigés : voir « Anomalies corrigées ».

- **`MetaDictionary/MetaSettings` et `MetaDictionary/MetaDictionary` (réglages d'écriture du DDL, dictionnaire des objets chargés)** (`9c449d1`)
  - **Tests de caractérisation :** 35
  - **Changements dans le code :** Fichiers stricts de l'éditeur. `WriteSettings` sans les macros de `Common/Properties.h` : mêmes membres publics, dans le même ordre pour `XmlStreamerBase`, défauts dans les initialiseurs des membres, texte converti comme par `atoi`. `Dictionary` : une table `std::map` par type d'objet, à clé `std::string` et valeurs `std::unique_ptr`, recherches par `std::string_view` (appelants en `const char*` inchangés) ; `XNotFound` et `XAlreadyExists` dérivent de `std::runtime_error` (même `what()`) ; `LookupObject` prend un `ObjectName` et cherche le type dans une table insensible à la casse. `MetaObjects.{h,cpp}`, désormais compilés sous GCC, sont corrigés sans effet sur l'exécutable (inclusions, `explicit`, `override`, membre initialisé, `snprintf`, `istringstream` dont MSVC prenait la longueur pour un mode ignoré). Appelants adaptés : `ExtractSchemaHelpers2.cpp`, `ExtractDDLSettings.h`, `DbBrowserList.cpp`, `DBBrowserIndexList.cpp`, `SqlDocCreater.cpp`, `SQLWorksheetDoc.cpp`. Écart corrigé : voir « Corrections hors revue ».

- **`MetaDictionary/DdlText`, `MetaStorage`, `MetaColumn` et `MetaGrant` (premier lot de `MetaObjects` : texte source du DDL, objet de base et clauses de stockage, colonnes, droits)** (`6424bae`)
  - **Tests de caractérisation :** 85
  - **Changements dans le code :** Fichiers stricts de l'éditeur, sortis de `MetaObjects.{h,cpp}`, qui les inclut encore. Fonctions de texte en `std::string_view` ; `DbObject` garde son dictionnaire, son propriétaire et son nom privés (`Owner()`, `Name()`, `SetOwner`, `SetName`) ; `TableStorage::BuildDefault` rend la clause par défaut ; `CharLengthSemantics` devient une `enum class` ; `GrantContainer` tient ses droits dans une `std::map` de `std::unique_ptr` ; `Grant::Write` ne rend plus rien. Appelants adaptés : les `Loader_*.cpp`, `ExtractSchemaHelpers.cpp`, `TableTransformer.cpp`, `ObjectTree_Builder_2.cpp`. Écarts corrigés : voir « Corrections hors revue ».

- **`MetaDictionary/MetaIndex`, `MetaConstraint`, `MetaSequence` et `MetaSynonym` (deuxième lot de `MetaObjects` : index et partitions d'index, contraintes, séquences, synonymes et liens de base)** (`3f1c43c`)
  - **Tests de caractérisation :** 58
  - **Changements dans le code :** Fichiers stricts de l'éditeur, sortis de `MetaObjects.{h,cpp}`, qui les inclut encore. `PartitioningType` et `IndexType` deviennent des `enum class` (`PartitioningType::Range`, `IndexType::IotTop`...) ; membres initialisés à leur déclaration (`Sequence::m_bGenerated` ne l'était pas, sans effet : il n'est jamais lu) ; fonctions d'écriture découpées en fonctions nommées ; `snprintf` remplacé par `std::to_string` ; `Constraint::WritePrimaryKeyForIOT` lève `std::runtime_error` sans passer par `_ASSERTE`. Appelants adaptés : `Loader_Index.cpp`, `Loader_Table.cpp`, `MetaObjects.cpp` (`Table`). Écarts corrigés : voir « Corrections hors revue ».

- **`MetaDictionary/MetaTable` (troisième lot de `MetaObjects` : tables)** (`1752f50`)
  - **Tests de caractérisation :** 33
  - **Changements dans le code :** Fichier strict de l'éditeur, sorti de `MetaObjects.{h,cpp}`, qui l'inclut encore. `TableType` et `TemporaryTableDuration` deviennent des `enum class` (`TableType::Iot`, `TemporaryTableDuration::Session`...) ; membres initialisés à leur déclaration ; `writeColumns`, `writePartitions` et les autres fonctions d'écriture quittent l'interface publique pour des fonctions nommées internes ; le tri des contraintes (`least_constaint`, qui rendait un `int`) devient `isWrittenBefore` dans `MetaConstraint`, partagé avec `View` ; `_CHECK_AND_THROW_` remplacé par `std::runtime_error` (mêmes messages, sans `_ASSERTE`). Appelants adaptés : `Loader_Table.cpp`, `ExtractSchemaHelpers.cpp`. Écarts corrigés : voir « Corrections hors revue ».

- **`MetaDictionary/MetaTrigger`, `MetaView`, `MetaPlsCode`, `MetaCluster` et `MetaSnapshotLog` (quatrième lot de `MetaObjects` : triggers, vues, code PL/SQL, types et sources Java, clusters, journaux de vues matérialisées)** (`501f4d0`)
  - **Tests de caractérisation :** 61
  - **Changements dans le code :** Fichiers stricts de l'éditeur ; `MetaObjects.cpp` disparaît et `MetaObjects.h` ne fait plus qu'inclure les en-têtes des objets. L'analyse de la description d'un trigger devient une classe interne (`TriggerDescriptionAnalyzer`) ; `View::WriteConstraints` et `WriteTriggers` quittent l'interface publique ; les remarques en fin de ligne et les sauts de ligne d'en-tête sont partagés dans `DdlText` (`write_remark`, `write_header_break`, `write_open_text_block` pour la contrainte de vue) ; `_CHECK_AND_THROW_` remplacé par `std::runtime_error` (mêmes messages, sans `_ASSERTE`). Appelant adapté : `ExtractSchemaHelpers.cpp`. Écarts corrigés : voir « Corrections hors revue ».

- **`OpenEditor/OEUndo.h` et `OEUndo.cpp` (`UndoStack` et actions annulables)** (`24741bc`)
  - **Tests de caractérisation :** 53
  - **Changements dans le code :** Fichiers stricts de l'éditeur (`quality/strict-editor-files.txt`). La pile devient une `std::deque` d'entrées propriétaires (`std::unique_ptr`) qui portent leur groupe et un numéro d'ordre, au lieu d'une liste chaînée de pointeurs nus ; la position sauvegardée est repérée par ce numéro. `UndoContext` ne porte plus le stockage, passé à `Undo` et `Redo` ; « au-dessus de la sauvegarde » devient son champ `m_aboveSaved`. Constructeurs typés (`Position`, `TextReplacement`, `LineStatusPair`, `SettingChange`) ; appelants adaptés dans `OEStorage`, `OEContextSelection.cpp` et `OEDocument` (`UndoFileEncoding`). Sans `#pragma pack(1)`, la mémoire comptée pour la limite de la pile grandit de quelques octets par action. Le bloc `DEBUG_NEW` est retiré. Les trois anomalies sont dans « Corrections hors revue ». La fuite signalée d'une action poussée pendant une annulation n'existait pas : l'action était détruite, un test le garde.

- **`OpenEditor/OEStorage.h` et `OEStorage.cpp` (`Storage`, le texte d'un document), avec `OEStorageText.cpp`, `OEStorageEdit.cpp` et `OEStorageBookmarks.cpp`** (`85bda11`)
  - **Tests de caractérisation :** 101
  - **Changements dans le code :** Fichiers stricts de l'éditeur. Le fichier de 1 600 lignes est découpé par responsabilité : le cœur (gardes, vues, réglages, recherche, annulation), la lecture et l'écriture du texte, ses modifications, ses signets. Paramètres regroupés en types : `SetText(std::string_view, TextLoad)`, `IndexSpan` pour une partie de ligne, `Position`, `LineStatusPair`, `SearchOptions` ; `GetLineA` rend une `std::string_view`, `GetTextA` et `GetTextW` rendent le texte au lieu de l'écrire dans un tampon (l'enregistrement le copie ensuite dans le fichier projeté, au prix d'une copie du texte en mémoire), `GetMemoryUsage` rend une structure ; `ScanMultilineQuotes` devient `QuoteStateBefore`, qui rend un `QuoteState`, dans `Storage` comme dans `EditContext`. `NotificationDisabler` prend une référence. Les erreurs de conversion de code page lèvent une exception au lieu de vider la ligne. Appelants adaptés dans les contextes d'édition, `OEUndo.cpp`, `OEDocument.cpp`, `OEWorkspaceManager.cpp`, `OEView_2.cpp`, `OEView_5.cpp`, `OEView_6.cpp` et `EditorScriptHandler.cpp`. Le `#pragma warning(disable : 4309)` de `Common/Fastmap.h`, que GCC refuse, est retiré : les instanciations (`bool`, `int`) ne déclenchent pas cet avertissement. `OELanguageManager.h` déclare `HighlighterBase` au lieu d'inclure `OEHighlighter.h`, que seul `OELanguageManager.cpp` inclut désormais : les surligneurs, hors règles strictes, ne sont plus lus avec `OEStorage.cpp`. Les six anomalies sont dans « Corrections hors revue ». `ConvertToCodepage` empile bien deux `UndoSetCodepage` : l'un sert l'annulation, l'autre le rétablissement.

- **`OpenEditor/OESettings.h` et `OESettings.cpp` (réglages globaux, réglages des classes de documents, réglages d'un document, gestionnaire des réglages)** (`de8d9a4`)
  - **Tests de caractérisation :** 44
  - **Changements dans le code :** Fichiers stricts de l'éditeur. Chaque propriété est déclarée par une macro qui porte son membre initialisé à sa valeur par défaut et ses accesseurs ; la liste des propriétés lues et écrites par nom dans le fichier de réglages est une table `constexpr` de `SettingAware`, au lieu du `PropertyBinder` de `Common/Properties.h`, que `OESettings.h` n'inclut plus. Le drapeau de notification des setters devient `OpenEditor::Notify` (`No`, `Yes`) au lieu d'un `bool` ; les 158 appels qui passaient `false` sont adaptés. `EFileEncoding`, `EFileFormat` et `EBackupMode` deviennent des `enum class` (`EFileEncoding::UTF8`, `EFileFormat::Unix`, `EBackupMode::BackupDirectory`...), et les propriétés `Encoding`, `FileBackupV2` et `FileCreateAs` prennent leur type ; le fichier de réglages garde les nombres. `KeymapLayoutList` devient une fonction, avec `SetKeymapLayoutList`. `OES_DECL_STREAMABLE_PROPERTY` passe dans `Settings/SQLToolsSettings.h`, son seul autre utilisateur ; `Common/VisualAttributes.h` déclare le constructeur de copie de `VisualAttributesSet` (`= default`). Appelants adaptés : `OEDocument`, `OEWorkspaceManager.cpp`, les pages de réglages de l'éditeur, `OEPropPage.cpp`, `OESettingsXmlStreamer.cpp`, `SqlDocCreater.cpp`, `EditorScriptHandler.cpp`, `SQLTools.cpp`, `OEStorage`. Les trois anomalies sont dans « Corrections hors revue ».

- **`MetaDictionary/Loader`, `Loader_Synonym`, `Loader_DBLink`, `Loader_Sequence`, `Loader_SnapshotLog` et `Loader_Grant` (chargeurs du dictionnaire, lot 2 du point A.1)** (`4968054`)
  - **Tests de caractérisation :** 26
  - **Changements dans le code :** Fichiers stricts de l'éditeur. Les chargeurs du lot et `LoadObjects` prennent un `ObjectName` (propriétaire, nom) au lieu de deux `const char*`, `LoadObjects` un `RelatedObjects` au lieu de deux booléens ; la chaîne de `stricmp` de `LoadObjects` devient une table type -> chargement, dans le même ordre ; `Loader_Grant` distingue donneur et bénéficiaire par une `enum class`. `Read` lit le texte d'un nombre par `strtoll`, borné à l'`int` comme `atoi` de MSVC, au lieu d'`atoi`. `Text::Substitutor` a un constructeur `explicit`. Appelants adaptés : `DbBrowserList.cpp`, `ExtractSchemaPipeline.cpp`, `SQLWorksheetDoc.cpp`, `TableTransformer.cpp`, `Loader_Table.cpp`.

- **`MetaDictionary/Loader_PLSCode`, `Loader_Trigger`, `Loader_View`, `Loader_Cluster`, `LongTextReader.h` (chargeurs du dictionnaire, lot 3 du point A.1)** (`989be82`)
  - **Tests de caractérisation :** 26
  - **Changements dans le code :** Fichiers stricts de l'éditeur. Les chargeurs du lot prennent un `ObjectName` au lieu de deux `const char*`. La relecture des textes de triggers et de vues trop longs pour le tampon (64 Ko puis 512 Ko) est une boucle de `LongTextReader.h` au lieu d'une récursion. `Loader_PLSCode` crée le code par une table type -> création au lieu d'une chaîne de `stricmp`, et découpe les lignes par `istringstream` au lieu d'`istrstream` ; `equals_ignoring_case` passe de `Loader.cpp` à `DdlText`. Un trigger `CALL` au corps vide ne lit plus avant le début de la chaîne. Appelants adaptés : `Loader.cpp`, `ExtractSchemaPipeline.cpp`, `TableTransformer.cpp`. Les deux anomalies sont dans « Anomalies corrigées ».

- **`MetaDictionary/Loader_Constraint` et `Loader_Index` (chargeurs du dictionnaire, lot 4 du point A.1)** (`b5056b6`)
  - **Tests de caractérisation :** 25
  - **Changements dans le code :** Fichiers stricts de l'éditeur. Les chargeurs du lot prennent un `ObjectName` au lieu de deux `const char*`. `Loader_Index` lit le type d'index par une table nom -> type, substitue les colonnes absentes des anciens serveurs par une table, et lit le stockage des index, partitions et débordements d'IOT par une seule fonction ; les valeurs par défaut des partitions passent par `Loader::ReadPartitionDefault`. `load_part_info` de `Loader_Table` devient `LoadTablePartitioning`, déclarée dans `Loader.h`. La condition d'une contrainte relue seule lève l'erreur prévue quand la contrainte a disparu entre les deux requêtes. Appelants adaptés : `Loader.cpp`, `Loader_Table.cpp`, `Loader_Cluster.cpp`, `Loader_View.cpp`, `TableTransformer.cpp`. L'anomalie est dans « Anomalies corrigées ».

- **`MetaDictionary/Loader_Table`, `PartitionReader`, `VersionedColumns.h` (chargeur des tables, lot 5 du point A.1)** (`c32e054`)
  - **Tests de caractérisation :** 31
  - **Changements dans le code :** Fichiers stricts de l'éditeur ; tous les chargeurs le sont. `LoadTables` prend un `ObjectName`. `PartitionReader` lit le stockage, les valeurs par défaut des partitions, le type de partitionnement, la journalisation d'une partition et la partition parente pour `Loader_Table` et `Loader_Index`, qui en avait une copie locale ; `VersionedColumns.h` porte la table des colonnes absentes des anciens serveurs. Le commentaire d'une table ou les textes d'une colonne relus seuls lèvent l'erreur prévue quand l'objet a disparu entre les deux requêtes. Appelants adaptés : `Loader.cpp`, `TableTransformer.cpp`, `ExtractSchemaPipeline.cpp`.

Les en-têtes communs qu'incluent ces modules (`ExceptionHelper.h`, `MyUtf.h`, `StrHelpers.h`, `QuickArray.h`, `OEString.h`, `OEHelpers.h`) ont été rendus compilables sous GCC et sans MFC, sans changement de comportement de l'application (`56da25c`).

`StorageString` (ligne du texte de l'éditeur, avec son étiquette `Tag`) est sorti tel quel d'`OEHelpers.h` dans `OpenEditor/StorageString.h`, hors règles strictes ; `OEString.h` et `QuickArray.h` ont reçu deux corrections sans effet sous Windows pour compiler sans avertissement sous GCC (`21b51cb`).

Noms génériques des en-têtes de `Common` (2026-11-27), code déplacé tel quel et noms des fonctions et classes inchangés, chaque fichier n'incluant plus que les en-têtes de ce qu'il utilise : `PropTreePageHelpers.h` devient `PropTreeRows.h`, et le relais `OpenEditor/OEPropTreePageHelpers.h`, qui réexportait ses fonctions sous `OEPropTreePage::`, est retiré (`fb62b1e`) ; `AppUtilities` est découpé en `ComboHistory`, `FileSystemAccess`, `ClipboardTransfer` et `ResourceText`, et le `#pragma warning (disable : 4786)` de son en-tête, qui visait un avertissement de Visual C++ 6, disparaît avec lui (`87eb081`) ; `ExceptionHelper` devient `ExceptionHandling` (`c256c5c`) ; `StrHelpers` est découpé en `Substitutor`, `StringTransforms`, `EscapeSequences` et `DisplayFormatting` (`981e75b`).

Noms non conformes à la règle des noms génériques (point A.3, 2026-12-05), code inchangé : `App/SQLUtilities` devient `App/DbObjectNameFormatter` et `Common/TiXmlUtils` devient `Common/XmlDocumentFile`, namespaces compris (`af4a3ff`) ; le dossier `Utilities/` disparaît (`ExtractSchema/`, `Grep/` et `TableTransformer/` sous `SQLTools/`) et `ExtractSchemaHelpers` devient le namespace `ExtractSchema`, dans `ExtractSchemaWriter` et `ExtractSchemaPipeline` (`93fdcac`) ; dans `Common/ListCtrlDataProvider.h`, `ListCtrlDataProviderHelper` devient `ListCtrlValueFormatter` et `ListCtrlManager` devient `ListCtrlPresenter` (`b96aeba`) ; six classes `*Manager` changent de nom avec leurs fichiers et accesseurs : `TempFileTracker`, `HistoryFileStore`, `OEWorkspaceStore`, `LanguageSupportFactory` (`OELanguageSupportFactory`), `SettingsCatalog` (`GetSettingsCatalog`) et `COEFileExplorerPageTree`, la page de réglages gardant son titre « Editor::File Manager » (`7e710ba`) ; les contrôleurs de la grille `AGridManager`, `GridManager` et leurs couches `Calc`, `Nav`, `Paint`, `Edit`, `Resize`, `Oci` deviennent `*GridController`, fichiers `GridController*` et membres `m_pController` compris (`bcdaa60`) ; `CommonHighlighter` devient `KeywordHighlighter`, `CommonLanguageSupport` devient `PairMatchLanguageSupport` (`OEPairMatchLanguageSupport`) et `OEPlsSqlFormatterCommon` devient `OEPlsSqlFormatWriter` (`419a74f`) ; `Fastmap`, `FixedArray`, `NVector` et `QuickArray` passent de `Common/` à `Containers/` et du namespace `Common` au namespace `Containers` (`2d54dd9`) ; `MyUtf`, `StringTransforms`, `EscapeSequences`, `AlternativeQuote`, `OEString`, `Substitutor`, `FilenameTemplate`, `JsonWriter` et `ResourceText` passent de `Common/` à `Text/` et au namespace `Text` (`47da3bd`) ; `AppGlobal`, `ClipboardTransfer`, `ConfigFilesLocator`, `ExceptionHandling`, `FileSystemAccess`, `GlobalMutex`, `MemoryMappedFile`, `OsException`, `OsInfo`, `SEException`, `StackTracer`, `TempFileTracker`, `clock64`, `XmlDocumentFile`, `XmlStreamerBase`, `Properties` et `GUICommandDictionary` passent de `Common/` à `Platform/`, et du namespace `Common` au namespace `Platform` pour ceux qui y étaient (`6475b55`) ; `SqlValue`, `SqlNumber`, `SqlFormat`, `SqlArena`, `ValueDict`, `TimeZoneOffsetParser` et `DisplayFormatting` passent de `Common/` à `SqlValues/` et au namespace `SqlValues` (`3e071ec`) ; `PlSqlParser`, `PlSqlParserEx` et `PlSqlIdentifier` passent de `Common/` à `PlsSql/`, et le namespace `Common::PlsSql` devient `PlsSql` (`bf1871f`) ; le reste de `Common/` (contrôles et dialogues MFC) devient `Controls/` et le namespace `Common` devient `Controls`, si bien que `Common` a disparu (`19cfa60`).

Pour compiler l'éditeur sous GCC (lot 4 du passage d'`OEContext` en strict, `b45cde6`), quelques tournures acceptées par MSVC seul sont corrigées sans effet sur l'exécutable (`typename` manquants, déclaration anticipée d'`EFileFormat` avec son type, `inline` d'une fonction appelée depuis un autre fichier, adresse de membre qualifiée dans `Properties.h`, bornes de tabulation `constexpr`), deux appels Win32 sont mis sous `#ifdef _WIN32` (`GetLocaleInfo`, `UuidCreate`), et `EditContext` passe par deux méthodes de la vue pour la barre d'état et le bip (`ShowStatus`, `Beep`), que `COEditorView` implémente par les appels d'avant.

Pour les règles strictes de ces quatre fichiers (`fab6848`), les en-têtes non stricts qu'ils incluent sont corrigés sans effet sur l'exécutable : conversions explicites (`OEStorage.h`, `OESettings.h`, `OETemplates.h`, `VisualAttributes.h`, `OEUndo.h`, dont le `#pragma warning(disable : 4244)` disparaît), `override` et constructeurs `explicit` (`OEUndo.h`, `OEStorage.h`, `OESettings.h`, macros de `Properties.h`), membres initialisés à leur déclaration (propriétés de `Properties.h`, `Template::m_sortedList`, `UndoBase`, dont le constructeur effaçait par `memset` un objet polymorphe), ordre d'initialisation de `Template`. Dans `OEString.h`, les paramètres `str`, qui masquaient `Common::str`, sont renommés.

Pour tester les chargeurs du dictionnaire sans base (point A.1, lot 1, 2026-12-06, `8b07eef`), `Loader` ne tient plus `OCI8::Connect` et `OCI8::BuffCursor` mais une `DictionarySession` (`MetaDictionary/DictionarySession.h`), que l'application remplit par `OciDictionarySession` : mêmes requêtes, mêmes liaisons, mêmes tampons de lecture, et les erreurs OCI remontent inchangées aux appelants. L'énumération `EServerVersion` passe dans `OCI8/ServerVersion.h`. Seul écart : une valeur de liaison nulle lève `std::invalid_argument` au lieu d'une `OCI8::Exception` de code 0 (aucun appelant n'en passe). Les chargeurs sont compilés aussi sous GCC (`sqltools_editor`) et caractérisés par `tests/LoaderTests.cpp`.

## Code retiré

Uniquement du code qu'aucun autre fichier n'appelait.

- **Classe `PlSqlParser` (`Common/PlSqlParser.cpp`)** (`78ee515`) : Jamais instanciée : l'éditeur utilise `PlSqlParserEx`, qui n'en dérive pas. Les types encore utilisés restent dans `PlSqlParser.h`.
- **`SQLWorksheet/BindParser.{h,cpp}`** (`91139e4`) : Jamais instanciée : les variables de liaison sont relevées par `ScriptAnalyser`.
- **`OCI8/Conversions.{h,cpp}`** (`e426451`) : Aucun appelant. Le code contenait deux défauts restés sans effet : écriture d'un octet après la fin d'un tampon, et indexation d'une table par un `char` signé.
- **`q_ident_char`, `CommandParser::IsEmpty/IsCompleted/IsExecutable` et quelques paramètres jamais passés** (`91139e4`, `7a47905`) : Aucun appelant.
- **`DelimitersMap::Get`, `DelimitersMap::m_cszDefDelimiters`, `LineTokenizer::cbSpaceChar`, `cbVirtSpaceChar` et `cbTabChar`** (`c7f8f20`) : Aucun appelant.
- **Paramètre `parsingLength` de `MultilineQuotesScanner::ScanLine`, index rendus par ses `Add*Quotes`, `spair` d'`OEHighlighter.cpp`** (`e374b08`) : Aucun lecteur.
- **Paramètre `persistent` et auto-destruction de `Searcher`, seconde tentative de `Searcher::Find`** (`5cbea1b`) : Aucun chercheur non persistant n'était attaché ; la condition de la seconde tentative valait toujours 1.
- **Constructeur `LineStatusMap(int baseLine, int count)`** (`e955704`) : Aucun appelant : les vues et le harnais créent la carte vide, puis la remplissent par `Reset`.
- **`ConnectData::Encrypt` à l'ancien format et `entropy_fun` (`ConnectData/ConnectData2.cpp`)** (`e753c8b`) : Remplacés par `SecretKeyring` ; l'ancien format n'est plus que lu, pour la migration (`LegacyDecrypt`).
- **`OpenEditor/OEHelpers.h`** (`241e010`) : Vidé par le découpage en composants ; chaque fichier inclut les en-têtes de ce qu'il utilise, et les noms que ses `using` importaient dans le namespace `OpenEditor` sont qualifiés là où ils manquaient.
- **`OEString::first`, `max_size`, `is_static_str`, `Common/OEString.cpp`** (`71fab09`) : Aucun appelant ; le `.cpp` ne contenait qu'un namespace vide.
- **`QuickArray::init`, `first`, `last() const`, `push_back()`, `swap`, `cut`, `free`, `extract`, `operator new`, `Common/QuickArray.cpp` (`FakeArray`)** (`259c8b6`) : Aucun appelant ; `FakeArray` ne servait qu'à `QuickArray`.
- **`Common/RecArray.{h,cpp}`, `ConnectData/ConnectData3.cpp`** (`b22bb97`) : Aucun appelant : `RecArray` n'était inclus par aucun fichier ; `ConnectData3.cpp` ne contenait que deux fonctions `static` inutilisées et l'ancien import des connexions depuis le registre, en commentaire.
- **`TextOutputInMFCFile`, `TextOutput::Fill`, `GetIndent` et `IsLowerDBName`, `TextOutputInMEM::Realloc` et `operator const char*`, `CHECK_OPER_ERROR` et `CHECK_WRITE_ERROR` de `TextOutput.cpp` (`MetaDictionary/TextOutput`)** (`f97fed9`) : Aucun appelant, sauf `Realloc`, qui ne servait qu'à la réserve de 256 et 64 Ko des tampons de `SqlDocCreater`, et l'opérateur de conversion, remplacé par `GetData()` dans `SqlDocCreater` et `DbBrowserList`.
- **`Dictionary::Destroy*` et `DestroyAll`, `LookupObject` constant, les `Lookup*` constants sauf `LookupUser` et `LookupTablespace`, dix `Enum*`, seize `InitIterators` sans définition, les recherches par clé entière sauf celles des index, contraintes et triggers, `CreateSnapshot`, les typedefs `*Ptr`, `*Map` et `*MapIter`, les constantes `cnDb*` (`MetaDictionary/MetaDictionary`) ; `PlsCode::GetDefExt`, identique à celui de `DbObject` (`MetaDictionary/MetaObjects.h`)** (`9c449d1`) : Aucun appelant. `destroy_object` levait `XNotFound` quand l'effacement réussissait, `DestroyAll` oubliait les sources Java, `LookupObject` constant attendait le type `JAVA_SOURCE` au lieu de `JAVA SOURCE`. Seul appelant de `CreateSnapshot` : `Loader_Snapshot.cpp`, hors projet.
- **`GrantContainer::DestroyGrant`, `skip_space`, le tri des droits par `least` et le paramètre `sort` d'`EnumGrants` (`MetaDictionary/MetaObjects`) ; les tests sans effet `IsDefault()` d'un tablespace « DEFAULT » (`Loader_Index.cpp`, `Loader_Table.cpp`)** (`6424bae`) : Aucun appelant pour les deux premiers ; `DestroyGrant` levait `XNotFound` quand l'effacement réussissait. Le tri ne changeait rien : les droits d'un conteneur ont tous le même propriétaire ou le même bénéficiaire. `IsDefault()` ne fait que lire l'état : l'appel n'avait aucun effet (retrait choisi par l'utilisateur, comportement inchangé).
- **Classe `Snapshot`, `Loader_Snapshot.cpp`, `Dictionary::LookupSnapshot` et `Loader::LoadSnapshots` (`MetaDictionary`)** (`501f4d0`) : Aucun appelant : `LoadSnapshots` n'était jamais appelé et `Loader_Snapshot.cpp` n'était pas dans le projet. `LookupObject` ne connaît plus le type « SNAPSHOT » et répond « Invalid object type » comme pour tout type inconnu.
- **`Loader::Close`, `Loader::m_isOpen` et l'héritage d'`OCI8::Object` (`MetaDictionary/Loader`)** (`8b07eef`) : `m_isOpen` n'était jamais mis à vrai : `Close`, appelé par la connexion à la déconnexion, ne changeait rien, et le contrôle « Loader is already open! » d'`Init` passait toujours.
- **`UndoInsertLine`, `UndoBase::AboveSaved`, `GetGroupId`, `SetGroupId` et `IsAppendable`, `UndoStack::IsSavedPos`, `Size` et `debug_checking`, constructeur d'`UndoOverwrite` par `OEStringW` (`OpenEditor/OEUndo`)** (`24741bc`) : `UndoInsertLine` n'était poussée que par `Storage::InsertLine`, appelée seulement pendant une annulation, quand la pile n'enregistre rien ; `Size` était déclarée sans définition ; `debug_checking` n'était appelée que par une macro vide. Les autres servaient à la liste chaînée, remplacée par les numéros d'ordre, ou n'avaient pas d'appelant. Le contrôle `typeid` de `Push` comparait le type d'un pointeur à celui d'un objet : toujours vrai.
- **`Storage::GetChar`, `GetCodepageName`, `GetTextLengthW`, `ResetLineStatusOnSave` (fondu dans `SetSavedUndoPos`, son seul appelant), le paramètre `Position*` du constructeur d'`UndoGroup`, `EditContext::GetMemoryUsage` (`OpenEditor/OEStorage`, `OEContext.h`)** (`85bda11`) : Aucun appelant, ou plus d'appelant une fois l'enregistrement passé à `GetTextW` : aucun `UndoGroup` ne recevait de position.
- **`GlobalSettings::GetSysPrintMeasuremnt`, `SettingsManager::DestroyClass`, les options `PO_LOAD_ON_INIT_ONLY` posées par le constructeur de `GlobalSettings`, les amis et déclarations anticipées de classes inexistantes (`SettingsManagerReader`, `SettingsManagerWriter`, `TemplateCollectionReader`, `TemplateCollectionWriter`, `SettingsReader`, `SyntaxAnalizer`, `Highlighter`, `Language`) (`OpenEditor/OESettings`)** (`de8d9a4`) : Aucun appelant ; l'option de chargement n'était lue nulle part.
- **`MetaDictionary/Config.h`** (`c32e054`) : Ne portait que l'interrupteur de débogage `TEST_LOADING_OVERFLOW` (tampons réduits pour tester la relecture des textes longs), dont `Loader_Table` était le dernier lecteur ; les tests de la fausse session couvrent cette relecture.
- **Modèles de dialogue `IDD_PLAN_VIEWER`, `IDD_DB_DELETE`, `IDD_DFP_DIRSELECT` (`SQLTools.rc`, `Controls/DirSelectDlg.dlg`) et `IDD_OE_SQL_FORMAT2` (`OpenEditor/OpenEditorInc.rc`), classe `CDeleteTableDataDlg` (`DatabaseBrowser/DeleteTableDataDlg.{h,cpp}`), branche `_MFC_VER < 0x0600` de `CDirSelectDlg`, commande `View.ExplainPlan` (`ID_SQL_PLAN_VIEWER`) et leurs identifiants** (`0d2a50f`) : Jamais créés : aucun code n'ouvrait ces modèles ; `CDeleteTableDataDlg` n'était appelée que par un `OnDelete` en commentaire ; la branche de `CDirSelectDlg` ne se compilait qu'avec une MFC antérieure à la 6.0 ; `View.ExplainPlan` n'avait ni gestionnaire, ni menu, ni raccourci.
- **Page « Fonts and Colors » classique (`Controls/VisualAttributesPage.{h,cpp}`, modèle `IDD_OE_PROP_FONT_COLORS`) et bibliothèque `ColourPickerXP` (`ThirdParty/ColourPickerXP/`)** (`9b06f0d`) : La page n'était plus créée par aucune feuille de réglages, remplacée par la page en arbre `CVisualAttributesPageTree` ; elle était le seul utilisateur de `ColourPickerXP`, dont la clause « pas d'usage commercial sans la permission de l'auteur » est une restriction que la GPL v3 ne permet pas d'ajouter.

## Changements visibles dans l'interface

Sans changement de fonctionnement :

- thème plat pour les barres d'outils, les onglets et les panneaux, sauf en contraste élevé (`e83f917`, `9c53581`) ;
- icônes des barres d'outils redessinées en 32 bits à partir des Fluent UI System Icons, en 16 et 24 pixels (`43e15db`), puis colorées par famille de fonction, en deux tons (remplissage clair, contour plus foncé), les commandes neutres gardant un contour gris (évolution 8 de la feuille de route). L'aspect se choisit dans **Tools > Settings > Editor > General > Icon style** et s'applique au démarrage suivant (un avertissement le dit, comme pour la disposition du clavier) : **Colour** (par défaut), **Colour (strong)** (remplissage dans la couleur pleine de la famille, contour gris) ou **Monochrome** (le contour gris seul, comme les icônes des barres d'outils avant la couleur). Les trois jeux de bitmaps sont dans l'exécutable, produits par `tools/toolbar_icons.py` ; une valeur inconnue dans le fichier de réglages donne **Colour** ;
- dernières images de SQLTools 2.5 redessinées de la même façon, dans les trois styles d'icônes : icônes des volets (Object Viewer, Object List, Properties, Find in Files, Open Files, Code Outline, Snippets) et boutons d'Object List, listes d'images des types d'objets et de leurs états, de l'autocomplétion, d'Output, de Find in Files et de Code Outline (évolution 8 de la feuille de route). Chaque type d'objet Oracle a sa couleur et sa forme : table en bleu, vue en bleu-vert, procédure, fonction, package et type en violet, trigger en ambre, séquence en gris, index en brun. Les boutons d'Object List chargent désormais la petite taille d'icône, là où l'original dessinait son icône 32 x 32 sur environ 16 pixels avec une marge. Deux bitmaps que l'original ne chargeait jamais (`connect.bmp`, `db_obj_state_list.bmp`) sont retirés ;
- police Segoe UI 9 pt dans les dialogues (`6a89872`) ;
- prise en charge du DPI de l'écran principal : barres d'outils, listes d'images, gouttière de l'éditeur, grille, arbres de propriétés et largeurs de colonnes suivent l'échelle de l'écran (`9f49323`, `c614502`, `a415cd4`, `2e3663f`, `eedf5a4`, `aa3ef12`) ; à 125 %, l'indicateur « OVR » de la barre d'état n'est plus coupé sous la poignée et la case « Black & White printing » de Page Setup n'est plus tronquée (`a12d5e0`) ;
- libellés du dialogue « New File » alignés à gauche sur la même largeur ; « Category » était aligné à droite (`e8bfcec`).

Avec un changement de fonctionnement :

- le formatage de la grille suit le `TO_CHAR` d'Oracle (voir « Anomalies corrigées ») ;
- « Exécuter dans SQL*Plus » tape le mot de passe à l'invite au lieu de le passer en argument (`eb16a8c`) ;
- export Markdown (évolution 1 de la feuille de route) : la grille a un douzième format d'export, « Markdown table », proposé pour le presse-papiers, l'éditeur et le fichier (`.md`), et un « Copy As > Markdown ». Il écrit un tableau GitHub Flavored Markdown : les noms de colonnes en en-tête (toujours écrit, la case « With column headers » est grisée pour ce format), les colonnes numériques alignées à droite, `|` écrit `\|`, la barre oblique inverse doublée, chaque retour à la ligne écrit `<br>` et un NULL en cellule vide ; une grille transposée donne les noms de champs en première colonne et les enregistrements numérotés en en-tête. Le menu contextuel du plan d'exécution gagne « Copy as Markdown » : le plan entier, étapes repliées comprises, avec les colonnes `id` et `parent_id` et l'opération retirée de deux `&nbsp;` par niveau. Le choix du format par destination dans « Copy/Export Options » ne liste plus que les formats offerts à cette destination au lieu d'en supposer la suite contiguë. L'aide (« Data Grid ») décrit le format ;
- rapport de santé de la base (évolution 2 de la feuille de route) : « Tools > Administration > Database Health Report », actif une fois connecté, lance en arrière-plan quatre contrôles en lecture seule (occupation des tablespaces permanents, comptes dont le mot de passe a expiré, expire sous 14 jours ou qui sont verrouillés, objets invalides par schéma, index et partitions d'index inutilisables ; ces deux derniers laissent de côté les schémas maintenus par Oracle), écrit un rapport Markdown et ses mesures en JSON dans `Reports\<base>\health-<date>-<heure>.md` et `.json` sous le dossier des réglages, puis ouvre le rapport dans un onglet de l'éditeur. Le rapport liste les contrôles qui n'ont pas pu tourner, avec la raison (un droit manquant sur une vue DBA, par exemple), pour qu'un rapport sans constat ne passe pas pour une base saine ; les scripts proposés sont en annexe et aucun n'est exécuté ;
- rapport d'occupation de l'espace (évolution 3 de la feuille de route) : « Tools > Administration > Space Usage Report », actif une fois connecté, lit le dictionnaire en arrière-plan, écrit `Reports\<base>\space-<date>-<heure>.md` sous le dossier des réglages, puis l'ouvre dans un onglet de l'éditeur. Il liste les tablespaces (permanents, undo et temporaires : espace alloué, utilisé et libre, taille maximale avec l'extension automatique, part de ce maximum utilisée ; un tablespace temporaire compte comme utilisés les blocs que tiennent ses segments de tri, sur toutes les instances, car `DBA_TEMP_FREE_SPACE` décrit le TEMP partagé d'Autonomous Database à part de ses fichiers et y montrait plus d'utilisé que d'alloué), les schémas du plus gros au plus petit avec les schémas maintenus par Oracle regroupés sur une ligne, et les 20 plus gros segments, où un segment LOB indique aussi la table et la colonne auxquelles il appartient. Rien n'est exécuté sur la base ;
- une grille cesse d'enregistrer ses modifications quand une feuille déplace les lignes de sa table : après un `ALTER TABLE ... SHRINK SPACE`, un `ALTER TABLE ... MOVE` (partitions comprises) ou un `FLASHBACK TABLE` réussi, toute grille de feuille dont la requête lit cette table passe en lecture seule jusqu'à ce que la requête soit relancée, et la sortie de la feuille qui a exécuté l'ordre nomme chacune de ces grilles. Ces ordres donnent aux lignes de nouveaux ROWID, par lesquels la grille écrit ; après une réduction, un ancien ROWID peut désigner une autre ligne une fois l'espace libéré rempli par des insertions, ce que le nombre de lignes de l'écriture ne peut pas révéler. Une grille sur une table réorganisée par une autre session ou un autre programme n'est toujours protégée que par ce nombre de lignes ;
- script des tablespaces (évolution 3 de la feuille de route) : « Tools > Administration > Tablespaces Script », actif une fois connecté, lit en arrière-plan les tablespaces du conteneur et leurs fichiers, écrit `Reports\<base>\tablespaces-<date>-<heure>.sql` sous le dossier des réglages, puis l'ouvre dans un onglet de l'éditeur. Chaque ordre est en commentaire, rempli avec les noms et tailles de la base : le fichier suivant d'un tablespace smallfile à côté de ses fichiers, `RESIZE` et `AUTOEXTEND` de chaque fichier ou d'un tablespace bigfile, et un `CREATE` de chaque sorte de tablespace. Rien n'est exécuté sur la base ;
- script des utilisateurs (évolution 3 de la feuille de route) : « Tools > Administration > Users Script », actif une fois connecté, lit en arrière-plan les comptes du conteneur qu'Oracle ne maintient pas, avec leurs quotas, rôles et droits système, écrit `Reports\<base>\users-<date>-<heure>.sql` sous le dossier des réglages, puis l'ouvre dans un onglet de l'éditeur. Chaque ordre est en commentaire, rempli avec les valeurs de la base, et `<password>` tient la place du mot de passe : changement et expiration du mot de passe, verrouillage ou déverrouillage, tablespaces, quotas, profil, retrait de chaque droit, et un modèle de `CREATE USER`. Rien n'est exécuté sur la base ;
- aspect Windows 11 (évolution 7, étapes 1 et 2) : les volets et barres d'outils flottants reçoivent les coins arrondis de Windows 11 (sans changement sous Windows 10), et les surlignages au survol, les boutons cochés, les onglets des documents et des volets et les boutons de fermeture des onglets sont dessinés arrondis. L'original les dessinait carrés. Les barres d'outils, les volets, les bandes d'onglets, la barre d'état et la barre de titre (Windows 11) sont dessinés sur un fond blanc, que le réglage *White menus, toolbars and panes* (Tools > Settings > Editor > General) ramène au gris du système, et sous Windows 11 la bordure de la fenêtre principale est tracée en bleu clair, réglable par *Colour the window border* et *Window border colour* ;
- l'historique SQL ne garde plus les mots de passe : le mot de passe d'une clause `IDENTIFIED BY` (`ALTER USER`, `CREATE USER`, `CREATE DATABASE LINK`, formes `VALUES` et `REPLACE` comprises) est remplacé par `<password>` avant que l'ordre entre dans l'historique, qui est enregistré sur disque. L'original gardait l'ordre tel que saisi ;
- réglages des outils d'administration (évolution 3 de la feuille de route) : une page « Administration » dans « Tools > Settings » règle les seuils du rapport de santé (occupation d'un tablespace, alerte et critique, 85 % et 95 % par défaut ; alerte avant l'expiration d'un mot de passe, 14 jours) et les limites du script d'espace récupérable (plus petit segment examiné, 10 Mo ; plus petite part récupérable, 20 % ; plus petit gain sur un fichier de données, 10 Mo). La page refuse un niveau critique qui n'est pas au-dessus du niveau d'alerte ; des valeurs hors limites dans un fichier de réglages modifié à la main cèdent la place aux valeurs par défaut. Auparavant, ces valeurs étaient fixées dans le code ;
- rafraîchissement d'un rapport ou d'un script (évolution 3 de la feuille de route) : quand les outils d'administration trouvent un rapport ou un script du même type pour la base sous `Reports\<base>`, ils demandent s'il faut rafraîchir le dernier, réécrit sous son propre nom et rouvert, en écrire un nouveau, ou n'en garder aucun. Auparavant, chaque exécution écrivait un nouveau fichier horodaté ;
- schéma de base (évolution 4 de la feuille de route) : « Diagram » dans le menu contextuel des tables du Schema Browser, et « Tools > Schema Diagram », actifs une fois connecté, lisent le dictionnaire en tâche de fond et écrivent `Reports\<base>\diagram-<schéma>[-<table>]-<date>-<heure>.md` sous le dossier de configuration, un `erDiagram` Mermaid des tables avec leurs colonnes, types et clés, puis l'ouvrent avec son aperçu. Le premier dessine les tables choisies et les tables du schéma qui leur sont liées par une clé étrangère ; le second dessine le schéma choisi dans l'Object List (le schéma courant tant que la liste n'est pas remplie), réduit à ses 60 tables les plus liées, et liste les autres. Rien n'est exécuté sur la base ;
- aperçu Markdown (évolution 12 de la feuille de route) : « View > Markdown Preview » affiche le document actif de l'éditeur mis en forme dans un onglet d'aperçu parmi les onglets de l'éditeur, un par document, par WebView2, le moteur Edge fourni par Windows ; les rapports de santé et d'espace l'ouvrent d'eux-mêmes. Le texte de la page n'exécute aucun script, et ses liens s'ouvrent dans le navigateur par défaut ; l'aperçu exécute Mermaid, intégré à l'exécutable, sur les seuls blocs de schéma d'une page. Le chargeur `WebView2Loader.dll` est livré à côté de `SQLane.exe` ; sans lui ou sans le moteur WebView2, l'onglet indique ce qui manque. L'onglet nomme le document au-dessus de la page, avec deux boutons : **Refresh data** relance le rapport qui a écrit le document (santé, espace ou schéma, écrit pendant cette exécution de SQLane) et réécrit le même fichier sans poser de question, une fois connecté à la même base, au même endroit de la page ; **Stop**, actif pendant ce calcul, l'annule comme « Session > Cancel » ; **Redraw** remet en forme le texte de l'éditeur. Enregistrer le document le remet aussi en forme, à l'endroit où en était la lecture ;
- scripts des sessions et des blocages (évolution 3 de la feuille de route) : « Tools > Administration > Sessions Script » et « Tools > Administration > Blocking Sessions Script », actifs une fois connecté, lisent `V$SESSION` en arrière-plan, écrivent `Reports\<base>\sessions-<date>-<heure>.sql` ou `blocking-<date>-<heure>.sql` sous le dossier des réglages, puis l'ouvrent dans un onglet de l'éditeur. Le premier liste les sessions utilisateur sauf la vôtre, avec leur client, leur attente, leur bloqueur et leur SQL ; le second dessine qui bloque qui. Chaque `ALTER SYSTEM KILL SESSION` est un commentaire : rien n'est exécuté sur la base ;
- script des objets invalides (évolution 3 de la feuille de route) : « Tools > Administration > Invalid Objects Script », actif une fois connecté, lit le dictionnaire en arrière-plan, écrit `Reports\<base>\recompile-<date>-<heure>.sql` sous le dossier des réglages, puis l'ouvre dans un onglet de l'éditeur. Pour chaque schéma utilisateur qui a des objets invalides, il écrit un commentaire qui les liste et un bloc `DBMS_UTILITY.COMPILE_SCHEMA` qui ne compile que les invalides, puis une requête des objets restés invalides. Rien n'est exécuté sur la base ;
- script des clés étrangères sans index (évolution 3 de la feuille de route) : « Tools > Administration > Unindexed Foreign Keys Script », actif une fois connecté, lit le dictionnaire en arrière-plan, écrit `Reports\<base>\fk-indexes-<date>-<heure>.sql` sous le dossier des réglages, puis l'ouvre dans un onglet de l'éditeur. Il propose un `CREATE INDEX` pour chaque clé étrangère active des schémas utilisateur qu'aucun index ne couvre (un index couvre une clé quand ses premières colonnes sont celles de la clé, dans n'importe quel ordre), la plus grosse table fille d'abord, avec un commentaire qui nomme la clé, ses colonnes et sa table mère. Rien n'est exécuté sur la base ;
- annulation d'une tâche de fond : « Session > Cancel » (et le bouton Stop d'un aperçu) arrête un rapport, un script ou un schéma en cours d'écriture en plus de l'ordre en cours. Les lectures du dictionnaire vérifient l'annulation avant chaque ordre et chaque ligne : une tâche prise entre deux ordres s'arrête aussi, sans écrire de fichier. Une tâche annulée est signalée dans la barre d'état (« Task ... cancelled. ») au lieu d'une boîte d'erreur ORA-01013, pour toutes les tâches de fond ;
- script d'espace récupérable (évolution 3 de la feuille de route) : « Tools > Administration > Reclaimable Space Script... », actif une fois connecté, demande s'il faut mesurer les segments exactement par `DBMS_SPACE` (mode complet, à partir de 12c) ou estimer les tables d'après leurs statistiques d'optimiseur (mode rapide), lit le dictionnaire en arrière-plan, écrit `Reports\<base>\reclaim-<date>-<heure>.sql` sous le dossier des réglages, puis l'ouvre dans un onglet de l'éditeur. Le script propose, dans cet ordre, `PURGE TABLESPACE ... USER ...` pour la corbeille, `ALTER TABLE ... SHRINK SPACE CASCADE` (ou `MOVE ONLINE`, `MOVE`, `ALTER INDEX ... SHRINK SPACE`) pour les segments d'au moins 10 Mo dont au moins 20 % est récupérable, et `ALTER DATABASE DATAFILE ... RESIZE` pour les fichiers de données qui ont au moins 10 Mo au-dessus de leur dernier bloc utilisé. Il indique le mode, les seuils, la raison pour laquelle une table ne peut pas être réduite, et que SHRINK SPACE et MOVE changent les ROWID dont une grille se sert pour enregistrer ses modifications. Rien n'est exécuté sur la base ;
- le programme s'appelle SQLane : titre, fenêtre « À propos », exécutable `SQLane.exe`, aide `SQLane.chm`, informations de version et nouvelle icône (tuile bleue, cylindre de base de données traversé par une voie ambre, produite par `tools/app_icon.py`). Le copyright et le nom de l'auteur d'origine restent affichés. L'aide parle de SQLane, indique dans « About » qu'il s'agit d'une version modifiée et non officielle, et décrit dans « Initial setup » le nouveau dossier de réglages (`%APPDATA%\SQLane`) et leur import ; l'historique des versions de l'original (« What's new ») et les exemples du lanceur gardent le nom SQLTools. SQLane n'a pas d'installateur : il est distribué en version portable, une archive zip à décompresser où l'on veut (`__Package/do.bat` et `do_x64.bat`, par `Compress-Archive` au lieu de `pkzip25`), avec `SQLane.exe` et `SQLane.chm` sous ces noms en 32 comme en 64 bits (l'original les renommait `SQLToolsU.exe` ou `SQLTools_x64.exe`). Les scripts NSIS de l'original et leurs icônes (`InstallSQLTools14.ico`, `Uninstall.ico`, `UninstallSQLTools14.ico`) sont retirés, et `__Install` devient `__Package`. Le `sqlt-launcher.xml` de l'archive est un exemple pour SQLane (deux programmes, Instant Client 23ai et client Oracle 19c, avec des chemins à adapter et un commentaire qui décrit chaque attribut) au lieu des chemins du poste de l'auteur d'origine ;
- l'aide décrit la protection des mots de passe enregistrés (« Initial setup », « Connect Settings ») : sans mot de passe maître, le compte Windows, avec la conséquence pour une copie portable utilisée sur plusieurs postes ; elle parlait encore du mot de passe par défaut de l'original ;
- les réglages ne sont plus partagés avec le SQLTools d'origine : registre `HKCU\Software\SQLane\SQLane` au lieu de `HKCU\Software\KochWare\SQLToolsU`, dossier `%APPDATA%\SQLane` au lieu de `%APPDATA%\GNU\SQLToolsU`, type de document `SQLane.Document`, et noms propres pour l'instance unique, la classe de la fenêtre principale, la fenêtre d'automatisation et les verrous des fichiers de réglages. Au premier lancement, SQLane propose de copier les réglages de SQLTools (fichiers, sauf le dossier `Instances`, et disposition des fenêtres) ; ceux de SQLTools sont seulement lus. Sans SQLTools 2.5, l'import de l'ancienne version non Unicode (`%APPDATA%\GNU\SQLTools`) reste proposé comme à l'origine ;
- le menu Aide « SQLane on the Web » (« SQLTools on the Web » à l'origine) ouvre https://github.com/curvecoder/SQLane au lieu de www.sqltools.net, et la fenêtre « À propos » affiche cette adresse. Les messages d'erreur qui renvoyaient vers le forum de l'original ne le font plus : l'exception de dessin de la grille demande de signaler le problème sur la page des « issues » du dépôt, l'échec d'allocation d'un handle OCI indique de vérifier qu'un client Oracle de la même architecture (32 ou 64 bits) que le programme est installé, et le rapport de plantage (version 32 bits) renvoie aussi vers cette page des « issues » ;
- la fenêtre « About SQLane » dit qu'il s'agit d'une version modifiée et non officielle de SQLTools d'Aleksey Kochetov, modifiée par curvecoder depuis le 2026-11-21, et demande de signaler ses problèmes sur la page GitHub plutôt qu'à l'auteur d'origine (mention de modification datée demandée par la section 5a de la GPL version 3) ; « Development tools for Oracle 8i/9i/10g/11g/12c » devient « Development tool for Oracle databases ». Le copyright et les contributeurs d'origine restent affichés ;
- SQLane a sa propre numérotation, en version sémantique (MAJOR.MINOR.PATCH), et commence à la 1.0.0 au lieu de reprendre « 2.5 build 4 » de l'original, pour qu'on ne confonde pas les deux programmes. Le numéro de build devient le numéro de patch : le titre de la fenêtre affiche « SQLane 1.0.0 x64 » (« SQLane 2.5b4x64 » avant ; « SQLane 1.0.0 » en 32 bits), la fenêtre « À propos » et le rapport de plantage « SQLane 1.0.0 64-bit » ou « 32-bit » (« SQLane 2.5 build 4 64-bit » avant), les informations de version de l'exécutable 1.0.0.0 (« 2, 5, 0, 4 » avant) et l'aide « SQLane 1.0 ». `__Package/do.bat` et `do_x64.bat` ne prennent plus de numéro de build en argument : ils lisent la version du `SQLane.exe` compilé et produisent `SQLane_1.0.0.zip` et `SQLane_1.0.0_x64.zip` (`SQLane_25b<build>…` avant). La clé de registre de la disposition des fenêtres (`Workspace_2.5.2`) garde son nom : c'est elle que l'import des réglages de SQLTools remplit ;
- les mots de passe enregistrés sont protégés par le compte Windows quand aucun mot de passe maître n'est saisi : l'avertissement sur le mot de passe « none » disparaît, et le libellé de Connect Settings dit ce que vaut un mot de passe maître vide. `connections.xml` passe en version 2, que le SQLTools d'origine refuse ; la copie `connections.xml.v1` permet d'y revenir. Un profil dont le mot de passe enregistré est illisible reste utilisable : le dialogue le signale une fois et le mot de passe est redemandé (`8fab4fd`, `e753c8b`);
- `connections.xml` prépare SQLane Hub (évolution 11) : chaque connexion reçoit les attributs `Folder` (son dossier, « A/B/C », vide à la racine), `Client` (le client Oracle nommé avec lequel elle est lancée) et `NlsLang` (son propre `NLS_LANG`), écrits vides par SQLane, et le fichier peut contenir une section `<Folders>` (les dossiers, gardés même vides, avec leur couleur et leur client Oracle par défaut) et une section `<OracleClients>` (dossier bin, `ORACLE_HOME`, `TNS_ADMIN` et `NLS_LANG` de chaque client). SQLane lit ces sections sans les modifier et ne les réécrit jamais, pour ne pas écraser ce que le Hub a enregistré ; le SQLTools d'origine refuse déjà ce fichier (version 2);
- nouvelle option de ligne de commande `/profile=<profil>` (évolution 11, pour SQLane Hub) : connexion à une connexion enregistrée, nommée `utilisateur@alias`, `utilisateur@hôte:port:sid` ou `utilisateur@hôte:port/service`, sans mot de passe sur la ligne de commande, où `/connect=` le montre aux autres processus. Elle ouvre la boîte de connexion sur ce profil et la valide aussitôt si son mot de passe est enregistré (le mot de passe maître est demandé comme d'habitude) ; sinon la boîte reste ouverte sur lui, et un profil inconnu est signalé avant que la boîte montre la liste. `/profile=` démarre toujours une nouvelle instance et ne se combine pas avec `/connect=`, `/nolog` ni `/reuse`;
- nouveau programme SQLane Hub (`SQLaneHub.exe`, évolution 11, première version) : posé à côté de `SQLane.exe`, il montre les connexions enregistrées de `connections.xml` en arbre de leurs dossiers, un dossier coloré marqué d'un carré de sa couleur, et ouvre une connexion, par double clic ou Entrée, dans un SQLane à elle, lancé avec `/profile=` et l'environnement du client Oracle de la connexion. Chaque SQLane garde sa propre fenêtre, sans barre de titre, posée sur la zone des onglets du hub et possédée par lui ; son onglet porte la couleur de son dossier. Ouvrir une connexion qui a déjà un onglet demande s'il faut lancer un autre SQLane sur elle, et sinon ramène cet onglet ; la croix d'un onglet, ou Ctrl+F4, demande à son SQLane de se fermer, et fermer le hub le demande à chaque SQLane, le hub restant ouvert si l'un d'eux est gardé ouvert. Le hub ne fait que lire `connections.xml` (F5 le relit) et ne voit jamais de mot de passe. SQLane lui-même est inchangé et fonctionne sans le hub;
- SQLane Hub modifie l'arbre (évolution 11, lot 4a) : un menu contextuel et un menu Edit créent, renomment sur place et suppriment les dossiers, un dossier supprimé faisant remonter d'un niveau ses connexions et sous-dossiers, sans jamais supprimer de connexion ; connexions et dossiers se déplacent par glisser-déposer, une connexion sans client Oracle prenant le client par défaut de son nouveau dossier ; Properties règle le nom, la couleur d'onglet et le client par défaut d'un dossier, et le client Oracle et le `NLS_LANG` d'une connexion ; « Oracle Clients... » modifie la liste des clients nommés, un client encore utilisé ne pouvant être retiré. Le hub relit `connections.xml` avant chaque modification et n'écrit que les attributs `Folder`, `Client` et `NlsLang` et les sections `<Folders>` et `<OracleClients>` ; il recharge l'arbre quand SQLane modifie le fichier. SQLane, quand il réécrit une connexion, garde désormais ces trois attributs tels que le fichier les a, au lieu de sa propre copie, lue à l'ouverture de sa boîte de connexion.
- SQLane Hub teste un client (évolution 11, lot 4b) : un bouton « Test » dans les propriétés d'une connexion teste le client Oracle et le `NLS_LANG` choisis dans la fenêtre sur cette connexion, et un autre dans « Oracle Clients » teste le client tel qu'il est saisi sur chaque connexion qui l'utilise. Le Hub se relance lui-même en `SQLaneHub.exe /probe <dossier OCI> <cible>...`, avec l'environnement que recevrait SQLane, pour que l'OCI.DLL chargé ne reste jamais dans le Hub ; ce processus lit la version du client et demande au listener de chaque cible un processus serveur, sans session donc sans mot de passe, puis rend compte sur sa sortie standard. La fenêtre de résultat donne le chemin d'OCI.DLL, sa version et, par connexion, « listener reached » avec le temps mis ou l'erreur Oracle ; un test qui dure encore après 60 secondes est arrêté, et fermer la fenêtre l'arrête ;
- SQLane Hub remplace `sqlt-launcher` (évolution 11, lot 5) : le lanceur, son exemple `sqlt-launcher.xml`, sa page d'aide et ses tests sont retirés, et l'archive contient `SQLaneHub.exe` à côté de `SQLane.exe` au lieu du dossier `Launcher`. « Import... » dans la fenêtre Oracle Clients du Hub lit un `sqlt-launcher.xml` existant et ajoute chaque `<program>` nommé comme client Oracle (dossier du client, `ORACLE_HOME`, `TNS_ADMIN`, `NLS_LANG` ; le chemin de SQLane n'est pas repris, le Hub lance le SQLane posé à côté de lui). Un client déjà dans la liste garde ses réglages ; la fenêtre dit quels clients ont été importés et lesquels sont restés tels quels, et rien n'est enregistré avant OK. Un fichier qui ne déclare pas UTF-8 est lu dans la page de code ANSI, comme le lanceur l'écrivait. La page d'aide « SQLane Hub » remplace celle du lanceur ;
- La boîte Connect montre les dossiers de SQLane Hub (évolution 11) : un arbre à gauche de la liste, « All connections » puis les dossiers de `connections.xml`, chacun avec la marque de couleur que lui donne le Hub. Choisir un dossier liste ses connexions et celles de ses sous-dossiers, colonnes, tris et filtres de la liste inchangés ; la boîte s'ouvre sur « All connections ». Une connexion enregistrée ou ouverte pour la première fois va dans le dossier choisi, ou, avec « All connections », garde le dossier du profil sur lequel elle a été saisie ; une connexion existante reste où le Hub l'a mise. Les dossiers se créent, se renomment et se déplacent toujours dans le Hub seul. La boîte est plus large de la largeur de l'arbre.
- SQLane Hub, arbre des connexions : la barre entre l'arbre et les onglets se tire pour élargir ou rétrécir l'arbre, qui garde au moins 120 pixels, comme les onglets ; la largeur est enregistrée dans `HKCU\Software\SQLane\SQLaneHub\Layout`. Une zone de recherche au-dessus de l'arbre (Ctrl+F, Edit > Find Connection) ne montre que les connexions dont le libellé ou le dossier contient le texte saisi, sans tenir compte de la casse, avec les dossiers au-dessus d'elles dépliés ; la sélection va à la première connexion trouvée quand celle sélectionnée n'en fait pas partie, Bas ou Entrée passe dans l'arbre, Échap vide la zone et les dossiers repliés avant la recherche le redeviennent. New Folder vide d'abord la zone, un dossier vide ne répondant à aucune recherche. Connection Properties reçoit une liste Folder, la racine puis chaque dossier de l'arbre : OK y déplace la connexion dans la même modification que son client, une connexion restée sans client prenant le client par défaut de son nouveau dossier comme quand on la fait glisser. La barre de menus du Hub est blanche, couleur des fenêtres, au lieu du gris de la couleur système des menus.
- SQLane Hub dessiné à plat sur blanc, comme l'apparence Windows 11 de SQLane : plus de bordures en creux autour de l'arbre et de la zone de recherche, qui reçoit un bord arrondi (bleu quand elle a le focus) et une loupe ; un filet clair marque le séparateur ; lignes de l'arbre plus hautes ; barre de titre blanche sous Windows 11. Les onglets sont dessinés par le Hub : un carré de la couleur du dossier devant le libellé, un trait sous l'onglet courant de cette couleur (bleu sans couleur), un gris clair derrière l'onglet sous la souris, et sans onglet « Double-click a connection to open it ». La ligne d'état est une fenêtre du Hub dessinée sur blanc sous un filet, à la place de la barre d'état MFC. Le SQLane d'un onglet se place juste sous la rangée d'onglets. En contraste élevé, chaque couleur est celle du système. Un appui sur le séparateur que Windows prend pour un double-clic lance aussi le glissement.
- La barre de menus de SQLane est aussi dessinée sur blanc quand *White menus, toolbars and panes* est coché, avec et sans document ouvert, comme les barres d'outils dessous. Elle gardait le gris de la couleur système des menus : menu de Windows et non barre MFC, le style blanc ne l'atteignait pas.
- Les filets de l'habillage blanc prennent une seule couleur, un bleu pâle par défaut, que règle *Separator colour* (Tools > Settings > Editor > General, après *Window border colour*) ; elle s'applique au démarrage suivant. Elle sert aux bordures des volets et des bandes d'onglets, aux séparateurs entre les boutons des barres d'outils et aux bordures des rangées de barres, aux bordures des vues (l'éditeur, la grille de résultats, les listes des fichiers et des fichiers récents), au bord de la marge de l'éditeur, et aux lignes de la grille et de ses en-têtes. La marge et la règle de l'éditeur, la barre entre l'éditeur et les résultats et les en-têtes de la grille quittent le gris du système pour la couleur des fenêtres ; les en-têtes sont dessinés à plat, un en-tête sélectionné teinté de la couleur des filets, là où l'original les dessinait en relief. Ces parties gardaient les gris et les bordures en creux du système, que le style blanc n'atteignait pas. Avec *White menus, toolbars and panes* décoché, ou en contraste élevé, rien ne change.
- SQLane démarre sans client Oracle (`OCI.DLL` est chargé en différé) : dans l'original, et dans SQLane jusqu'ici, un `OCI.DLL` absent arrêtait le programme au démarrage, si bien qu'un SQLane lancé seul exigeait le dossier du client dans le `PATH`. Le client est chargé par la première connexion : celui que SQLane Hub lui a choisi (`Client` de `connections.xml`), que SQLane soit lancé par le Hub ou par l'utilisateur, sinon l'`OCI.DLL` du `PATH`. Le Hub nomme dans `SQLANE_ORACLE_CLIENT` le client avec lequel il lance SQLane, pour que SQLane ne l'applique pas une seconde fois. Un `OCI.DLL` absent, ou d'une autre architecture (32 et 64 bits), est signalé par la connexion qui en avait besoin, avec la marche à suivre. Un SQLane ne peut plus changer de client une fois celui-ci chargé : une connexion d'un autre client, choisie dans la fenêtre Connect, est proposée dans un nouveau SQLane lancé avec ce client, et son bouton **Test** le signale au lieu de tester.
- Une connexion sans client Oracle propre prend le client par défaut de son dossier, hérité des dossiers parents, dans SQLane lancé seul comme dans SQLane Hub : SQLane ne lisait que le client de la connexion, si bien qu'une connexion enregistrée dans un dossier depuis la boîte Connect, ou laissée sans client, chargeait l'`OCI.DLL` du `PATH` quand SQLane était lancé sans le Hub. La barre d'état du Hub ajoute « (folder) » à un client qui vient du dossier.
- SQLane Hub, menu contextuel de l'arbre : **Move To** liste tous les dossiers, la racine d'abord, celui de l'élément coché et grisé, et y déplace la connexion ou le dossier ; un dossier ne se voit pas proposer sa propre branche. Il atteint les dossiers qu'une recherche masque, où le glisser-déposer ne peut aller.
- SQLane Hub : **View > Connections Pane** (Ctrl+B) masque la zone de recherche et l'arbre, les onglets prenant toute la largeur, et les réaffiche ; Ctrl+F les réaffiche aussi, et le choix est enregistré dans `HKCU\Software\SQLane\SQLaneHub\Layout`.
- Avec *White menus, toolbars and panes*, les bords gauche et bas d'une barre d'outils, laissés à la barre voisine depuis les filets bleu pâle, n'étaient peints par personne : la barre de connexion, dessinée en mode composé, les montrait en noir. Ils sont peints en blanc.
- Journal d'activité : SQLane et SQLane Hub écrivent ce qu'ils font dans un dossier `Logs` à côté de leur exécutable, un fichier par jour et par programme (`SQLane-2026-12-10.log`, `SQLaneHub-2026-12-10.log`), les instances de SQLane d'un même jour partageant le fichier ; chaque ligne donne l'heure à la milliseconde, le processus, le thread, le niveau et l'événement. SQLane trace son démarrage (version, ligne de commande avec le mot de passe de `/connect` masqué), les connexions et déconnexions, les erreurs Oracle, les tâches en échec, les exceptions, et Load DDL pas à pas (d'où il est demandé, si les préférences DDL se sont ouvertes, avec quelle fenêtre propriétaire, comment elles se sont fermées, les objets écrits) ; le Hub trace les SQLane qu'il lance, héberge et voit se terminer. Un fichier de plus de sept jours est supprimé au démarrage de son programme. Load DDL a été signalé comme ne faisant parfois rien, sans message, dans un SQLane hébergé par le Hub, sans qu'on puisse le reproduire : le journal dira où il s'arrête la prochaine fois. Un dossier où l'on ne peut écrire laisse le programme tel quel, sans journal.
- SQLane Hub n'héberge plus SQLane (évolution 13, lot 1) : chaque connexion ouverte lance SQLane dans sa propre fenêtre ordinaire, avec sa barre de titre, son cadre et sa place dans la barre des tâches, comme lancé seul ; le Hub devient une fenêtre étroite qui contient la zone de recherche et l'arbre, et garde les dossiers, les clients Oracle et le lancement de SQLane avec le client de la connexion. Les onglets, le séparateur, File > Close Tab (Ctrl+F4) et View > Connections Pane (Ctrl+B) sont retirés. Ouvrir une connexion déjà ouverte demande s'il faut lancer un autre SQLane sur elle ; Non ramène celui qui est ouvert au premier plan, restauré s'il était réduit. Fermer le Hub laisse ouverts les SQLane qu'il a lancés. La couleur d'un dossier, montrée sur les onglets, ne se voit plus que sur les icônes de dossier de l'arbre ; dans Folder Properties, « Tab colour » devient « Colour ». Pourquoi : prendre la fenêtre d'un autre processus causait des défauts de premier plan, de focus et de fenêtres modales, et Load DDL qui ne faisait parfois rien dans un SQLane hébergé en vient peut-être.
- SQLane Hub liste les sessions ouvertes (évolution 13, lot 2) : sous l'arbre, « Open sessions (n) » montre une ligne par SQLane en cours, d'abord ceux que le Hub a lancés, dans l'ordre de leur lancement, puis les autres, lancés seuls ou avant le Hub, par processus. Une ligne porte la connexion que nomme le titre de ce SQLane : un SQLane connecté ailleurs depuis montre où il est maintenant ; un SQLane non connecté garde le libellé de la connexion sur laquelle le Hub l'a lancé, ou « SQLane (not connected) ». Un SQLane lancé par le Hub sur une connexion d'un dossier coloré montre ce dossier, dans sa couleur ; les autres montrent l'icône de SQLane. Double-clic ou Entrée ramène ce SQLane au premier plan, restauré s'il était réduit. La liste est relue quatre fois par seconde ; les titres sont lus sans envoyer de message à SQLane (`InternalGetWindowText`), si bien qu'un SQLane occupé par une longue requête ne fige pas le Hub. Le compte à droite de la ligne d'état compte ces lignes.
- SQLane Hub change de session depuis n'importe où (évolution 13, lot 3) : tant que le Hub tourne, Ctrl+Alt+S, depuis n'importe quel programme, ouvre au milieu de l'écran une petite fenêtre avec les sessions ouvertes, le premier SQLane autre que celui au premier plan sélectionné. La saisie garde les sessions dont le libellé contient chaque mot tapé, sans tenir compte de la casse ; Haut, Bas et Tab déplacent la sélection, Entrée ou un double-clic ramène le SQLane choisi au premier plan, Échap ou un clic ailleurs ferme la fenêtre, et Ctrl+Alt+S de nouveau passe à la ligne suivante. File > Switch Session fait de même. La croix du Hub le masque désormais dans la zone de notification, où il garde le raccourci, avec une bulle la première fois ; son icône montre le Hub d'un clic et propose Show SQLane Hub, Switch Session et Exit ; File > Exit termine le Hub. Un seul Hub tourne à la fois : le relancer montre celui qui tourne. Quand un autre programme tient Ctrl+Alt+S, le Hub l'écrit dans son journal et le sélecteur ne s'ouvre que par les menus.
- Titre court de SQLane (évolution 13, lot 4) : la fenêtre principale affiche la connexion, puis le document actif, par exemple « SCOTT@PROD - Script 1 », ou « SQLane - Script 1 » sans connexion, pour que la barre des tâches, Alt+Tab et le sélecteur de sessions du Hub distinguent les SQLane. Avant, on lisait « SCOTT@PROD - SQLane 2.1.0 x64 - Script 1 » ; la version reste dans Help > About. L'espace de travail, quand *Show workspace name in the application title bar* est coché, suit la connexion : « SCOTT@PROD - {work} - Script 1 ». Corrigé au passage : après une connexion ou une déconnexion, le titre perdait le document actif jusqu'à l'activation d'un autre document. Les boîtes de message prennent le même titre, sans le document.
- SQLane Hub s'ouvre au milieu de la zone de travail de l'écran sous la souris, sans dépasser sa hauteur ; avant, Windows le plaçait à sa position par défaut. Ses ascenseurs, ceux de l'arbre et de la liste des sessions, sont fins et bleus, comme le reste du Hub : une ligne de la couleur d'accent au repos, plus large sur une piste gris clair sous la souris ou pendant un glisser, sans flèches. Le Hub les dessine par-dessus les barres grises des contrôles (`HubScrollBar`), qui gardent leur propre défilement ; un glisser du curseur, un clic sur la piste (une page) et la molette font défiler le contrôle, et le curseur suit tout autre défilement. La place et la longueur du curseur viennent de `ScrollThumbGeometry` (testé). En contraste élevé, les couleurs sont celles du système.
- Schema Browser, **Compile** (vues, code, triggers, types, synonymes, objets invalides) : `ALTER ... COMPILE` réussit même quand l'objet reste invalide (ORA-24344, succès avec erreur de compilation), et l'original n'affichait rien : il fallait interroger `ALL_ERRORS` pour savoir pourquoi. Après le dernier objet de la commande, SQLane lit l'état et les erreurs de chaque objet compilé, et du corps d'un package ou d'un type (`SchemaTools::ReadCompilationOutcome`, testé). Quand l'un reste invalide, une fenêtre **Compilation Errors** les compte (« 1 of 3 compiled objects is still invalid. ») et liste chaque erreur : l'objet, sa ligne et sa colonne (aucune pour une vue, à qui Oracle donne la ligne 0) et le message d'Oracle ; un objet invalide sans erreur enregistrée le dit. **Load DDL**, ou un double clic, charge l'objet dans l'éditeur, qui montre les erreurs du code PL/SQL à leur ligne ; **Copy** copie la liste dans le presse-papiers. Quand tous les objets sont valides, la barre d'état le dit. Un objet dont l'`ALTER` a échoué garde sa boîte d'erreur et n'est pas repris.
- Éditeur : les erreurs d'une vue s'affichent, et celles d'`ALTER ... COMPILE`. `CREATE [OR REPLACE] [[NO] FORCE] VIEW` est lu comme une vue (`PlSqlAnalyser`, testé) : après lui, les erreurs enregistrées par Oracle vont dans l'onglet Output, comme pour une procédure, sur la ligne de l'instruction, puisqu'Oracle leur donne la ligne 0 ; avant, une vue créée avec erreurs (`FORCE`) disait seulement qu'elle était créée. Les mots `[NO] FORCE`, `EDITIONABLE`, `NONEDITIONABLE` et `EDITIONING` après `CREATE [OR REPLACE]` sont sautés, si bien que `CREATE OR REPLACE EDITIONABLE PACKAGE`, que l'original ne reconnaissait pas, est lui aussi lu comme un package. `ALTER VIEW`, `PROCEDURE`, `FUNCTION`, `PACKAGE`, `TRIGGER` ou `TYPE ... COMPILE` lit l'état et les erreurs de l'objet (`CommandParser::GetCompiledObject`, testé) et écrit chaque erreur sur la ligne de l'instruction, avec sa place dans le source enregistré ; un objet invalide sans erreur enregistrée le dit.
- Tools > Administration > **Invalid Objects Script** : sous la ligne de commentaire de chaque schéma, chaque objet listé qui a une erreur enregistrée reçoit un commentaire avec sa première erreur, sa place et le nombre des autres (`-- PACKAGE BODY PAYROLL, line 12, column 5: PLS-00201: ... (and 1 more error)`), lus dans `DBA_ERRORS` avec les objets ; un objet invalidé par le changement d'un objet dont il dépend n'en a pas.
- Tools > Administration > **Invalid Objects Script** demande d'abord le périmètre du script dans une fenêtre **Report Scope** : schémas, objets, objets exclus et types. Chaque champ prend plusieurs motifs séparés par des virgules, sans distinction de casse ; `%` ou `*` remplace n'importe quel texte ; `SCHEMA.NOM` désigne un objet d'un seul schéma (`HR.EMPLOYEES, APP_%.ORDERS_%`) ; un nom entre guillemets est pris tel quel. Les motifs ne parviennent à Oracle que par des variables liées. Un aperçu, relu en arrière-plan une demi-seconde après la dernière frappe et interruptible, liste les objets retenus (les 200 premiers), leur total, et ce que chaque motif trouve seul, en rouge quand il ne trouve rien. Les champs sont gardés par outil dans le registre. Le script indique le périmètre sous son titre ; quand le périmètre retient des objets par nom, exclusion ou type, il compile chaque objet seul (`ALTER ... COMPILE`, `COMPILE BODY` pour un corps, `RESOLVE` pour une classe Java) au lieu de `DBMS_UTILITY.COMPILE_SCHEMA`, qui compilerait tout le schéma. Les autres outils d'administration demandent leur périmètre dans la même fenêtre, avec les champs qui les concernent :
  - **Health Report** : les schémas, pour les contrôles des objets invalides, des index inutilisables et des comptes ; les tablespaces, pour le contrôle de leur remplissage. Le rapport indique le périmètre sous son titre, ou seulement qu'il est limité quand les noms sont masqués.
  - **Space Usage** : schémas, tablespaces, objets, objets exclus et types de segment. Sans aucun champ rempli, il liste toujours tous les schémas, y compris ceux maintenus par Oracle. Les tablespaces gardent leurs totaux entiers ; seul le champ des tablespaces les limite.
  - **Reclaimable Space Script** : les mêmes champs, pour les tables et les index. La corbeille suit les schémas et les tablespaces, les fichiers de données les tablespaces seulement.
  - **Unindexed Foreign Keys Script** : les schémas et les tables filles, tables exclues comprises.
  - **Sessions Script** : les utilisateurs et l'état des sessions (ACTIVE, INACTIVE). **Blocking Sessions Script** n'a pas de périmètre : une chaîne de blocage est montrée en entier.
  - **Tablespaces Script** : les tablespaces et leur contenu (PERMANENT, TEMPORARY, UNDO).
  - **Users Script** : les comptes.
  Un rapport relancé depuis son onglet garde le périmètre avec lequel il a été écrit.

## Bibliothèques tierces

Seule `ColourPickerXP` a été retirée (voir sa ligne ci-dessous) ; pour le reste, `SQLTools.vcxproj` compile les mêmes fichiers tiers qu'à l'origine. Les licences ci-dessous sont celles qu'indiquent les fichiers eux-mêmes.

| Composant | Auteur | Licence indiquée | État |
|---|---|---|---|
| `boost_1_88_0` | Boost | Boost Software License 1.0 | Intact. `CommandParser` n'utilise plus `boost::regex`, mais l'éditeur, la recherche dans les fichiers et le chargement des erreurs l'utilisent encore. |
| `libxlsxwriter` | John McNamara | BSD 2 clauses | Intact |
| `zlib` | Jean-loup Gailly, Mark Adler | Licence zlib | Intact |
| `tinyxml` | Lee Thomason | Licence zlib | Intact |
| `TextEncodingDetect` | Jonathan Bennett | Apache 2.0 | Intact |
| `Cryptography` | Brian Gladman | Licence BSD de l'auteur | Intact ; ne sert plus qu'à lire l'ancien format de `connections.xml` |
| `PropTree` | Scott Ramsay | Modification et redistribution permises si une mention de modification accompagne le copyright | **Modifié** : tailles et retraits à l'échelle de l'écran (`2e3663f`), mention ajoutée dans les trois fichiers touchés |
| `CTreePropSheet` | Sven Wiegand | Voir en-tête | Intact |
| `ColourPickerXP` | Zorglab | Usage commercial soumis à la permission de l'auteur | Retiré, avec la page qui seule l'utilisait (`9b06f0d`) |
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

Ajouts de cette version : md4c (MIT, dans l'exécutable), Mermaid (MIT, dans l'exécutable), le SDK WebView2 (BSD, en-têtes et chargeur livré à côté de l'exécutable), Fluent UI System Icons (MIT, dans l'exécutable), doctest (MIT, tests seulement), jscpd (MIT, outil de développement). Voir [NOTICE.fr.md](../NOTICE.fr.md).

## Outillage ajouté

Sans effet sur l'exécutable :

- un projet CMake (`CMakeLists.txt`, `CMakePresets.json`) qui compile et teste sous Windows et Linux les fichiers indépendants de MFC ; l'application reste compilée par `SQLTools.vcxproj` ;
- 54 fichiers de tests (doctest) et un corpus de référence `TO_CHAR` (`tests/oracle`) ;
- sous GCC et Clang, l'éditeur compilé hors règles strictes (`sqltools_editor` : `EditContext`, stockage, annulation, réglages, gestionnaire de langages et supports PL/SQL) sur une couche `compat/winapi` qui tient lieu de MFC et de Win32 (threads, pages de code, chemins), et les tests de l'éditeur (`sqltools_editor_tests`) avec une vue de test ; les fichiers stricts de l'éditeur (`quality/strict-editor-files.txt`), construits et jugés sous GCC et Clang ;
- `verify.ps1`, qui enchaîne formatage, recherche des `catch` vides sans commentaire (`tools/Test-EmptyCatch.ps1`), compilation sans avertissement, tests, couverture, duplication, `clang-tidy`, `cppcheck` et SonarQube ;
- les fichiers de configuration de ces outils (`.clang-format`, `.clang-tidy`, `.editorconfig`, `sonar-project.properties`, `quality/strict-files.txt`) ;
- `tools/Test-PackageTraces.ps1`, appelé par `__Package/do*.bat` avant l'écriture de l'archive : il arrête la publication quand un fichier à publier contient le dossier parent du dépôt, le dossier de profil de l'utilisateur ou un terme d'un fichier privé facultatif, rangé hors du dépôt.

Avec un effet sur l'exécutable : en Release, la compilation passe `/experimental:deterministic /pathmap:<dépôt>=.` et l'édition de liens `/PDBALTPATH:%_PDB%` (`SQLTools/ReleasePaths.props`). Les exécutables publiés ne contiennent plus les dossiers de la machine de compilation. Le journal d'erreurs et le rapport d'anomalie nomment le fichier source depuis la racine du dépôt (`.\SQLTools\...`) au lieu de son chemin absolu.

## Avant une publication

Points restant à régler avant de distribuer un exécutable :

- **Oracle Instant Client** : l'archive portable ne le contient pas (`__Package/do*.bat`) ; sa licence serait à vérifier avant de le livrer avec l'exécutable.
- **Inventaire** : régénérer [changes-inventory.md](changes-inventory.md) et [changes-inventory.fr.md](changes-inventory.fr.md) sur le commit publié (`tools/Export-ChangeInventory.ps1`).
