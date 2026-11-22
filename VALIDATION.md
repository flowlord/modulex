# Validation LIGT 2.1.0 (22 novembre 2026)

Contre le **code source d’OSAI 22.0.0** fourni (`osai-main`) : `ThemeManager.cpp`
et `Main.qml` relus ligne à ligne et comparés au kit précédent (OSAI-22 en
21.0.0). Changements qui touchent les Them : `shell_major` 22 et cible `osai`
acceptés (format 2 de 15 à 22, version future refusée), `SM21` partage l’image
intégrée de `SM14`, icône `system` intégrée remplacée par l’image de secours.
Le QML du XMB (`XmbBar`, `XmbItem`, `Theme`) n’a changé que dans ses
commentaires : l’aperçu reste exact. Seuls 21 sous-menus `SMn` sont encore
demandés par l’interface (`iconsByAction`).

Environnement : Ubuntu 24.04, GCC 13.3, Qt 6.4.2, rendu CPU de référence.

- **`tst_osai_acceptance` avec le `ThemeManager` d’OSAI 22.0.0** (compilé tel
  quel, `OSAI_VERSION` lue dans son `CMakeLists.txt`) : 8 cas réussis. Cinq Them
  LIGT (`shell_major` 22, cible `osai`) s’installent, s’activent, exposent
  exactement les 12 couleurs et servent leurs **42 icônes** depuis le paquet ;
  un Them en mode « compatible OSAI 21 et 22 » s’installe en V21.
- `tst_package` : 37 cas réussis, dont : versions 15 à 22 acceptées et 23
  refusée ; cibles `osai`, `osai-shell`, `osai-desktop` acceptées, autre cible
  refusée ; anciens noms signalés ; export sans aucun ancien nom (chaque
  fichier de `icons/` est lu par OSAI 22, 21 `SMn`, aucun `onAccent`) ; import
  d’un Them ancien nettoyé (`SM1`, `SM14` non repris) ; manifeste compatible 21 ;
  **filtres classiques** (chaque filtre change l’icône sans toucher à sa
  silhouette, noir et blanc neutre, pixel art par blocs, fond filtré seul, fond
  non filtré derrière le verre quand le filtre vise aussi les icônes).
- `tst_core` : 18 cas réussis, dont le **tirage aléatoire** (reproductible, dans
  les bornes, 5 matières et au moins 6 filtres sur 300 tirages, ≈ 60 % sans
  filtre, lumière venue du haut, styles de pictogramme lisibles, couleurs, fond
  et export conservés) et la **réinitialisation** (par groupe, par réglage,
  valeur égale au défaut).
- Shaders HLSL modifiés (filtres) : `hlsl_cs_icon`, `hlsl_cs_wall`,
  `hlsl_cs_blur` compilent (glslang) ; moteur Direct3D 11 et test de parité
  (étendu à 5 icônes filtrées et 2 fonds filtrés) compilés pour Windows x64 par
  mingw-w64 avec `-Werror`.
- Les 5 projets de `presets/` donnent des Them conformes (0 avertissement),
  `shell_major` 22, cible `osai`, 21 `SMn`, 12 couleurs, aucun ancien nom. Un
  ancien Them du dépôt `osai-them` (`astro_calypso`, V20) est accepté par
  compatibilité et ses fichiers `SM1`, `SM17`, `SM26`–`SM28` sont signalés.
- **AddressSanitizer + UndefinedBehaviorSanitizer** : `tst_core`, `tst_package`
  et le test de fumée de l’application (onglets, boutons ↺, barre Aléatoire)
  sans aucune erreur.
- Rendu visuel contrôlé : les 11 filtres sur un Them en verre liquide (fond et
  icônes), pixel art et duotone sur des icônes métal, six tirages aléatoires.
- Module CMake `LigtQt.cmake` vérifié en mode script (kit trouvé par `QTDIR`,
  tri naturel des versions 6.12 > 6.9 > 6.8, message d’erreur MinGW/absent) ;
  le déploiement `windeployqt` après construction est vérifié par la CI Windows.

### Windows (GitHub Actions, windows-2022, MSVC, Qt 6.8.3)

Exécution n° 7 (`357e372`) : https://github.com/flowlord/modulex/actions/runs/45045993465

- Configuration avec `LigtQt.cmake`, construction MSVC, `tst_core`,
  `tst_package` et `tst_d3d11_parity_warp` : réussite.
- **Parité Direct3D 11 (WARP) / CPU avec les filtres** : 10 icônes (5 matières,
  duotone, postérisation, pixel art, négatif, vintage) et 3 fonds (sans filtre,
  sépia, pixel art), écart maximal 1/255.
- Them d'exemple `metal-studio` : `shell_major` 22, cible `osai`, **45 fichiers**
  (51 avant : les anciens `SMn` ont disparu), conforme, 0 avertissement.
- Paquet `LIGT-2.1.0-windows-x64.zip` (37,1 Mo) autonome : réussite.

