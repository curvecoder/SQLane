# Avis : version modifiée de SQLTools

*English version: [NOTICE.md](NOTICE.md).*

Ce dépôt contient une **version modifiée et non officielle** de SQLTools, distribuée sous le nom **SQLane**. Elle n'a été ni produite, ni relue, ni approuvée par l'auteur du programme d'origine. Les défauts propres à cette version ne doivent pas lui être signalés.

## Programme d'origine

| | |
|---|---|
| Programme | SQLTools 2.5 build 5, outil de développement pour Oracle |
| Auteur | Aleksey Kochetov |
| Copyright | © 1997-2026 Aleksey Kochetov (`SQLTools/VersionInfo.rh`) |
| Site indiqué dans les sources | www.sqltools.net |
| Licence | GNU General Public License version 3 (`SQLTools/License.txt`) ; les en-têtes des fichiers autorisent « la version 2 ou toute version ultérieure » |
| Sources de référence | importées telles que reçues, sans aucune modification, au commit `526881c` (2026-11-21) |

Les en-têtes de copyright et de licence d'origine sont conservés dans chaque fichier.

## Modifications

- Auteur des modifications : curvecoder, à partir du 2026-11-21.
- La version modifiée est distribuée sous la même licence, la GPL version 3. Son texte complet est dans [LICENSE](LICENSE), copie de `SQLTools/License.txt`.
- [docs/changes-from-original.fr.md](docs/changes-from-original.fr.md) explique les changements : anomalies corrigées, code réécrit ou retiré, changements visibles, état des bibliothèques tierces.
- [docs/changes-inventory.fr.md](docs/changes-inventory.fr.md) liste chaque fichier ajouté, supprimé ou modifié, avec la part de ses lignes d'origine conservée. Il est produit par `tools/Export-ChangeInventory.ps1` à partir de l'historique Git.
- L'historique Git complet, depuis le commit `526881c`, montre chaque changement ligne par ligne avec sa date.

## Composants tiers

Le programme d'origine intègre des bibliothèques d'autres auteurs, sous `SQLTools/ThirdParty`. Chacune reste soumise à sa propre licence, indiquée dans ses fichiers. Seule `ColourPickerXP` a été retirée, avec la seule page qui s'en servait encore : sa licence interdisait l'usage commercial sans la permission de son auteur, ce que la GPL ne permet pas. Seul `PropTree` a été modifié, avec une mention de modification ajoutée sous son copyright comme sa licence le demande. Le détail de chaque composant est dans [docs/changes-from-original.fr.md](docs/changes-from-original.fr.md#bibliothèques-tierces).

Ajouts de cette version :

| Composant | Auteur | Licence | Usage |
|---|---|---|---|
| Fluent UI System Icons | Microsoft | MIT (`SQLTools/res/FluentSystemIcons-LICENSE.txt`) | Images des barres d'outils, incluses dans l'exécutable |
| md4c 0.6.0 | Martin Mitáš | MIT (`SQLTools/ThirdParty/md4c/LICENSE.md`) | Conversion du Markdown en HTML pour l'aperçu, incluse dans l'exécutable |
| Mermaid 12.4.1 | Knut Sveidqvist et contributeurs | MIT (`SQLTools/ThirdParty/mermaid/LICENSE`) ; les bibliothèques qu'il embarque gardent leur licence (MIT, ISC, BSD, Apache 2.0 ou MPL 2.0 pour DOMPurify), citées dans `mermaid.min.js` | Dessine les schémas de base dans l'aperçu, intégré à l'exécutable |
| SDK WebView2 1.0.4370.26 | Microsoft | BSD 3 clauses (`SQLTools/ThirdParty/WebView2/LICENSE.txt`) | En-têtes, et le chargeur `WebView2Loader.dll` livré à côté de l'exécutable |
| doctest 2.5.3 | Viktor Kirilov | MIT | Tests unitaires uniquement, téléchargé à la compilation des tests, absent de l'exécutable |
| jscpd 5.4.2 | Andrey Kucherenko | MIT | Mesure de la duplication du code, outil de développement uniquement |

## Absence de garantie

Comme le programme d'origine, cette version est distribuée **sans aucune garantie**, dans les limites permises par la loi applicable (sections 15 et 16 de la GPL version 3).
