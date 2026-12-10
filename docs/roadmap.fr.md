# Feuille de route : évolutions de SQLTools

*English version: [roadmap.md](roadmap.md).*

Rédigée le 2026-11-25 à partir des échanges avec l'utilisateur. Elle décrit les évolutions envisagées au-delà du harnais qualité et des corrections, leur intérêt, leur coût et l'ordre conseillé.

Complexité notée de 1 (quelques jours) à 5 (plusieurs mois).

## Principe directeur

SQLTools se distingue par un point : c'est un outil Oracle léger, natif et rapide. Les évolutions retenues renforcent cet usage plutôt que de le diluer. Toute nouvelle logique s'écrit hors de MFC, dans des fichiers stricts testés sous Windows et sous Linux : elle reste ainsi réutilisable si l'interface change un jour.

## Ordre conseillé

| Ordre | Évolution | Complexité | Intérêt | État |
|:---:|---|:---:|:---:|---|
| 1 | Export Markdown des données et du plan d'exécution | 1 | Moyen | Faite (2026-12-06) |
| 2 | Mécanisme commun des contrôles d'administration et rapport d'audit Markdown | 2 | Élevé | Faite en mode rapide (2026-12-07) |
| 3 | Premier lot d'outils d'administration | 2 à 3 par outil | Élevé | Faite (occupation de l'espace, espace récupérable, clés étrangères sans index et objets invalides le 2026-12-07 ; sessions, blocages, seuils, tablespaces et utilisateurs le 2026-12-08) |
| 12 | Aperçu Markdown dans SQLane (WebView2) | 3 | Élevé | Fait (2026-12-08) |
| 4 | Schéma de base en Mermaid ou DOT, puis en SVG | 2, puis 3 à 4 | Moyen | Faite en Mermaid (2026-12-08) |
| 5 | Assistant IA multi-fournisseurs, Claude d'abord | 2 à 3 | Élevé | Retenue |
| 6 | Outils d'administration suivants | 1 à 2 par outil | Variable | Retenue |
| 7 | Aspect Windows 11 : coins et survols arrondis | 1 à 2 | Moyen | Étapes 1 et 2 faites (2026-12-08) |
| 8 | Icônes en couleur et remplacement des dernières icônes de SQLTools 2.5 | 2 | Moyen | Fait (2026-12-07) |
| 9 | Comparateur de schémas entre deux bases | 3 | Élevé | Retenue |
| 10 | Favoris : fichiers et connexions | 2 | Moyen | Retenue |
| 11 | Fenêtre hôte : liste des connexions, un SQLane par connexion en onglets, client Oracle par connexion | 3 | Élevé | Retenue |
| 13 | Sélecteur de sessions : le Hub lance SQLane sans l'héberger, liste les sessions ouvertes et en ramène une au premier plan par un raccourci global | 2 à 3 | Élevé | Fait (2026-12-10) |
| — | Modèle d'IA local | — | — | Écartée pour l'instant (décision du 2026-11-25) |
| — | Autres bases (PostgreSQL, SQLite) | 5 | Moyen | Différée |
| — | SQLane multi-connexion (plusieurs connexions dans un même SQLane) | 5 | Élevé | Différée |
| — | Interface Qt, Windows et Linux | 5+ | Moyen à élevé | Différée |

## 1. Export Markdown

- **Données** : un formateur de plus à côté des exports existants de la grille, écrit dans le cœur strict, à partir de `ValueTable` et `SqlFormat`.
- **Plan d'exécution** : son arbre rendu par un retrait ou une colonne de profondeur.
- Usage : documentation, tickets, revues. C'est un bon premier lot, testable sans base.
- **Fait le 2026-12-06**, choix de l'utilisateur : format « Markdown table » (n° 11) pour le presse-papiers, l'éditeur et le fichier `.md`, « Copy As > Markdown » dans la grille et « Copy as Markdown » dans le menu du plan, sans raccourci ; `|` écrit `\|`, `\` écrit `\\`, retour à la ligne écrit `<br>`, NULL en cellule vide ; plan avec colonnes `id` et `parent_id` et opération retirée de deux `&nbsp;` par niveau. Formateurs stricts `Text/MarkdownTableWriter` et `SQLWorksheet/ExplainPlanMarkdown`.

## 2. Contrôles d'administration et rapport d'audit

Chaque outil d'administration est d'abord un **contrôle** qui produit des **constats** structurés :

| Champ | Contenu |
|---|---|
| Gravité | critique, attention, information |
| Titre et détail | le constat chiffré |
| Objet | tablespace, utilisateur, index… |
| Script proposé | facultatif, jamais exécuté sans confirmation |

Les mêmes constats alimentent l'écran interactif de l'outil et le **rapport d'audit**. Les deux suivent le même cycle : rapport, script proposé, confirmation, exécution journalisée. Le mécanisme s'écrit une fois, en fonctions pures testées sans base ni MFC.

### Rapport d'audit Markdown

État de santé global de la base, assemblé à partir des contrôles disponibles :

```markdown
# État de santé — <base> (<version>, <CDB/PDB>)
Généré le <date> par SQLTools, compte <compte>, mode <rapide|complet>

## Synthèse            (nombre de constats par gravité, les plus graves)
## Espace et stockage
## Utilisateurs et sécurité
## Sessions et activité (instantané)
## Objets et maintenance
## Santé de l'instance
## Contrôles non effectués   (droits, licence, délai)
## Annexe : scripts proposés (non exécutés)
```

Règles :

1. **Lecture seule** : le rapport n'exécute rien ; les scripts restent en annexe.
2. **Contrôles non effectués explicites**, pour qu'un rapport sans alerte ne passe pas pour une base saine.
3. **Deux modes** : rapide (statistiques et dictionnaire) ou complet (mesures exactes par `DBMS_SPACE`, plus longues). Le mode utilisé est écrit en tête.
4. **Aucune donnée sensible** : ni mot de passe ni empreinte. Une option d'anonymisation masque les noms d'utilisateurs, de schémas et d'hôtes.
5. **Seuils réglables** et rappelés dans le rapport.
6. **Mesures brutes enregistrées en JSON** à côté du rapport : deux rapports deviennent comparables, et l'historique sert aux projections de remplissage, sans AWR.

- **Fait le 2026-12-07 en mode rapide**, choix de l'utilisateur : quatre contrôles (occupation des tablespaces, état des comptes, objets invalides, index inutilisables), rapport en anglais ouvert dans un onglet de l'éditeur et enregistré avec ses mesures JSON dans `Reports\<base>` sous le dossier des réglages, commande « Tools > Administration > Database Health Report ». Les seuils (tablespace 85 % et 95 %, expiration du mot de passe à 14 jours par défaut) sont rappelés dans le rapport et réglés dans « Tools > Settings > Administration » depuis le 2026-12-08. Reste à faire : le mode complet, l'option d'anonymisation dans l'interface (le masquage lui-même est écrit et testé), et des contrôles pour les sections « Sessions » et « Instance ». Code strict dans `HealthCheck/`.

## 3. Premier lot d'outils d'administration

| Outil | Complexité | Contenu |
|---|:---:|---|
| Occupation de l'espace | 2 | Par tablespace, schéma et plus gros segments ; temporaire et undo à part |
| Espace récupérable | 3 | Fichiers réductibles jusqu'au dernier bloc occupé (`RESIZE`), segments surdimensionnés (`SHRINK SPACE`, `MOVE ONLINE`, `REBUILD`), corbeille (`PURGE`) |
| Tablespaces | 2 à 3 | Création, ajout ou redimensionnement de fichier, extension automatique ; temporaire, undo, bigfile, OMF, CDB/PDB |
| Utilisateurs | 2 | Création, verrouillage, mot de passe, tablespace par défaut, quotas, profil, rôles et droits |
| Sessions | 2 | Liste filtrable, SQL en cours, arrêt d'une session après confirmation |
| Verrous et blocages | 2 | Arbre « qui bloque qui », objet verrouillé, durée |
| Objets invalides | 1 | Recompilation dans l'ordre des dépendances (`UTL_RECOMP`) |
| Clés étrangères sans index | 1 | Script `CREATE INDEX` proposé |

Points propres à l'espace récupérable :

- `ENABLE ROW MOVEMENT` et `SHRINK SPACE` changent les ROWID. L'édition de la grille de SQLTools repose sur eux : une grille ouverte sur la table concernée ne doit plus écrire.
- Un `MOVE` sans `ONLINE` rend les index inutilisables.
- Le `SHRINK` a des restrictions selon le type de segment ; l'outil les vérifie avant de le proposer.
- L'estimation indique sa source : statistiques (rapide, approximative) ou `DBMS_SPACE` (exacte, coûteuse).

- **Choix de l'utilisateur (2026-12-07)** : les outils d'espace d'abord, occupation puis espace récupérable, ce dernier avec le mode complet (`DBMS_SPACE`). Un outil n'agit jamais lui-même sur la base : il écrit un script SQL commenté dans un nouvel onglet de l'éditeur, que l'utilisateur relit et exécute.
- **Occupation de l'espace faite le 2026-12-07** : « Tools > Administration > Space Usage Report » écrit un rapport Markdown en anglais dans `Reports\<base>\space-<date>-<heure>.md` et l'ouvre : tablespaces (permanents, undo et temporaires, avec l'espace alloué, utilisé et libre, la taille maximale avec l'extension automatique et la part utilisée), schémas du plus gros au plus petit avec les schémas maintenus par Oracle sur une ligne, et les 20 plus gros segments, un segment LOB nommé d'après sa table et sa colonne. Code strict dans `SpaceTools/`.
- **Menu, décidé par l'utilisateur le 2026-12-08** : les outils d'administration sont regroupés dans le sous-menu « Tools > Administration », pour que le menu Tools reste court à mesure que les outils s'ajoutent. Fait le même jour, à la demande de l'utilisateur : quand un rapport ou un script du même type existe déjà pour la base, SQLane demande, une fois le nouveau prêt, s'il faut rafraîchir le dernier (réécrit sur place sous son nom, son onglet et l'aperçu rouverts), en écrire un nouveau à côté, ou n'en garder aucun. Un onglet du fichier rafraîchi qui porte des modifications non enregistrées n'est fermé qu'après l'accord de l'utilisateur pour les perdre.
- **Sessions et blocages faits le 2026-12-08** : « Tools > Administration > Sessions Script » écrit `Reports\<base>\sessions-<date>-<heure>.sql` : les sessions utilisateur de l'instance sauf la vôtre, les actives d'abord, chacune avec son client, son attente (les attentes inactives écartées), son bloqueur, son SQL et l'instruction qui la tue. « Tools > Administration > Blocking Sessions Script » écrit `blocking-<date>-<heure>.sql` : chaque bloqueur avec son dernier SQL, les sessions qui l'attendent en retrait sous lui avec leur temps d'attente et l'objet attendu, puis les sessions qui s'attendent mutuellement. Écart avec le tableau ci-dessus, choisi par l'utilisateur le 2026-12-08 : ni fenêtre filtrable ni kill exécuté par l'outil, chaque `ALTER SYSTEM KILL SESSION` est écrit en commentaire, à décommenter. Seule l'instance de la connexion est lue (`V$SESSION`). Code strict dans `SessionTools/`.
- **Objets invalides faits le 2026-12-07** : « Tools > Administration > Invalid Objects Script » écrit `Reports\<base>\recompile-<date>-<heure>.sql` et l'ouvre : pour chaque schéma utilisateur qui a des objets invalides, un commentaire qui les liste (dix au plus, puis le nombre des autres) et un bloc `DBMS_UTILITY.COMPILE_SCHEMA(schema => ..., compile_all => FALSE)`, puis la requête des objets restés invalides. Écart avec le tableau ci-dessus : seul SYS peut exécuter `UTL_RECOMP`, alors que `COMPILE_SCHEMA` compile lui aussi dans l'ordre des dépendances et est ouvert au propriétaire du schéma et à un DBA. Code strict dans `SchemaTools/`.
- **Clés étrangères sans index faites le 2026-12-07** : « Tools > Administration > Unindexed Foreign Keys Script » écrit `Reports\<base>\fk-indexes-<date>-<heure>.sql` et l'ouvre : un `CREATE INDEX` par clé étrangère active des schémas utilisateur dont les colonnes ne sont en tête d'aucun index (dans n'importe quel ordre), la plus grosse table fille d'abord, l'index nommé d'après la contrainte avec `_IX`. Code strict dans `SchemaTools/`.
- **Espace récupérable fait le 2026-12-07** : « Tools > Administration > Reclaimable Space Script... » demande le mode (complet : tables et index mesurés par `DBMS_SPACE` à partir de 12c ; rapide : tables estimées d'après leurs statistiques d'optimiseur), puis écrit `Reports\<base>\reclaim-<date>-<heure>.sql` et l'ouvre. Le script n'exécute rien de lui-même : il vide la corbeille par tablespace et propriétaire, réduit les segments d'au moins 10 Mo dont au moins 20 % est récupérable (`SHRINK SPACE CASCADE`, le déplacement de lignes n'étant activé que pour la réduction ; `MOVE ONLINE` à partir de 19c, ou `MOVE` suivi de la reconstruction des index, quand le dictionnaire montre une restriction ; une table à colonne LONG ne reçoit qu'une explication), puis redimensionne les fichiers de données qui ont au moins 10 Mo au-dessus de leur dernier bloc utilisé. Chaque commentaire est sur la ligne qui précède son ordre, comme SQL*Plus l'exige. Depuis le 2026-12-08, ces seuils se règlent dans « Tools > Settings > Administration », avec ceux du rapport de santé ; la page refuse un niveau critique qui n'est pas au-dessus du niveau d'alerte, et des valeurs hors limites dans un fichier de réglages modifié à la main cèdent la place aux valeurs par défaut. La garde de la grille est venue le même jour : dès qu'une feuille exécute avec succès `ALTER TABLE ... SHRINK SPACE`, `ALTER TABLE ... MOVE` ou `FLASHBACK TABLE`, toute grille sur cette table cesse d'enregistrer ses modifications jusqu'à ce que sa requête soit relancée, et la sortie de la feuille la nomme.
- **Tablespaces faits le 2026-12-08** : « Tools > Administration > Tablespaces Script » écrit `Reports\<base>\tablespaces-<date>-<heure>.sql` et l'ouvre. Écart avec le tableau ci-dessus, choisi par l'utilisateur le 2026-12-08 : pas de dialogue, le script est rempli d'après le dictionnaire et chaque ordre y est en commentaire. Pour chaque tablespace du conteneur, ses fichiers avec leur taille et leur extension automatique ; pour un tablespace smallfile, le fichier de données ou temporaire suivant à côté des autres (`ADD DATAFILE` ou `ADD TEMPFILE`), puis `RESIZE` et `AUTOEXTEND` par fichier aux valeurs actuelles ; pour un tablespace bigfile, `RESIZE` et `AUTOEXTEND` sur le tablespace. Il finit par un `CREATE` de chaque sorte (smallfile, bigfile, temporaire, undo). Avec les fichiers gérés par Oracle (`DB_CREATE_FILE_DEST`), les nouveaux fichiers ne reçoivent pas de nom. Code strict dans `SpaceTools/`.
- **Utilisateurs faits le 2026-12-08** : « Tools > Administration > Users Script » écrit `Reports\<base>\users-<date>-<heure>.sql` et l'ouvre. Écart avec le tableau ci-dessus, choisi par l'utilisateur le 2026-12-08 : pas de dialogue, le script est rempli d'après le dictionnaire, chaque ordre y est en commentaire et `<password>` tient la place du mot de passe, si bien que l'outil ne fait jamais saisir de mot de passe dans SQLane. Pour chaque compte du conteneur qu'Oracle ne maintient pas : son état, son authentification, son profil, ses tablespaces, ses quotas, ses rôles et ses droits système, puis le changement de mot de passe et `PASSWORD EXPIRE` (comptes à mot de passe seulement), `ACCOUNT LOCK` ou `ACCOUNT UNLOCK` selon son état, les tablespaces par défaut et temporaire, chaque quota à sa valeur (ou 100 Mo sur le tablespace par défaut s'il n'en a aucun), le profil, et le `REVOKE` de chaque rôle et droit. Il finit par un `CREATE USER` sur les tablespaces par défaut de la base et ses premiers droits. L'historique SQL garde désormais `<password>` à la place du mot de passe de toute clause `IDENTIFIED BY`, quel que soit l'ordre qui l'a exécutée. Code strict dans `UserTools/` et `Text/PasswordClauseMasker`.

Le mot de passe saisi dans l'outil des utilisateurs n'apparaît jamais dans l'historique ni dans les journaux.

## 12. Aperçu Markdown

Demandé le 2026-12-08 : les rapports (santé, espace) et les exports Markdown s'ouvrent en texte, et les lire mis en forme demandait un outil externe. Placé avant l'évolution 4 par l'utilisateur le 2026-12-08 : le schéma et l'assistant IA reprendront sa fenêtre.

- **Moteur, choisi par l'utilisateur le 2026-12-08 : WebView2** (Edge, Chromium), plutôt que le moteur d'Internet Explorer (`CHtmlView`) déjà utilisé par le visualiseur de valeurs de la grille (`OpenGrid/PopupViewer`). Microsoft ne fait plus évoluer ce dernier, et il ne peut pas exécuter Mermaid ; WebView2 servira aussi au schéma de base (évolution 4) et aux réponses de l'assistant IA (évolution 5).
- **Taille** : le moteur WebView2 fait partie de Windows (préinstallé sur Windows 11 et sur les Windows 10 à jour, partagé par toutes les applications) et n'est pas livré. SQLane ajoute le chargeur WebView2, `WebView2Loader.dll` (environ 0,2 Mo), livré à côté de `SQLane.exe` et chargé seulement à l'ouverture d'un aperçu, et le convertisseur Markdown, environ 0,1 Mo dans l'exécutable. Le moteur en version figée livré avec l'application (plus de 150 Mo) est écarté : il multiplierait par vingt la taille de l'archive portable. Sans le chargeur ou sans le moteur, SQLane démarre comme avant et la fenêtre d'aperçu indique ce qui manque.
- **Conversion** : md4c 0.6.0 (C, licence MIT, compatible avec la GPL), dialecte GitHub : titres, tableaux, listes, listes de tâches, texte barré, blocs de code. Le HTML écrit dans le texte est affiché comme du texte. La page a sa propre feuille de style, claire ou sombre selon le fond du texte de l'éditeur.
- **Fait le 2026-12-08** : **View > Markdown Preview** affiche le document actif de l'éditeur mis en forme dans une fenêtre à part, à côté de la fenêtre principale ; relancer la commande rafraîchit la page, après une modification ou pour un autre document. Les rapports de santé et d'espace l'ouvrent d'eux-mêmes. Le texte reste dans son onglet, éditable et enregistré comme avant. La page n'exécute aucun script (scripts désactivés, et une politique de sécurité du contenu qui ne laisse rien charger) ; ses liens s'ouvrent dans le navigateur par défaut. La fenêtre retrouve sa place d'une session à l'autre. Code strict dans `Markdown/MarkdownPage`, fenêtre dans `Markdown/MarkdownPreviewFrame`.
- **Modifié le 2026-12-08, à la demande de l'utilisateur** : l'aperçu est un onglet parmi les onglets de l'éditeur, « Preview - <document> », un par document, au lieu d'une fenêtre unique à part ; un rapport relancé garde son onglet. Une ligne au-dessus de la page nomme le document et porte deux boutons : **Refresh data** relance le rapport qui a écrit le document, pendant cette exécution de SQLane, et réécrit le même fichier ; **Redraw** remet en forme le texte de l'éditeur. Enregistrer le document affiché le remet en forme, au même endroit de la page. Volet dans `Markdown/MarkdownPreviewWnd` (`MarkdownPreviewChild` pour l'onglet).

## 4. Schéma de base

1. **Mermaid (`erDiagram`) ou Graphviz (DOT)** : les tables, colonnes et clés étrangères viennent de `MetaDictionary`, et la disposition est laissée à l'outil de rendu. Le Mermaid s'insère directement dans un export Markdown.
2. **SVG produit par SQLTools**, seulement si l'étape 1 ne suffit pas : il faut alors un algorithme de disposition propre.

- **Décisions de l'utilisateur le 2026-12-08** : deux commandes, l'une pour une table et ses voisines, l'autre pour le schéma entier avec un plafond ; toutes les colonnes de chaque table ; Mermaid livré avec SQLane, pour que l'aperçu dessine le schéma sans aucun accès au réseau.
- **Fait le 2026-12-08 (étape 1, Mermaid)** : **Diagram** dans le menu contextuel des tables du Schema Browser dessine les tables choisies et les tables du schéma qui leur sont liées par une clé étrangère, dans un sens ou dans l'autre ; **Tools > Schema Diagram** dessine le schéma choisi dans l'Object List, réduit à ses 60 tables les plus liées, les autres étant listées sous le schéma. Chaque table montre ses colonnes avec leur type, les marques PK, FK et UK, et NOT NULL. Un lien tire sa cardinalité de la clé : parent « exactement un » quand les colonnes de la clé sont obligatoires, enfant « zéro ou un » quand une clé primaire ou unique de l'enfant porte les mêmes colonnes, trait plein quand la clé fait partie de la clé primaire de l'enfant. Une table d'un autre schéma n'apparaît que par son nom. Le schéma est écrit en rapport Markdown sous `Reports\<base>` et ouvert avec son aperçu, qui exécute Mermaid 12.4.1 (licence MIT, 5,7 Mo, intégré à l'exécutable) sur les seuls blocs de schéma de la page ; le texte de la page n'exécute toujours aucun script. Code strict dans `Diagram/SchemaDiagram` et `Diagram/DiagramReportWriter`.

## 5. Assistant IA

Décision du 2026-11-25 : pas de modèle local pour l'instant ; Claude d'abord, avec la possibilité d'ajouter d'autres fournisseurs (Gemini, ChatGPT).

- **Une interface `AiProvider`**, une implémentation par fournisseur : Claude (Messages API), puis OpenAI et Gemini. Les différences portent sur l'authentification, le format des messages, la diffusion en flux et la description des outils. Une implémentation « compatible OpenAI » couvrirait aussi d'autres services, et un serveur local si la décision change.
- **Usages** : expliquer une requête ou une erreur ORA-, lire un plan d'exécution, écrire du SQL à partir du schéma réel, résumer et prioriser un rapport d'audit.
- **Contexte** : le schéma réel, lu dans `MetaDictionary`, est joint aux demandes ; c'est ce qui rend le SQL produit juste.
- **Clés d'API** chiffrées par DPAPI, jamais en clair dans `sqltools.xml`.
- **Consentement** : option désactivée par défaut ; confirmation avant d'envoyer un schéma, et à nouveau avant d'envoyer des données de lignes. Un rapport d'audit peut être anonymisé avant l'envoi.
- **Proxy** d'entreprise pris en charge.

## 6. Outils d'administration suivants

| Thème | Outils | Complexité |
|---|---|:---:|
| Espace | Projection de remplissage des tablespaces (à partir des relevés JSON du rapport) | 2 |
| Sécurité | Mots de passe à échéance et comptes verrouillés ; audit des droits (`DBA`, privilèges `ANY`, droits accordés à `PUBLIC`) ; copie d'un utilisateur (`DBMS_METADATA`) ; comparaison de deux utilisateurs | 1 à 2 |
| Activité | Opérations longues (`V$SESSION_LONGOPS`) ; requêtes les plus coûteuses du cache (`V$SQL`) | 1 à 2 |
| Maintenance | Statistiques périmées (`DBMS_STATS`) ; index et partitions inutilisables ; séquences proches de leur maximum ; contraintes et déclencheurs désactivés ; tables sans clé primaire | 1 à 2 |
| Instance | Paramètres modifiés ; journal d'alerte (`V$DIAG_ALERT_EXT`) ; bascules redo et zone de récupération ; état des sauvegardes RMAN ; tâches planifiées en échec | 1 à 2 |

## Contraintes communes à l'administration

1. **Licences Oracle** : uniquement les vues de base (`V$`, `DBA_`). Exclus : AWR, ASH, `DBA_HIST_*` et `V$ACTIVE_SESSION_HISTORY` (Diagnostics Pack) ; SQL Tuning Advisor et `V$SQL_MONITOR` (Tuning Pack).
2. **Droits** : la plupart des outils demandent `SELECT_CATALOG_ROLE` ou `DBA`. SQLTools détecte les droits disponibles et grise ce qui est inaccessible.
3. **Base de test** : un compte d'administration est nécessaire sur la base de test pour vérifier ces outils contre Oracle ; `sqlt_test` n'a pas ces droits. Sa création est une décision de l'utilisateur.

## 7. Aspect Windows 11

Demandé le 2026-12-06 : un aspect plus arrondi, proche de l'Explorateur de Windows 11, sans changement de fonctionnement. Il prolonge les lots d'interface 1 à 3 (thème plat de `FlatVisualStyle`, icônes Fluent, Segoe UI, DPI système).

- **Coins arrondis** des fenêtres que MFC dessine lui-même et que Windows 11 laisse carrées : menus déroulants et contextuels, bulles d'aide, volets et barres d'outils flottants, liste d'autocomplétion. Un appel `DwmSetWindowAttribute(DWMWA_WINDOW_CORNER_PREFERENCE)` à leur création ; sans effet sous Windows 10. Complexité 1.
- **Survols et onglets arrondis** dans `FlatVisualStyle` : surlignage arrondi (rayon d'environ 4 px) des boutons de barre d'outils, onglets aux coins supérieurs arrondis avec une barre d'accent sur l'onglet actif, palette proche de Windows 11 (cadre gris très clair, contenu blanc), Segoe UI Variable si la police est présente. Le contraste élevé reste rendu au système. Complexité 1 à 2.
- **Étapes 1 et 2 faites le 2026-12-08**, vérifiées sur des captures avant et après. Windows 11 arrondit déjà les menus, les bulles d'aide et la liste d'autocomplétion de SQLane, et donne déjà aux menus un surlignage arrondi : seuls les volets et barres d'outils flottants restaient carrés, et ils reçoivent désormais les coins arrondis, le bord et l'ombre du système. Les surlignages de la barre d'outils, les boutons cochés, les onglets (arrondis du côté extérieur, la barre d'accent du côté de leur contenu) et les boutons de fermeture des onglets sont dessinés avec l'anticrénelage de GDI+. Segoe UI Variable a été essayée puis écartée : le texte paraissait identique et les bandes d'onglets prenaient 3 pixels de haut. Code strict dans `App/RoundedOutline`. Les barres d'outils, les volets, les bandes d'onglets, la barre d'état, l'encadré de connexion et la barre d'outils du volet des résultats prennent aussi un fond blanc, comme la barre de menus native l'avait déjà, de même que la barre de titre de la fenêtre principale sous Windows 11 ; *White menus, toolbars and panes* (Tools > Settings > Editor > General, activé par défaut, pris en compte au démarrage suivant) rend le gris du système. Sous Windows 11, la bordure de 1 pixel de la fenêtre principale est tracée en bleu clair, RGB(153, 201, 239), que *Colour the window border* désactive et que *Window border colour* change (même page, au démarrage suivant) ; Windows trace cette bordure opaque, si bien que la teinte pastel tient lieu de la transparence demandée.
- **Ensuite, au vu du résultat** : menus dessinés par SQLane au lieu du rendu Windows 7 hérité (espacements et surlignage arrondi). Complexité 2.
- **Écartés** : fond Mica de la barre de titre (le cadre d'ancrage MFC devrait être rendu transparent et repeint entièrement) et, comme déjà décidé, mode sombre complet et ruban. La grille et l'éditeur gardent leur dessin.
- Essai : captures avant et après sur le second écran, validées par l'utilisateur avant le commit.

## 8. Icônes en couleur

Demandé le 2026-12-06 : les icônes Fluent actuelles sont presque toutes grises, et 26 ressources sont encore celles de SQLTools 2.5 (icônes des volets comme Open Files, listes d'images). Tout passe par le générateur `tools/toolbar_icons.py`. Le style se choisit dans Tools > Settings > Editor > General > Icon style (Colour, Colour (strong), Monochrome), appliqué au démarrage suivant.

- **Couleur par famille de fonction** dans les barres d'outils, à la manière de Visual Studio 2022 : contour neutre (police Fluent Regular) et partie colorée (police Fluent Filled posée dessous). Palette indicative : fichiers et enregistrement en bleu, dossiers en ambre, exécution en vert, arrêt et erreurs en rouge, base, connexion et commit en bleu-vert, plan d'exécution et statistiques en violet, recherche neutre avec la loupe en bleu, presse-papiers et édition neutres. Complexité 1.
- **Dernières icônes de SQLTools 2.5** : étendre le générateur aux `.ico` des volets (`OpenFiles`, `ObjectList`, `ObjectViewer`, `FindInFiles`, `CodeOutline`, `Snippets`, `properties`, `filter`, `refresh`, `settings`…) et aux listes d'images indexées par position (`db_obj_list`, `sql_gen_list`, `pane_list`, `find_files_list`, `connect`, barres du dialogue de connexion). Types d'objets Oracle codés par couleur dans l'explorateur et l'autocomplétion : table en bleu, vue en bleu-vert, procédure, fonction et package en violet, trigger en ambre, séquence en gris, index en brun. Complexité 1 à 2.
- **Écarté** : le jeu Fluent Color de Microsoft (couverture trop faible, moteur de rendu SVG nécessaire).
- Contraste élevé : garder des formes lisibles sans la couleur. Essai : captures avant et après sur le second écran, validées par l'utilisateur avant le commit.

## 9. Comparateur de schémas

Demandé le 2026-12-07 : comparer les objets d'un schéma entre deux bases (par exemple recette et production) et produire les écarts.

- **Lecture** : les deux côtés passent par `MetaDictionary` et ses chargeurs, déjà stricts ; le DDL de chaque objet vient du même générateur que l'extraction de schéma, avec les mêmes réglages des deux côtés pour que seules les vraies différences ressortent.
- **Comparaison** dans le cœur strict, testée sans base : objets présents d'un seul côté, puis, pour les tables, colonnes, contraintes, index et grants comparés élément par élément ; pour le code PL/SQL, les vues et les triggers, comparaison du texte avec options (casse, espaces, commentaires).
- **Restitution** : liste des écarts par type d'objet, vue côte à côte du DDL des deux bases, rapport Markdown comme les contrôles d'administration.
- **Ensuite** : script de mise à niveau proposé (`ALTER`, `CREATE`, `DROP` en commentaire), jamais exécuté par SQLane.
- Deux connexions ouvertes en même temps : à vérifier sur l'architecture de session actuelle avant de chiffrer.

## 10. Favoris

Demandé le 2026-12-07 : marquer des fichiers et des connexions comme favoris pour les rouvrir en un clic.

- **Existant** : `FavoritesList` ne sert qu'aux sauvegardes rapides d'espace de travail, l'explorateur de fichiers a ses dossiers favoris, et la liste des fichiers récents comme celle des connexions récentes se vident au fil de l'usage.
- **Fichiers** : ajout et retrait depuis l'onglet du document et depuis l'explorateur ; menu « Favoris » avec les fichiers épinglés, regroupables par dossier ou par étiquette.
- **Connexions** : profils épinglés en tête de la liste de connexion et dans un menu ; un favori de fichier peut retenir une connexion à ouvrir avec lui.
- **Stockage** : dans le fichier de favoris actuel (même dossier de configuration), sans mot de passe ; le profil est désigné par son nom, pas recopié.

## 11. Fenêtre hôte des connexions

Demandé le 2026-12-07 : un exe à part, nommé **SQLane Hub** (décidé le 2026-12-09), avec l'arbre des connexions à gauche. Un double clic sur une connexion lance un SQLane sur elle, ajouté en onglet ; plusieurs connexions (production, recette…) restent ainsi ouvertes côte à côte et lisibles, sans changer le cœur de SQLane. Remplace le choix du client Oracle dans SQLane, inscrit d'abord à ce numéro.

- **Pourquoi plusieurs processus** : SQLane, comme SQLTools, n'a qu'une connexion par processus (connexion et état portés par l'objet application, `OCI.DLL` chargé une fois et jamais déchargé). Un SQLane par connexion garde le cœur tel quel, isole les connexions (un blocage ou un plantage n'emporte que son onglet) et permet un client Oracle différent par connexion. En faire un composant chargé dans l'hôte demanderait au contraire de sortir la connexion de l'application : c'est le chantier « SQLane multi-connexion », différé.
- **Arbre de dossiers** (décidé le 2026-12-09) : à gauche, un vrai arbre dépliable, et non une liste à plat ; les profils de `connections.xml` y sont rangés dans une arborescence libre, de la profondeur voulue (par exemple `Production/Facturation/Client A`). Le chemin est un attribut `Folder` de chaque connexion, dans `connections.xml` même, et non un fichier à part qui pointerait vers les connexions : une connexion n'a pas d'identifiant stable (utilisateur@alias, doublons permis), et un second fichier se désaccorderait au premier renommage. Une section `<Folders>` garde les dossiers vides et leurs réglages : une couleur reprise sur l'onglet (rouge pour la production, par exemple), héritée par les sous-dossiers, et un client Oracle par défaut pour les nouvelles connexions. L'hôte crée, renomme et supprime les dossiers et déplace connexions et dossiers par glisser-déposer ; la boîte de connexion de SQLane montre le même arbre à gauche de sa liste (fait le 2026-12-09) : choisir un dossier liste ses connexions et celles de ses sous-dossiers, chaque dossier portant sa couleur, et une connexion enregistrée pour la première fois va dans le dossier choisi. `Tag` reste un libellé libre pour le filtre. SQLane doit conserver ces éléments quand il réécrit le fichier.
- **Clients Oracle nommés** (décidé le 2026-12-09) : une liste `<OracleClients>` définit une fois chaque client (`Name`, dossier, `TNS_ADMIN`, `NLS_LANG`), comme les `<program>` de `sqlt-launcher.xml` ; chaque connexion le désigne par un attribut `Client` et peut redéfinir `NLS_LANG`. Changer de version de client se fait à un seul endroit. Sans client désigné, SQLane démarre avec l'environnement de Windows.
- **Lancement** : chaque SQLane démarre avec les variables de sa connexion (dossier du client Oracle en tête de `PATH`, `TNS_ADMIN`, `NLS_LANG`), comme le faisait `sqlt-launcher` ; l'hôte l'a remplacé au lot 5 (2026-12-09), avec un import de son `sqlt-launcher.xml` dans les clients nommés. Bouton de test (lot 4b, décidé le 2026-12-09) : charger le client dans un processus à part avec l'environnement de la connexion, lire sa version et joindre le listener de chaque cible sans ouvrir de session, donc sans mot de passe.
- **Côté SQLane** : une option `/profile=<nom>` qui ouvre un profil enregistré. `/connect=` existe déjà mais porte le mot de passe en clair sur la ligne de commande, visible des autres processus ; l'hôte ne transmet jamais de mot de passe. Éventuellement, l'environnement dans la barre de titre.
- **Onglets pilotés** (décidé le 2026-12-09 après prototype) : chaque fenêtre de SQLane reste de premier niveau, possédée par l'hôte, sans cadre et calée sur sa zone d'onglets ; l'onglet courant est affiché, les autres masqués. Le prototype comparait cette variante aux fenêtres intégrées dans l'hôte (`SetParent` entre processus) avec deux SQLane connectés : intégrée, SQLane perd sa barre de menus (une fenêtre enfant n'en a pas) et un dialogue modal d'un SQLane bloque tout l'hôte, donc les autres onglets ; pilotée, menus, raccourcis et dialogues fonctionnent et l'hôte reste utilisable, y compris avec un SQLane figé (positionnement asynchrone). Reste à soigner : la barre de titre de l'hôte paraît inactive quand on travaille dans SQLane, et la fenêtre de SQLane apparaît un instant avant d'être calée.
- **Édition dans l'hôte** (décidé le 2026-12-09 sur maquette) : menu contextuel de l'arbre (nouveau dossier, renommer sur place, supprimer un dossier, propriétés), glisser-déposer des connexions et des dossiers, propriétés d'un dossier (nom, couleur, client par défaut) et d'une connexion (client, `NLS_LANG`), liste des clients Oracle. Supprimer un dossier fait remonter son contenu d'un niveau : l'hôte ne supprime jamais de connexion, ce que fait la boîte de connexion de SQLane. **Partage du fichier** : l'hôte n'écrit que les attributs `Folder`, `Client` et `NlsLang` des connexions et les sections `<Folders>` et `<OracleClients>`, relit le fichier juste avant chaque modification et l'écrit aussitôt ; SQLane, quand il réécrit une connexion, garde ces trois attributs tels que le fichier les a, pour qu'une modification faite dans l'hôte pendant qu'une boîte de connexion est ouverte ne soit pas perdue. Livré en deux temps : l'édition (lot 4a), puis le bouton de test (lot 4b).
- **Remplacé par le point 13** (2026-12-10) : les onglets pilotés laissent la place à un sélecteur de sessions ; le Hub garde l'arbre, les dossiers et les clients, et lance SQLane en fenêtre ordinaire.
- **SQLane seul inchangé** : sans l'hôte, SQLane fonctionne comme aujourd'hui ; `/profile=` est facultative et les nouveaux éléments de `connections.xml` sont ignorés là où ils ne servent pas.

## 13. Sélecteur de sessions

Demandé le 2026-12-10 : le but de SQLane Hub est de retrouver vite ses sessions SQLane ; leur hébergement en onglets (point 11, onglets pilotés) est remplacé par un sélecteur. Chaque SQLane redevient une fenêtre ordinaire, et le Hub garde ce qu'il fait de mieux : l'arbre des connexions, les dossiers et leurs couleurs, les clients Oracle nommés, la recherche, et le lancement de SQLane avec le bon client.

- **Pourquoi arrêter l'hébergement** : le Hub prend la fenêtre d'un autre processus et s'en fait propriétaire. Windows le gère mal (premier plan, fenêtres modales, focus, réduction en icône) ; Load DDL qui ne faisait parfois rien dans un SQLane hébergé, sans message et sans être reproduit (2026-12-10), en vient peut-être. Une fenêtre ordinaire supprime cette famille de défauts. Ce qu'on perd : toutes les sessions dans une seule fenêtre.
- **Liste des sessions ouvertes** : dans le Hub, sous l'arbre ou dans un panneau à droite, une ligne par SQLane lancé par le Hub : connexion, couleur de son dossier, et peut-être le script actif. Un double clic sur une ligne ramène ce SQLane au premier plan, restauré s'il est réduit. Un double clic sur une connexion déjà ouverte la ramène au lieu d'en lancer une autre, ou propose les deux.
- **Raccourci global** : le Hub tourne en fond, dans la zone de notification, et enregistre un raccourci (Ctrl+Alt+S, à confirmer) qui ouvre au centre de l'écran une petite fenêtre façon Alt+Tab avec seulement les SQLane : flèches ou quelques lettres tapées pour filtrer (`prod`, `scott`), Entrée pour basculer, Échap pour fermer. Dans le Hub plutôt que dans un exe à part : le Hub connaît les SQLane qu'il a lancés, avec leur connexion et leur dossier, qu'un programme séparé devrait deviner d'après le titre des fenêtres.
- **Titre de SQLane** : un titre court comme `scott@prod – script.sql`, pour que la barre des tâches et Alt+Tab soient lisibles même sans le Hub.
- **Lots** : 1. arrêt de l'hébergement (SQLane lancé en fenêtre ordinaire, onglets retirés ; fait le 2026-12-10, le Hub réduit à la zone de recherche et à l'arbre, sa fermeture laissant les SQLane ouverts) ; 2. liste des sessions ouvertes (fait le 2026-12-10, sous l'arbre, chaque SQLane en cours, y compris ceux lancés sans le Hub) ; 3. raccourci global et sélecteur (fait le 2026-12-10 : Ctrl+Alt+S, choisi par l'utilisateur, la croix masquant le Hub dans la zone de notification, un seul Hub à la fois) ; 4. titre de SQLane (fait le 2026-12-10 : la connexion, puis le document, la version laissée à Help > About). Le journal d'activité (2026-12-10) reste.

## Bibliothèques tierces

Aucun remplacement n'est nécessaire pour les évolutions ci-dessus. Trois ont un intérêt propre :

| Composant | Remplacement | Intérêt |
|---|---|---|
| `Cryptography` (AES et SHA-1 de 2002) | CNG ou DPAPI de Windows | Fait avec l'anomalie n° 1 (DPAPI, CNG, migration) : la bibliothèque ne sert plus qu'à lire l'ancien format ; à retirer quand la migration n'aura plus d'objet |
| `ColourPickerXP` | Retrait | Fait (`9b06f0d`) avec la page « Fonts and Colors » classique, sa seule utilisatrice : supprime la seule clause de licence restrictive (usage commercial soumis à permission) |
| `CrimsonEditor`, `FileGlob`, `glob.c` | Retrait | Non compilés, même à l'origine ; vérifier d'abord qu'aucun fichier ne les inclut |

À garder : boost (environ 330 appels à `boost::regex` dans l'éditeur, la recherche et le chargement des erreurs ; `std::regex` est plus lent et gère moins bien l'Unicode), libxlsxwriter, zlib, tinyxml, PropTree (44 fichiers) et les contrôles d'interface. Les remplacements secondaires possibles (`XPTheme`, `MemDC`, `ModulVer`, `base64`) n'apportent que moins de code tiers à maintenir.

## Évolutions différées

- **Autres bases** : Oracle est présent bien au-delà d'`OCI8` (dictionnaire, analyseurs PL/SQL, commandes SQL*Plus, plan d'exécution, types, formats `TO_CHAR`). Ajouter PostgreSQL demande une couche d'abstraction de connexion, un dictionnaire et un analyseur par dialecte. Sur ce terrain, DBeaver existe déjà.
- **Interface Qt, Windows et Linux** : MFC est partout (éditeur, grille, panneaux, dialogues), donc c'est une réécriture de l'interface. La licence de Qt (LGPL ou GPL) est compatible, et Oracle Instant Client existe sous Linux. Le travail en cours y prépare : chaque fichier passé en strict compile déjà sans MFC et sous Linux.
- Si ces deux évolutions sont menées ensemble, il s'agit d'un nouvel outil construit sur le cœur de SQLTools, qui mériterait son propre nom.