Exécution n° 8 (`80c56e9`) : https://github.com/flowlord/modulex/actions/runs/45046776264

- **0 avertissement MSVC** (noms masqués corrigés).
- **`LIGT.exe` lancé depuis `build/windows-release/bin` sans Qt dans le
  `PATH`** : DLL et plugins copiés par `windeployqt` après la construction
  présents, test de fumée réussi — le cas du double-clic.
- L'envoi des artefacts reste bloqué par le quota de stockage du compte
  GitHub (sans effet sur la construction).

Non vérifié : Qt 6.12 (la CI utilise Qt 6.8.3 LTS), carte graphique réelle,
affichage dans une vraie session OSAI.

# Validation LIGT 2.0.0 (20 novembre 2026)

## Exécuté

Environnement : Ubuntu 24.04, GCC 13.3, Qt 6.4.2, construction de développement
hors Windows (`LIGT_DEV_ALLOW_NON_WINDOWS`, rendu CPU de référence), 4 cœurs.

- Construction complète (cœur, CLI, application, tests) en Debug et Release :
  aucun avertissement avec `-Wall -Wextra -Wpedantic`.
- `tst_core` : 17 cas réussis — police d’OSAI intégrée (Ubuntu enregistrée,
  faces vérifiées Regular / Medium / Bold, chasses croissantes), sRGB, OKLab
  et gamut, contraste WCAG (#777 sur
  blanc = 4,48:1), format Qt `#AARRGGBB`, règle `readablePlate` de Theme.qml,
  solveur sur fonds sombre, clair, rayé (voile automatique obligatoire) et
  coloré (accent opposé à plus de 150°), niveau AAA, couleurs épinglées
  corrigées ou conservées, réglages et projets JSON, règles d’identifiant.
- `tst_package` : 29 cas réussis — Deflate (vecteurs zlib dynamiques, fixes,
  stockés, mixtes ; refus d’une taille dépassée), CRC-32, refus par `ZipWriter`
  de ce qu’OSAI refuse, archive minimale et archive « Compresser » acceptées,
  `shell_major` 15/19/21 acceptés et 22 refusé, icône `system` obligatoire, les
  7 archives malveillantes du test d’OSAI (traversée, lien, manifeste en double,
  taille annoncée, joker, chemin absolu, antislash) plus identifiant réservé et
  manifeste mal placé refusés, cinq matières rendues (déterminisme, coins
  transparents, encre ≥ 3:1), quatre générateurs de fond, export complet validé
  et **reproductible** (même SHA-256), réimport du projet joint, import d’un Them
  quelconque.
- `tst_osai_acceptance` : 7 cas réussis — le **vrai** `ThemeManager.cpp` et
  `CommandRunner.cpp` du kit OSAI-22 fourni sont compilés tels quels ; cinq Them
  LIGT (verre liquide, métal, givré clair, transparent, plat clair) sont
  installés, activés, exposent exactement les 12 couleurs produites, servent les
  47 icônes depuis le paquet, le fond et l’aperçu de galerie.
- `hlsl_cs_icon`, `hlsl_cs_wall`, `hlsl_cs_blur` : les shaders compilent avec
  le frontal HLSL de glslang 15.1.
- Les 5 projets de `presets/` produisent des Them conformes (0 avertissement),
  2,6 à 5,2 Mo ; `unzip -t` et `zipfile` (Python) relisent les archives sans
  erreur.
- Moteur Direct3D 11 (`D3D11Engine.cpp`) et test de parité GPU/CPU compilés pour
  Windows x64 par mingw-w64 (GCC 13, `-Wall -Wextra -Werror`).
- Application : test de fumée hors écran (`--smoke-test`) réussi, avec et sans
  projet ouvert ; aperçu rendu, palette, contrastes et icônes affichés.
- **AddressSanitizer + UndefinedBehaviorSanitizer** : `tst_core`,
  `tst_package` et `tst_osai_acceptance` réussissent sans aucune erreur
  (shading compilé en C++, Deflate, ZIP, export complet, acceptation OSAI) ;
  construction d’un Them en pleine définition (`metal-bouton-or`, 47 icônes
  512/256 px) et test de fumée de l’application instrumentés : aucune erreur.
- Réimport d’un Them exporté : identité et réglages identiques au projet.
- Rendu CPU de référence (3 threads, ce conteneur) : un Them complet (fond
  1920 × 1080, 47 icônes 512/256 px, aperçu, validation) en 14 s environ.

## Windows (GitHub Actions, windows-2022)

Exécution n° 1 (`c43275f`) : https://github.com/flowlord/modulex/actions/runs/44704775108

- Configuration CMake et **construction complète avec MSVC 19.44 (VS 2022) et
  Qt 6.8.3** : réussite (application, CLI, moteur Direct3D 11, tests).
