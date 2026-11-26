# 1. Protection des secrets de connexion : DPAPI par défaut, mot de passe maître par CNG

- Statut : acceptée
- Date : 2026-11-26
- Décision de l'utilisateur, sur proposition, pour corriger l'anomalie n° 1 de la revue

## Contexte

`connections.xml` enregistre les mots de passe des profils, le bloc PL/SQL exécuté à la connexion et une
sonde qui sert à vérifier le mot de passe maître. Le SQLTools d'origine les chiffrait avec la bibliothèque
`ThirdParty/Cryptography` (fcrypt de 2002) :

- sans mot de passe maître saisi, la clé venait du mot de passe codé en dur « none » : quiconque copiait le
  fichier lisait les mots de passe ;
- AES-256 en mode compteur sans contrôle d'intégrité : `fcrypt_end`, qui calcule le HMAC, n'était jamais
  appelé, et une valeur altérée se déchiffrait en texte faux ;
- PBKDF2-SHA1 à 1 000 itérations, et un vérificateur de mot de passe de 2 octets : un mauvais mot de passe
  sur 65 536 était accepté ;
- un sel tiré d'un générateur alimenté par le seul compteur de performance.

## Décision

1. **Sans mot de passe maître, DPAPI.** Les secrets sont protégés par `CryptProtectData` sous le compte
   Windows courant, avec une entropie propre à SQLTools. Il n'y a rien à saisir, et le fichier copié sur
   une autre machine ou sous un autre compte ne livre pas les mots de passe.
2. **Avec un mot de passe maître, une clé dérivée par CNG.** PBKDF2-HMAC-SHA256 à 600 000 itérations
   (recommandation OWASP 2023), un sel aléatoire par fichier, AES-256-GCM avec un nonce aléatoire par
   valeur. Un mauvais mot de passe ou un octet altéré est refusé. Le fichier reste lisible sur une autre
   machine avec le mot de passe. La clé est dérivée une fois par session.
3. **Format.** Chaque valeur porte le préfixe de sa protection (`sqlt2-dpapi:`, `sqlt2-key:`) ; le sel et
   le nombre d'itérations sont des attributs de `Settings` (`KeySalt`, `KeyIterations`). `MajorVersion`
   passe à 2.
4. **Migration.** À la première ouverture du dialogue Connect sur un fichier en version 1, « none » est
   essayé d'abord, sinon le mot de passe maître est demandé ; tout est déchiffré puis rechiffré, et une
   copie de l'ancien fichier est gardée une fois (`connections.xml.v1`), jamais écrasée. fcrypt ne sert
   plus qu'à cette lecture.

## Solutions écartées

- **DPAPI seul**, sans mot de passe maître : le plus simple, mais une copie du fichier sur une autre
  machine perd les mots de passe, ce qui supprimait un usage existant.
- **Mot de passe maître obligatoire**, sans DPAPI : le fichier reste portable, mais il faut saisir le mot de
  passe à chaque session, ce que la plupart des utilisateurs contournaient avec « none ».
- **Garder fcrypt en appelant `fcrypt_end`** : l'intégrité serait vérifiée, mais SHA-1, 1 000 itérations,
  le vérificateur de 2 octets et le sel faible resteraient.
- **Repartir de zéro** au lieu de migrer : tous les mots de passe enregistrés auraient été à ressaisir.

## Conséquences

- Le SQLTools d'origine refuse un fichier migré (version majeure 2), sans l'abîmer ; la copie
  `connections.xml.v1` permet d'y revenir.
- Sous DPAPI, un fichier restauré sous un autre compte Windows ne livre pas ses mots de passe : le dialogue
  Connect le signale et propose de les réinitialiser ; un profil dont seul le mot de passe est illisible
  reste utilisable, le mot de passe étant redemandé.
- Le cœur de la décision est testé sans Windows : `SecretKeyring` choisit la protection et ouvre les trois
  formats à partir de chiffreurs fournis par l'appelant. `DpapiCipher` et `MasterKeyCipher` sont testés
  sous Windows seulement ; sous Linux, leurs fichiers se compilent à vide.
- L'ancien format n'a pas d'intégrité : il n'est accepté que dans un fichier en version 1, le temps de
  sa migration. Une valeur forgée à l'ancien format dans un fichier migré est refusée comme illisible.
- Le sel et le nombre d'itérations, lus dans le fichier, sont bornés (sel de 16 à 64 octets, de 600 000 à
  6 000 000 d'itérations) : un fichier hors bornes ne s'ouvre pas, au lieu d'affaiblir la dérivation ou de
  figer l'interface. Le plancher est distinct du nombre donné aux nouvelles clés, pour qu'un relèvement futur
  n'exclue pas les fichiers déjà écrits.
- Le changement de mot de passe (migration comprise) est tout ou rien : un échec en cours rend l'état
  d'avant.

## Risques restants

- **La copie `connections.xml.v1` garde l'ancienne protection** : dans le cas courant (« none »), ses mots
  de passe restent lisibles par quiconque obtient le fichier. Tant qu'elle existe, la migration ne protège
  que le fichier courant. À supprimer une fois la nouvelle version adoptée.
- Quiconque peut écrire `connections.xml` peut encore le remplacer entier par un fichier en version 1 de
  son choix, que la migration acceptera ; il ne peut pas lire les secrets protégés par DPAPI ou par la clé
  maîtresse.
- Les mots de passe déchiffrés et le mot de passe maître restent ensuite dans des `std::wstring` de
  l'application pendant la session, comme avant ; seuls les tampons des nouveaux chiffreurs sont effacés
  après usage.
