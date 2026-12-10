<p align="center">
  <img src="assets/sqlane.png" alt="Logo de SQLane" width="128" height="128">
</p>

<h1 align="center">SQLane</h1>

<p align="center">
  Outil Windows pour les développeurs et administrateurs de bases Oracle.<br>
  Version modifiée et non officielle de <strong>SQLTools 2.5</strong> d'Aleksey Kochetov.
</p>

<p align="center">
  <a href="https://ko-fi.com/cedriclabs"><img src="https://ko-fi.com/img/githubbutton_sm.svg" alt="Soutenir SQLane sur Ko-fi"></a>
</p>

*English version: [README.md](README.md).*

## Un fork de SQLTools

SQLane part de SQLTools 2.5 build 5, outil gratuit de développement pour Oracle écrit par Aleksey Kochetov et distribué sous la licence publique générale GNU. Ce n'est **pas** une version officielle : l'auteur d'origine ne l'a ni produite, ni relue, ni approuvée. Les problèmes de SQLane se signalent donc sur [la page des issues de ce dépôt](https://github.com/curvecoder/SQLane/issues), pas à lui.

Les sources d'origine ont été importées sans modification (commit `526881c`), et chaque changement depuis est dans l'historique Git. [NOTICE.fr.md](NOTICE.fr.md) donne l'attribution et les licences. [docs/changes-from-original.fr.md](docs/changes-from-original.fr.md) explique chaque changement : anomalies corrigées, code réécrit ou retiré, changements visibles, état de chaque bibliothèque tierce.

SQLane garde ses propres réglages (`%APPDATA%\SQLane` et `HKCU\Software\SQLane`) : il peut fonctionner à côté de SQLTools. Au premier lancement, il propose d'importer les réglages de SQLTools, qu'il ne fait que lire.

## Ce qui change par rapport à SQLTools 2.5

- **Anomalies corrigées.** Chaque correction part d'un test qui reproduit l'anomalie. Exemples : une modification dans la grille écrite dans une autre colonne quand le `SELECT` utilisait un alias, des nombres formatés autrement que par le `TO_CHAR` d'Oracle, le mot de passe visible sur la ligne de commande de « Execute in SQL*Plus ».
- **Mots de passe enregistrés.** Ils sont protégés par le compte Windows (DPAPI) quand aucun mot de passe maître n'est saisi. Avec un mot de passe maître, la clé est dérivée par PBKDF2-HMAC-SHA256 et les valeurs chiffrées en AES-256-GCM. Voir [docs/architecture.md](docs/architecture.md#security).
- **Interface.** Thème plat, icônes des barres d'outils redessinées en 32 bits (Fluent UI System Icons), dialogues en Segoe UI, mise à l'échelle selon le DPI de l'écran principal.
- **SQLane Hub.** `SQLaneHub.exe` range les connexions enregistrées dans un arbre de dossiers colorés et ouvre chacune dans son propre SQLane, en onglet, avec le client Oracle choisi pour elle (`PATH`, `TNS_ADMIN`, `NLS_LANG`). Il remplace `sqlt-launcher`. Voir le [guide de l'utilisateur](docs/user-guide.md) (en anglais).
- **Export Markdown.** Une grille de résultats ou un plan d'exécution se copie ou s'exporte en tableau GitHub Flavored Markdown.
- **Cœur testé.** La partie du code qui ne dépend pas de MFC est compilée par CMake, avec des avertissements stricts, et couverte par des tests unitaires sous Windows et sous Linux.

La liste complète des changements, avec le commit de chacun, est dans [docs/changes-from-original.fr.md](docs/changes-from-original.fr.md) ; [docs/changes-inventory.fr.md](docs/changes-inventory.fr.md) liste chaque fichier touché.

## Prérequis

- Windows 10 ou 11, 64 bits.
- Un client Oracle 64 bits, par exemple [Oracle Instant Client](https://www.oracle.com/database/technologies/instant-client.html). SQLane n'en contient pas. Il démarre sans client, et charge celui d'une connexion quand il l'ouvre : le client choisi dans SQLane Hub, sinon l'`OCI.DLL` trouvé dans le `PATH`.

## Installation

SQLane est portable : il n'a pas d'installateur.

1. Télécharger `SQLane_<version>_x64.zip` depuis la [page des releases](https://github.com/curvecoder/SQLane/releases).
2. Le décompresser où l'on veut, par exemple dans son dossier personnel ou sur une clé USB.
3. Lancer `SQLane.exe`.

Le [guide de l'utilisateur](docs/user-guide.md) (en anglais) décrit le premier lancement, l'emplacement des réglages et la compilation depuis les sources.

## Documentation

- [Guide de l'utilisateur](docs/user-guide.md) : installation, premier lancement, réglages, compilation depuis les sources.
- [Architecture](docs/architecture.md) : modules, threads, mémoire, sécurité, contrôles de qualité.
- L'aide intégrée (`F1`, ou `SQLane.chm` à côté de l'exécutable) décrit chaque fenêtre et chaque commande.

## Soutien

SQLane est gratuit. S'il vous fait gagner du temps, vous pouvez soutenir son entretien sur Ko-fi :

<a href="https://ko-fi.com/cedriclabs"><img src="https://ko-fi.com/img/githubbutton_sm.svg" alt="Soutenir SQLane sur Ko-fi"></a>

Les rapports d'anomalie et les propositions d'évolution sont les bienvenus sur la [page des issues](https://github.com/curvecoder/SQLane/issues/new/choose).

## Licence

SQLane est distribué sous la [licence publique générale GNU, version 3](LICENSE), comme SQLTools. Il est fourni **sans aucune garantie**, dans les limites permises par la loi applicable. Les bibliothèques tierces de `SQLTools/ThirdParty` gardent leur propre licence ; voir [NOTICE.fr.md](NOTICE.fr.md).

## Remerciements

SQLane existe parce qu'Aleksey Kochetov a écrit SQLTools et en a publié les sources. Merci aussi aux contributeurs de SQLTools cités dans la fenêtre « À propos » du programme, et aux auteurs des bibliothèques qu'il utilise.