- `tst_core` et `tst_package` : réussite sous Windows.
- **`tst_d3d11_parity_warp` : réussite.** Le moteur Direct3D 11 s’exécute
  (WARP) : flou séparable, icônes des cinq matières et fond « aurore » sont
  identiques au C++ de référence à 3/255 près (au plus 0,1 % de valeurs hors
  tolérance).
- Le test de fumée de l’application avait échoué à cause du chemin de
  l’exécutable dans le script PowerShell : les exécutables sont désormais
  tous produits dans `<build>/bin`, quelle que soit la version de Qt.

Exécution n° 3 (`fc8b385`) : https://github.com/flowlord/modulex/actions/runs/44706463283

- Construction MSVC, `ctest` (dont `tst_d3d11_parity_warp`) et détail de la
  parité Direct3D 11 (WARP) : réussite.
- **Test de fumée de l’application (WARP) : réussite** ; captures de la
  fenêtre et des onglets produites.
- **Them d’exemple construit sous Windows** par `ligt-cli` avec Direct3D 11
  (WARP, shaders précompilés par `fxc`) : `metal-studio.them`, 51 fichiers,
  5 165 344 octets, construit en 5,46 s, **conforme OSAI 22, 0 avertissement**,
  revalidé par `ligt-cli validate`.
- Paquet `windeployqt` (LIGT.exe et ligt-cli.exe) et archive `.zip` + `.sha256`
  produits.
- Seul l’envoi des artefacts a échoué : quota de stockage des artefacts du
  compte GitHub atteint (indépendant du code). L’envoi n’invalide plus la
  construction ; les artefacts sont conservés 7 jours.
- Constat : avec `QT_QPA_PLATFORM=offscreen`, Qt sous Windows cherche les
  polices dans `<Qt>/lib/fonts` (vide) et l’aperçu n’avait pas de police. La
  police d’OSAI est désormais intégrée (voir plus bas) et la CI lance
  l’application et `ligt-cli` sur la plateforme Windows native.

Exécution n° 4 (`3613375`) : https://github.com/flowlord/modulex/actions/runs/44735091935

- Toutes les étapes réussissent : construction, tests, parité Direct3D 11,
  **application lancée sur la plateforme Windows native** (test de fumée),
  Them d’exemple conforme construit en 3,83 s (WARP).
- Paquet allégé (ni compilateur DXC, ni Qt6Network et ses plugins réseau,
  TLS et tactile) : 30 fichiers, 52,9 Mo, archive de 37,0 Mo.
- **Paquet autonome** : le `ligt-cli.exe` du paquet, Qt de la CI retiré du
  `PATH`, construit un Them conforme (`givre-clair`).
- Quota d’artefacts toujours atteint : l’envoi échoue sans invalider la
  construction.
- Constat sous DirectWrite : `Regular / Bold / Bold`. Ubuntu-M.ttf porte les
  noms hérités « Ubuntu Light / Bold » (couplage de styles GDI) en plus des
  noms typographiques « Ubuntu / Medium » ; DirectWrite range la face sous
  « Bold », où elle se confond avec Ubuntu-B.ttf, et le DemiBold d’OSAI était
  dessiné en Bold. Corrigé : chaque graisse est désormais servie par une
  configuration de police **vérifiée sur le fichier** (chasse des glyphes
  comparée à celle lue directement dans le fichier par `QRawFont`), sans gras
  synthétique ; à défaut de Medium, le DemiBold retombe proprement sur Bold.

Exécution n° 5 (`ade45c0`) : https://github.com/flowlord/modulex/actions/runs/44736822815

- Toutes les étapes réussissent.
- **Sous DirectWrite (plateforme Windows native), `ligt-cli info` :
  `Regular / Medium / Bold`** : le DemiBold d’OSAI est servi par Ubuntu-M,
  vérifié sur le fichier ; même résultat pour le `ligt-cli.exe` du paquet
  autonome. `tst_core` (FreeType, hors écran) vérifie les mêmes faces.
- Them d’exemple conforme construit en 4,66 s (WARP).

## Préparé mais non exécuté ici

- Exécution sur une **carte graphique réelle** (seul WARP, le rasteriseur
  logiciel de Windows, tourne sur les runners) et mesures de performance GPU.
- Wine ne démarre pas dans le conteneur de développement : le chemin
  Direct3D 11 n’y est que compilé (mingw-w64).
- Installation sur une machine OSAI réelle et affichage dans une session OSAI
  (l’acceptation a été vérifiée par le code du `ThemeManager`, pas par l’écran).
- Police : Ubuntu 0.83 (fichiers d’origine du paquet `fonts-ubuntu`
  0.83-6ubuntu1, signature de l’archive Ubuntu et SHA-256 vérifiés) est
  intégrée ; ses faces sont vérifiées sous fontconfig, FreeType et DirectWrite.
  Un aperçu n’a pas été comparé visuellement à une capture d’une vraie session
  OSAI (dont la version installée de la police Ubuntu n’est pas connue).
